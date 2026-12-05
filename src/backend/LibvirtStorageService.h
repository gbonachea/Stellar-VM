#pragma once
#include "core/VMHardwareConfig.h"
#include <QString>

namespace stellar::backend {

struct StorageResult {
    bool ok = false;
    QString message;
    QString path;
};

class LibvirtStorageService {
public:
    StorageResult createDisk(const QString &path, stellar::core::DiskFormat format, int sizeGiB);
    StorageResult ensureDirectory(const QString &path) const;
    bool fileExists(const QString &path) const;
    qint64 fileSizeBytes(const QString &path) const;
};

} // namespace stellar::backend
