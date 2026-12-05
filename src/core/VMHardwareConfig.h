#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

namespace stellar::core {

enum class DiskBus { Virtio, Sata, Scsi, Ide };
enum class DiskFormat { Qcow2, Raw };
enum class Firmware { Bios, Uefi };
enum class DisplayType { Vnc, Spice, None };
enum class NetworkMode { Nat, User, Bridge, Isolated, Disconnected };

struct DiskConfig {
    QString path;
    DiskFormat format = DiskFormat::Qcow2;
    DiskBus bus = DiskBus::Virtio;
    int sizeGiB = 20;
    bool isCdrom = false;
    bool readonly = false;
    QString device; // vda, sda, hdc etc, auto if empty
};

struct NetworkConfig {
    NetworkMode mode = NetworkMode::Nat;
    QString source; // default, bridge name, network name
    QString model = "virtio";
    QString mac;
};

struct VMHardwareConfig {
    QString name;
    QString uuid;
    QString osType = "hvm";
    QString osVariant; // e.g. ubuntu24.04

    int memoryMiB = 4096;
    int vcpus = 2;
    QString cpuMode = "host-passthrough";
    QString machine = "q35";

    Firmware firmware = Firmware::Bios;
    QString ovmfCodePath;
    QString ovmfVarsTemplatePath;
    QString nvramPath;

    DisplayType display = DisplayType::Vnc;
    QString videoModel = "virtio";
    bool enable3d = false;

    QVector<DiskConfig> disks;
    NetworkConfig network;
    QString installIsoPath;
    bool bootFromCdromFirst = true;
};

QString diskBusToString(DiskBus bus);
DiskBus diskBusFromString(const QString &s);
QString diskFormatToString(DiskFormat fmt);
DiskFormat diskFormatFromString(const QString &s);
QString firmwareToString(Firmware fw);
QString displayTypeToString(DisplayType t);

} // namespace stellar::core
