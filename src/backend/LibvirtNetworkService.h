#pragma once
#include <QString>

namespace stellar::backend {
class LibvirtConnection;

class LibvirtNetworkService {
public:
    explicit LibvirtNetworkService(LibvirtConnection *connection);
    bool ensureDefaultNetwork(QString &error);

private:
    LibvirtConnection *m_connection = nullptr;
};

} // namespace stellar::backend
