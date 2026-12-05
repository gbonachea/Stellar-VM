#include "ui/VMConsolePage.h"
#include "ui/StellarIcons.h"
#include "core/VMManager.h"
#include "display/VMDisplayService.h"
#if STELLARVM_HAS_VNC
#include "display/VncConsoleWidget.h"
#endif

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDialog>

using stellar::ui::Glyph;
using stellar::ui::icon;

VMConsolePage::VMConsolePage(stellar::core::VMManager *manager, QWidget *parent)
    : QWidget(parent), m_manager(manager) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 4);
    layout->setSpacing(5);

    auto *toolbar = new QWidget(this);
    auto *tb = new QHBoxLayout(toolbar);
    tb->setContentsMargins(8, 8, 8, 8);
    m_status = new QLabel(tr("Sin consola activa"), toolbar);
    m_reconnectBtn = new QPushButton(icon(Glyph::Refresh), tr("Reconectar"), toolbar);
    m_disconnectBtn = new QPushButton(icon(Glyph::Close), tr("Cerrar consola"), toolbar);
    m_reconnectBtn->setEnabled(false);
    m_disconnectBtn->setEnabled(false);
    tb->addWidget(m_status, 1);
    tb->addWidget(m_reconnectBtn);
    tb->addWidget(m_disconnectBtn);

#if STELLARVM_HAS_VNC
    m_vnc = new stellar::display::VncConsoleWidget(this);
    layout->addWidget(m_vnc, 1);
    auto *fullscreen = new QPushButton(icon(Glyph::Fullscreen), tr("Pantalla completa"), toolbar);
    tb->addWidget(fullscreen);
    connect(fullscreen, &QPushButton::clicked, this, [this, layout, toolbar] {
        QDialog viewer(this);
        auto *viewerLayout = new QVBoxLayout(&viewer);
        viewerLayout->setContentsMargins(0, 0, 0, 0);
        auto *exit = new QPushButton(tr("Salir de pantalla completa"), &viewer);
        connect(exit, &QPushButton::clicked, &viewer, &QDialog::accept);
        viewerLayout->addWidget(m_vnc, 1);
        viewerLayout->addWidget(exit, 0, Qt::AlignRight);
        viewer.setWindowState(Qt::WindowFullScreen);
        m_vnc->setFocus();
        viewer.exec();
        layout->insertWidget(layout->indexOf(toolbar), m_vnc, 1);
        m_vnc->show();
    });
    connect(m_vnc, &stellar::display::VncConsoleWidget::connected, this, [this]() {
        if (!m_consoleRequested) return;
        setStatus(tr("Consola conectada"));
        m_status->setToolTip(tr("Durante el arranque, el invitado puede tardar unos segundos en activar su salida de video."));
        m_disconnectBtn->setEnabled(true);
    });
    connect(m_vnc, &stellar::display::VncConsoleWidget::reconnecting, this, [this]() {
        if (!m_consoleRequested) return;
        setStatus(tr("Reconectando al video de la VM…"));
    });
    connect(m_vnc, &stellar::display::VncConsoleWidget::disconnected, this, [this]() {
        if (!m_consoleRequested) return;
        setStatus(tr("Consola desconectada"));
        m_disconnectBtn->setEnabled(false);
        m_manager->refresh();
        emit consoleDisconnected();
    });
    connect(m_vnc, &stellar::display::VncConsoleWidget::errorOccurred, this, [this](const QString &msg) {
        if (m_consoleRequested) setStatus(tr("Error de consola: %1").arg(msg));
    });
    connect(m_manager, &stellar::core::VMManager::vmsChanged, this, [this]() {
        if (!m_consoleRequested) return;
        for (const auto &vm : m_manager->vms()) {
            if (vm.uuid != m_currentUuid) continue;
            if (vm.active) return;
            disconnectConsole();
            setStatus(vm.state == stellar::core::VmState::Crashed
                ? tr("La VM terminó inesperadamente; se cerró su consola.")
                : tr("La VM está apagada; se cerró su consola."));
            return;
        }
    });
#else
    auto *label = new QLabel(tr("La consola VNC no fue compilada. Instale libvncserver-dev y recompile."), this);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet("color:#cbd5e1;background:#111827;padding:24px;");
    layout->addWidget(label, 1);
#endif
    layout->addWidget(toolbar);

    connect(m_reconnectBtn, &QPushButton::clicked, this, [this]() {
        if (!m_currentUuid.isEmpty()) openForVm(m_currentUuid);
    });
    connect(m_disconnectBtn, &QPushButton::clicked, this, [this]() { disconnectConsole(); });
}

void VMConsolePage::setStatus(const QString &text) { m_status->setText(text); }

QString VMConsolePage::currentVmUuid() const { return m_currentUuid; }

void VMConsolePage::openForVm(const QString &uuid) {
    m_currentUuid = uuid;
    m_consoleRequested = true;
    m_reconnectBtn->setEnabled(true);
#if STELLARVM_HAS_VNC
    stellar::display::VMDisplayService svc(m_manager);
    setStatus(tr("Conectando a consola..."));
    const auto target = svc.resolve(uuid);
    if (!target.ok || target.type != "vnc") {
        m_consoleRequested = false;
        m_vnc->disconnectFromHost();
        m_disconnectBtn->setEnabled(false);
        setStatus(target.ok ? tr("Tipo de consola no soportado: %1").arg(target.type)
                           : tr("No se pudo obtener consola: %1").arg(target.error));
        return;
    }
    m_disconnectBtn->setEnabled(true);
    m_vnc->connectToHost(target.host, target.port);
#else
    Q_UNUSED(uuid)
    setStatus(tr("Consola VNC no disponible en esta compilación."));
#endif
}

void VMConsolePage::disconnectConsole() {
    m_consoleRequested = false;
#if STELLARVM_HAS_VNC
    if (m_vnc) m_vnc->disconnectFromHost();
#endif
    setStatus(tr("Consola cerrada"));
}
