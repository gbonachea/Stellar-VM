#include "backend/LibvirtNetworkService.h"
#include "backend/LibvirtConnection.h"
#include "utils/LibvirtError.h"
#include "utils/Logger.h"
#include <QMutexLocker>

namespace stellar::backend {

LibvirtNetworkService::LibvirtNetworkService(LibvirtConnection *connection) : m_connection(connection) {}

bool LibvirtNetworkService::ensureDefaultNetwork(QString &error) {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    QMutexLocker lock(&m_connection->mutex());
    virNetworkPtr net = virNetworkLookupByName(m_connection->raw(), "default");
    if (!net) {
        qCWarning(lcLibvirt) << "Default network not found";
        error = QStringLiteral("La red 'default' de libvirt no existe.");
        return false;
    }
    if (!virNetworkIsActive(net)) {
        if (virNetworkCreate(net) < 0) {
            const QString msg = stellar::utils::LibvirtError::message(QStringLiteral("No se pudo activar la red default"));
            virNetworkFree(net);
            error = msg;
            return false;
        }
        qCInfo(lcLibvirt) << "Started default libvirt network";
    }
    virNetworkFree(net);
    return true;
}

} // namespace stellar::backend
