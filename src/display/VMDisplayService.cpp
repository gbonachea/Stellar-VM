#include "display/VMDisplayService.h"
#include "core/VMManager.h"

namespace stellar::display {

VMDisplayService::VMDisplayService(stellar::core::VMManager *manager) : m_manager(manager) {}

ConsoleTarget VMDisplayService::resolve(const QString &vmUuid) const {
    ConsoleTarget t;
    if (!m_manager) { t.error = QStringLiteral("Manager no disponible."); return t; }
    QString err;
    auto info = m_manager->displayInfo(vmUuid, err);
    if (!err.isEmpty() || info.port <= 0) {
        t.error = err.isEmpty() ? QStringLiteral("No se encontró consola activa.") : err;
        return t;
    }
    t.ok = true;
    t.type = info.type;
    t.host = info.address.isEmpty() ? "127.0.0.1" : info.address;
    t.port = info.port;
    return t;
}

} // namespace stellar::display
