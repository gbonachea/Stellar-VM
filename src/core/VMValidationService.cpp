#include "core/VMValidationService.h"
#include <QFileInfo>
#include <QRegularExpression>
#include <QStorageInfo>

namespace stellar::core {

ValidationResult VMValidationService::validate(const VMHardwareConfig &cfg, const stellar::backend::HostCapabilities &caps, bool nameExists) const {
    ValidationResult r;
    if (cfg.name.trimmed().isEmpty()) r.addError(QStringLiteral("El nombre de la VM es obligatorio."));
    if (cfg.name.size() > 64) r.addError(QStringLiteral("El nombre de la VM es demasiado largo."));
    QRegularExpression nameRe("^[A-Za-z0-9][A-Za-z0-9._-]*$");
    if (!cfg.name.isEmpty() && !nameRe.match(cfg.name).hasMatch()) {
        r.addError(QStringLiteral("El nombre solo puede contener letras, números, punto, guion y guion bajo, y debe empezar por letra o número."));
    }
    if (nameExists) r.addError(QStringLiteral("Ya existe una VM con ese nombre."));

    if (cfg.memoryMiB < 512) r.addError(QStringLiteral("La RAM mínima es 512 MiB."));
    if (cfg.vcpus < 1) r.addError(QStringLiteral("Debe asignar al menos 1 vCPU."));
    if (caps.hostCpus > 0 && cfg.vcpus > caps.hostCpus * 2) r.addWarning(QStringLiteral("La cantidad de vCPU es alta para el anfitrión."));
    if (caps.hostMemoryMiB > 0 && static_cast<quint64>(cfg.memoryMiB) > caps.hostMemoryMiB) r.addError(QStringLiteral("La RAM asignada excede la memoria del anfitrión."));

    if (!cfg.installIsoPath.isEmpty()) {
        QFileInfo iso(cfg.installIsoPath);
        if (!iso.exists()) r.addError(QStringLiteral("La ISO seleccionada no existe."));
        else if (!iso.isReadable()) r.addError(QStringLiteral("La ISO seleccionada no tiene permisos de lectura."));
    }

    if (cfg.disks.isEmpty()) r.addError(QStringLiteral("La VM debe tener al menos un disco."));
    for (const auto &disk : cfg.disks) {
        if (disk.isCdrom) continue;
        if (disk.path.trimmed().isEmpty()) r.addError(QStringLiteral("La ruta del disco está vacía."));
        if (disk.sizeGiB < 1) r.addError(QStringLiteral("El tamaño del disco debe ser al menos 1 GiB."));
        QFileInfo fi(disk.path);
        if (fi.exists()) r.addError(QStringLiteral("El disco ya existe: %1").arg(disk.path));
        QStorageInfo storage(fi.absolutePath());
        if (storage.isValid() && storage.bytesAvailable() < static_cast<qint64>(disk.sizeGiB) * 1024 * 1024 * 1024) {
            r.addWarning(QStringLiteral("Puede no haber espacio suficiente para el disco: %1").arg(disk.path));
        }
    }

    if (!caps.kvmAvailable) r.addWarning(QStringLiteral("KVM no está disponible; la VM usará emulación si es compatible, con menor rendimiento."));
    if (cfg.firmware == Firmware::Uefi && !caps.ovmfAvailable) r.addError(QStringLiteral("UEFI seleccionado pero OVMF no está disponible."));
    if (cfg.display == DisplayType::Vnc && !caps.libvncAvailable) r.addError(QStringLiteral("La consola VNC no está disponible en esta compilación."));

    return r;
}

} // namespace stellar::core
