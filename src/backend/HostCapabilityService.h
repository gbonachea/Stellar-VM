#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

namespace stellar::backend {

class LibvirtConnection;

struct HostCapabilities {
    bool libvirtConnected = false;
    bool kvmAvailable = false;
    bool qemuAvailable = false;
    bool ovmfAvailable = false;
    bool swtpmAvailable = false;
    bool libvncAvailable = false;
    QString libvirtVersion;
    QString hypervisorVersion;
    QString defaultUri;
    QStringList ovmfCodePaths;
    QStringList ovmfVarsPaths;
    int hostCpus = 0;
    quint64 hostMemoryMiB = 0;
    QStringList warnings;
};

class HostCapabilityService {
public:
    explicit HostCapabilityService(LibvirtConnection *connection = nullptr);
    HostCapabilities detect() const;

private:
    LibvirtConnection *m_connection = nullptr;
};

} // namespace stellar::backend
