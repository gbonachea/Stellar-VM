#include "backend/LibvirtConnection.h"
#include "utils/Logger.h"
#include <QFileInfo>

namespace stellar::backend {

LibvirtConnection::LibvirtConnection(QObject *parent) : QObject(parent) {}

LibvirtConnection::~LibvirtConnection() {
    disconnect();
}

QString LibvirtConnection::defaultUri() {
    // Prefer system for full capabilities; session is fallback.
    if (QFileInfo::exists("/var/run/libvirt/libvirt-sock")) {
        return QStringLiteral("qemu:///system");
    }
    return QStringLiteral("qemu:///session");
}

bool LibvirtConnection::connectTo(const QString &uri) {
    QString err;
    {
        QMutexLocker lock(&m_mutex);
        if (m_conn) {
            m_conn.reset();
            m_uri.clear();
        }
        virConnectPtr conn = virConnectOpen(uri.toUtf8().constData());
        if (!conn) {
            m_lastError = stellar::utils::LibvirtError::message(QStringLiteral("Failed to connect to libvirt (%1)").arg(uri));
            err = m_lastError;
        } else {
            m_conn.reset(conn);
            m_uri = uri;
            m_lastError.clear();
        }
    }
    if (!err.isEmpty()) {
        qCWarning(lcLibvirt) << err;
        emit errorOccurred(err);
        return false;
    }
    qCInfo(lcLibvirt) << "Connected to libvirt:" << uri;
    emit connected(uri);
    return true;
}

void LibvirtConnection::disconnect() {
    bool wasConnected = false;
    {
        QMutexLocker lock(&m_mutex);
        if (m_conn) {
            qCInfo(lcLibvirt) << "Disconnecting from libvirt:" << m_uri;
            m_conn.reset();
            m_uri.clear();
            wasConnected = true;
        }
    }
    if (wasConnected) emit disconnected();
}

bool LibvirtConnection::isConnected() const {
    QMutexLocker lock(&m_mutex);
    return static_cast<bool>(m_conn);
}

QString LibvirtConnection::uri() const {
    QMutexLocker lock(&m_mutex);
    return m_uri;
}

QString LibvirtConnection::lastError() const {
    QMutexLocker lock(&m_mutex);
    return m_lastError;
}

virConnectPtr LibvirtConnection::raw() const {
    return m_conn.get();
}

QMutex &LibvirtConnection::mutex() {
    return m_mutex;
}

} // namespace stellar::backend
