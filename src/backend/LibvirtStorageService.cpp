#include "backend/LibvirtStorageService.h"
#include "utils/Logger.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>

namespace stellar::backend {

StorageResult LibvirtStorageService::ensureDirectory(const QString &path) const {
    QDir dir(path);
    if (dir.exists()) return {true, {}, dir.absolutePath()};
    if (!QDir().mkpath(path)) {
        return {false, QStringLiteral("No se pudo crear el directorio: %1").arg(path), path};
    }
    return {true, {}, dir.absolutePath()};
}

bool LibvirtStorageService::fileExists(const QString &path) const {
    return QFileInfo::exists(path);
}

qint64 LibvirtStorageService::fileSizeBytes(const QString &path) const {
    return QFileInfo(path).size();
}

StorageResult LibvirtStorageService::createDisk(const QString &path, stellar::core::DiskFormat format, int sizeGiB) {
    if (path.trimmed().isEmpty()) return {false, QStringLiteral("Ruta de disco vacía."), path};
    if (sizeGiB <= 0) return {false, QStringLiteral("El tamaño del disco debe ser mayor que 0."), path};
    if (QFileInfo::exists(path)) return {false, QStringLiteral("El archivo de disco ya existe: %1").arg(path), path};

    const QString dir = QFileInfo(path).absolutePath();
    auto dirRes = ensureDirectory(dir);
    if (!dirRes.ok) return dirRes;

    const QString fmt = stellar::core::diskFormatToString(format);
    QProcess proc;
    proc.start("qemu-img", {"create", "-f", fmt, path, QString("%1G").arg(sizeGiB)});
    if (!proc.waitForFinished(120000)) {
        proc.kill();
        return {false, QStringLiteral("qemu-img tardó demasiado al crear el disco."), path};
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        const QString err = QString::fromUtf8(proc.readAllStandardError()).trimmed();
        qCWarning(lcVm) << "qemu-img create failed" << err;
        return {false, QStringLiteral("No se pudo crear el disco: %1").arg(err.isEmpty() ? QStringLiteral("error desconocido") : err), path};
    }
    qCInfo(lcVm) << "Created disk" << path << fmt << sizeGiB << "GiB";
    return {true, QStringLiteral("Disco creado."), path};
}

} // namespace stellar::backend
