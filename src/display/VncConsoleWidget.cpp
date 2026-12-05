#include "display/VncConsoleWidget.h"
#include "utils/Logger.h"

#include <QMetaObject>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QSysInfo>

#include <cstdlib>
#include <cstring>
#include <chrono>

#include <rfb/rfbclient.h>
#include <rfb/keysym.h>

namespace stellar::display {

static VncConsoleWidget *widgetFromClient(rfbClient *client) {
    return static_cast<VncConsoleWidget *>(rfbClientGetClientData(client, nullptr));
}

rfbBool VncConsoleWidget::resizeCb(rfbClient *client) {
    auto *self = widgetFromClient(client);
    if (!self) return FALSE;
    const int w = client->width;
    const int h = client->height;
    client->updateRect.x = 0;
    client->updateRect.y = 0;
    client->updateRect.w = w;
    client->updateRect.h = h;
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return FALSE;
    const size_t size = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
    free(client->frameBuffer);
    client->frameBuffer = static_cast<uint8_t *>(malloc(size));
    if (!client->frameBuffer) return FALSE;
    memset(client->frameBuffer, 0, size);
    {
        QMutexLocker lock(&self->m_mutex);
        self->m_frame = QImage(client->frameBuffer, w, h, w * 4, QImage::Format_RGB32).copy();
    }
    QMetaObject::invokeMethod(self, [self]() { self->update(); }, Qt::QueuedConnection);
    return TRUE;
}

void VncConsoleWidget::updateCb(rfbClient *client, int x, int y, int w, int h) {
    auto *self = widgetFromClient(client);
    if (!self || !client->frameBuffer) return;
    QImage img(client->frameBuffer, client->width, client->height, client->width * 4, QImage::Format_RGB32);
    const QRect area = img.rect().intersected(QRect(x, y, w, h));
    if (area.isEmpty()) return;
    {
        QMutexLocker lock(&self->m_mutex);
        if (self->m_frame.isNull()) return;
        QPainter p(&self->m_frame);
        p.drawImage(area, img, area);
    }
    QMetaObject::invokeMethod(self, [self]() { self->update(); }, Qt::QueuedConnection);
}

VncConsoleWidget::VncConsoleWidget(QWidget *parent) : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(320, 240);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

VncConsoleWidget::~VncConsoleWidget() {
    disconnectFromHost();
}

bool VncConsoleWidget::isConnected() const { return m_connected.load(); }
QString VncConsoleWidget::lastError() const { QMutexLocker lock(&m_mutex); return m_lastError; }

bool VncConsoleWidget::connectToHost(const QString &host, int port) {
    disconnectFromHost();
    m_stop = false;
    m_host = host;
    m_port = port;
    m_thread = std::thread([this]() { runLoop(); });
    return true;
}

void VncConsoleWidget::disconnectFromHost() {
    m_stop = true;
    if (m_thread.joinable()) m_thread.join();
    {
        QMutexLocker lock(&m_mutex);
        m_frame = {};
    }
    update();
}

void VncConsoleWidget::runLoop() {
    constexpr int maxReconnects = 5;
    for (int attempt = 0; attempt <= maxReconnects; ++attempt) {
        if (m_stop.load() || !runSession()) return;
        if (attempt == maxReconnects) break;
        QMetaObject::invokeMethod(this, [this]() { emit reconnecting(); }, Qt::QueuedConnection);
        for (int tick = 0; tick < 10 && !m_stop.load(); ++tick)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    QMetaObject::invokeMethod(this, [this]() { emit disconnected(); }, Qt::QueuedConnection);
}

bool VncConsoleWidget::runSession() {
    rfbClient *client = rfbGetClient(8, 3, 4);
    if (!client) {
        QMetaObject::invokeMethod(this, [this]() { emit errorOccurred(QStringLiteral("No se pudo crear el cliente VNC.")); }, Qt::QueuedConnection);
        return false;
    }
    rfbClientSetClientData(client, nullptr, this);
    client->format.redShift = 16;
    client->format.greenShift = 8;
    client->format.blueShift = 0;
    client->format.bigEndian = QSysInfo::ByteOrder == QSysInfo::BigEndian;
    client->MallocFrameBuffer = resizeCb;
    client->GotFrameBufferUpdate = updateCb;
    client->canHandleNewFBSize = TRUE;
    client->listenPort = LISTEN_PORT_OFFSET;
    client->listen6Port = LISTEN_PORT_OFFSET;

    // rfbInitClient expects argc/argv style; we pass host:port via serverHost/port
    client->serverHost = strdup(m_host.toUtf8().constData());
    client->serverPort = m_port;
    // Prevent libvncclient from handling signals
    client->programName = strdup("stellarvm");

    if (!rfbInitClient(client, nullptr, nullptr)) {
        QMetaObject::invokeMethod(this, [this]() {
            {
                QMutexLocker lock(&m_mutex);
                m_lastError = QStringLiteral("No se pudo conectar a la consola VNC.");
            }
            emit disconnected();
            emit errorOccurred(m_lastError);
        }, Qt::QueuedConnection);
        return false;
    }

    {
        QMutexLocker lock(&m_clientMutex);
        m_client = client;
        m_connected = true;
    }
    QMetaObject::invokeMethod(this, [this]() { emit connected(); }, Qt::QueuedConnection);

    while (!m_stop.load()) {
        int i = WaitForMessage(client, 250000);
        if (m_stop.load()) break;
        if (i < 0) break;
        if (i > 0) {
            QMutexLocker lock(&m_clientMutex);
            if (!HandleRFBServerMessage(client)) break;
        }
    }

    {
        QMutexLocker lock(&m_clientMutex);
        m_connected = false;
        m_client = nullptr;
    }
    if (client->frameBuffer) {
        free(client->frameBuffer);
        client->frameBuffer = nullptr;
    }
    rfbClientCleanup(client);
    return !m_stop.load();
}

QPoint VncConsoleWidget::mapToRemote(const QPoint &pos) const {
    QMutexLocker lock(&m_mutex);
    if (m_frame.isNull() || width() <= 0 || height() <= 0) return pos;
    const QSize remote = m_frame.size();
    const QSize scaled = remote.scaled(size(), Qt::KeepAspectRatio);
    const int ox = (width() - scaled.width()) / 2;
    const int oy = (height() - scaled.height()) / 2;
    const double sx = double(remote.width()) / scaled.width();
    const double sy = double(remote.height()) / scaled.height();
    int rx = int((pos.x() - ox) * sx);
    int ry = int((pos.y() - oy) * sy);
    rx = qBound(0, rx, remote.width() - 1);
    ry = qBound(0, ry, remote.height() - 1);
    return QPoint(rx, ry);
}

void VncConsoleWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#111827"));
    QImage frame;
    {
        QMutexLocker lock(&m_mutex);
        frame = m_frame;
    }
    if (frame.isNull()) {
        p.setPen(QColor("#94a3b8"));
        p.drawText(rect(), Qt::AlignCenter, m_connected ? tr("Esperando framebuffer...") : tr("Consola no conectada"));
        return;
    }
    const QSize scaled = frame.size().scaled(size(), Qt::KeepAspectRatio);
    const QRect target((width() - scaled.width()) / 2, (height() - scaled.height()) / 2, scaled.width(), scaled.height());
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(target, frame);
}

static int mapMouseButton(Qt::MouseButton b) {
    switch (b) {
    case Qt::LeftButton: return rfbButton1Mask;
    case Qt::MiddleButton: return rfbButton2Mask;
    case Qt::RightButton: return rfbButton3Mask;
    default: return 0;
    }
}

void VncConsoleWidget::mousePressEvent(QMouseEvent *event) {
    QMutexLocker lock(&m_clientMutex);
    if (!m_connected || !m_client) return;
    m_buttonMask |= mapMouseButton(event->button());
    const QPoint rp = mapToRemote(event->pos());
    SendPointerEvent(m_client, rp.x(), rp.y(), m_buttonMask);
    setFocus();
}

void VncConsoleWidget::mouseReleaseEvent(QMouseEvent *event) {
    QMutexLocker lock(&m_clientMutex);
    if (!m_connected || !m_client) return;
    m_buttonMask &= ~mapMouseButton(event->button());
    const QPoint rp = mapToRemote(event->pos());
    SendPointerEvent(m_client, rp.x(), rp.y(), m_buttonMask);
}

void VncConsoleWidget::mouseMoveEvent(QMouseEvent *event) {
    QMutexLocker lock(&m_clientMutex);
    if (!m_connected || !m_client) return;
    const QPoint rp = mapToRemote(event->pos());
    SendPointerEvent(m_client, rp.x(), rp.y(), m_buttonMask);
}

void VncConsoleWidget::wheelEvent(QWheelEvent *event) {
    QMutexLocker lock(&m_clientMutex);
    if (!m_connected || !m_client) return;
    const QPoint rp = mapToRemote(event->position().toPoint());
    const int delta = event->angleDelta().y();
    int mask = m_buttonMask;
    if (delta > 0) mask |= rfbButton4Mask;
    else if (delta < 0) mask |= rfbButton5Mask;
    SendPointerEvent(m_client, rp.x(), rp.y(), mask);
    SendPointerEvent(m_client, rp.x(), rp.y(), m_buttonMask);
}

int VncConsoleWidget::qtKeyToRfb(int key, const QString &text) const {
    if (!text.isEmpty() && text[0].unicode() >= 0x20 && text[0].unicode() < 0x7f) return text[0].unicode();
    switch (key) {
    case Qt::Key_Backspace: return XK_BackSpace;
    case Qt::Key_Tab: return XK_Tab;
    case Qt::Key_Return:
    case Qt::Key_Enter: return XK_Return;
    case Qt::Key_Escape: return XK_Escape;
    case Qt::Key_Insert: return XK_Insert;
    case Qt::Key_Delete: return XK_Delete;
    case Qt::Key_Home: return XK_Home;
    case Qt::Key_End: return XK_End;
    case Qt::Key_PageUp: return XK_Page_Up;
    case Qt::Key_PageDown: return XK_Page_Down;
    case Qt::Key_Left: return XK_Left;
    case Qt::Key_Up: return XK_Up;
    case Qt::Key_Right: return XK_Right;
    case Qt::Key_Down: return XK_Down;
    case Qt::Key_F1: return XK_F1;
    case Qt::Key_F2: return XK_F2;
    case Qt::Key_F3: return XK_F3;
    case Qt::Key_F4: return XK_F4;
    case Qt::Key_F5: return XK_F5;
    case Qt::Key_F6: return XK_F6;
    case Qt::Key_F7: return XK_F7;
    case Qt::Key_F8: return XK_F8;
    case Qt::Key_F9: return XK_F9;
    case Qt::Key_F10: return XK_F10;
    case Qt::Key_F11: return XK_F11;
    case Qt::Key_F12: return XK_F12;
    case Qt::Key_Shift: return XK_Shift_L;
    case Qt::Key_Control: return XK_Control_L;
    case Qt::Key_Alt: return XK_Alt_L;
    case Qt::Key_Meta: return XK_Super_L;
    case Qt::Key_CapsLock: return XK_Caps_Lock;
    case Qt::Key_Space: return XK_space;
    default: break;
    }
    if (!text.isEmpty()) return text[0].unicode();
    return 0;
}

void VncConsoleWidget::keyPressEvent(QKeyEvent *event) {
    QMutexLocker lock(&m_clientMutex);
    if (!m_connected || !m_client) return;
    const int k = qtKeyToRfb(event->key(), event->text());
    if (k) SendKeyEvent(m_client, k, TRUE);
}

void VncConsoleWidget::keyReleaseEvent(QKeyEvent *event) {
    QMutexLocker lock(&m_clientMutex);
    if (!m_connected || !m_client) return;
    if (event->isAutoRepeat()) return;
    const int k = qtKeyToRfb(event->key(), event->text());
    if (k) SendKeyEvent(m_client, k, FALSE);
}

void VncConsoleWidget::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
}

} // namespace stellar::display
