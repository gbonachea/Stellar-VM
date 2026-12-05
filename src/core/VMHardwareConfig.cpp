#include "core/VMHardwareConfig.h"

namespace stellar::core {

QString diskBusToString(DiskBus bus) {
    switch (bus) {
    case DiskBus::Virtio: return "virtio";
    case DiskBus::Sata: return "sata";
    case DiskBus::Scsi: return "scsi";
    case DiskBus::Ide: return "ide";
    }
    return "virtio";
}

DiskBus diskBusFromString(const QString &s) {
    const QString v = s.toLower();
    if (v == "sata") return DiskBus::Sata;
    if (v == "scsi") return DiskBus::Scsi;
    if (v == "ide") return DiskBus::Ide;
    return DiskBus::Virtio;
}

QString diskFormatToString(DiskFormat fmt) {
    return fmt == DiskFormat::Raw ? "raw" : "qcow2";
}

DiskFormat diskFormatFromString(const QString &s) {
    return s.toLower() == "raw" ? DiskFormat::Raw : DiskFormat::Qcow2;
}

QString firmwareToString(Firmware fw) {
    return fw == Firmware::Uefi ? "uefi" : "bios";
}

QString displayTypeToString(DisplayType t) {
    switch (t) {
    case DisplayType::Vnc: return "vnc";
    case DisplayType::Spice: return "spice";
    case DisplayType::None: return "none";
    }
    return "vnc";
}

} // namespace stellar::core
