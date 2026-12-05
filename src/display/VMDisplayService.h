#pragma once
#include "backend/LibvirtDomainService.h"
#include <QString>

namespace stellar::core { class VMManager; }

namespace stellar::display {

struct ConsoleTarget {
    bool ok = false;
    QString type;
    QString host;
    int port = -1;
    QString error;
};

class VMDisplayService {
public:
    explicit VMDisplayService(stellar::core::VMManager *manager);
    ConsoleTarget resolve(const QString &vmUuid) const;

private:
    stellar::core::VMManager *m_manager = nullptr;
};

} // namespace stellar::display
