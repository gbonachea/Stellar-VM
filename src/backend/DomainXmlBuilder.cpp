#include "backend/DomainXmlBuilder.h"
#include <QUuid>
#include <QXmlStreamWriter>

namespace stellar::backend {

QString DomainXmlBuilder::build(const stellar::core::VMHardwareConfig &cfg) {
    QString out;
    QXmlStreamWriter w(&out);
    w.setAutoFormatting(true);
    w.writeStartDocument();
    w.writeStartElement("domain");
    w.writeAttribute("type", "kvm");
    w.writeTextElement("name", cfg.name);
    if (!cfg.uuid.isEmpty()) w.writeTextElement("uuid", cfg.uuid);

    w.writeStartElement("memory");
    w.writeAttribute("unit", "MiB");
    w.writeCharacters(QString::number(cfg.memoryMiB));
    w.writeEndElement();
    w.writeStartElement("currentMemory");
    w.writeAttribute("unit", "MiB");
    w.writeCharacters(QString::number(cfg.memoryMiB));
    w.writeEndElement();

    w.writeStartElement("vcpu");
    w.writeAttribute("placement", "static");
    w.writeCharacters(QString::number(cfg.vcpus));
    w.writeEndElement();

    w.writeStartElement("os");
    w.writeStartElement("type");
    w.writeAttribute("arch", "x86_64");
    w.writeAttribute("machine", cfg.machine.isEmpty() ? "q35" : cfg.machine);
    w.writeCharacters("hvm");
    w.writeEndElement();
    if (cfg.firmware == stellar::core::Firmware::Uefi) {
        w.writeStartElement("loader");
        w.writeAttribute("readonly", "yes");
        w.writeAttribute("type", "pflash");
        w.writeCharacters(cfg.ovmfCodePath.isEmpty() ? "/usr/share/OVMF/OVMF_CODE_4M.fd" : cfg.ovmfCodePath);
        w.writeEndElement();
        if (!cfg.nvramPath.isEmpty()) {
            w.writeStartElement("nvram");
            if (!cfg.ovmfVarsTemplatePath.isEmpty()) w.writeAttribute("template", cfg.ovmfVarsTemplatePath);
            w.writeCharacters(cfg.nvramPath);
            w.writeEndElement();
        }
    }
    // Boot order: cdrom first if installing
    if (cfg.bootFromCdromFirst && !cfg.installIsoPath.isEmpty()) {
        w.writeEmptyElement("boot");
        w.writeAttribute("dev", "cdrom");
        w.writeEmptyElement("boot");
        w.writeAttribute("dev", "hd");
    } else {
        w.writeEmptyElement("boot");
        w.writeAttribute("dev", "hd");
        if (!cfg.installIsoPath.isEmpty()) {
            w.writeEmptyElement("boot");
            w.writeAttribute("dev", "cdrom");
        }
    }
    w.writeEndElement(); // os

    w.writeStartElement("features");
    w.writeEmptyElement("acpi");
    w.writeEmptyElement("apic");
    w.writeEndElement();

    w.writeStartElement("cpu");
    w.writeAttribute("mode", cfg.cpuMode.isEmpty() ? "host-passthrough" : cfg.cpuMode);
    w.writeAttribute("check", "none");
    w.writeEndElement();

    w.writeStartElement("clock");
    w.writeAttribute("offset", "utc");
    w.writeEndElement();

    w.writeTextElement("on_poweroff", "destroy");
    w.writeTextElement("on_reboot", "restart");
    w.writeTextElement("on_crash", "destroy");

    w.writeStartElement("devices");
    w.writeTextElement("emulator", "/usr/bin/qemu-system-x86_64");

    int virtioIndex = 0;
    int sataIndex = 0;
    for (const auto &disk : cfg.disks) {
        if (disk.isCdrom) continue;
        w.writeStartElement("disk");
        w.writeAttribute("type", "file");
        w.writeAttribute("device", "disk");
        w.writeEmptyElement("driver");
        w.writeAttribute("name", "qemu");
        w.writeAttribute("type", diskFormatToString(disk.format));
        w.writeEmptyElement("source");
        w.writeAttribute("file", disk.path);
        QString dev = disk.device;
        if (dev.isEmpty()) {
            if (disk.bus == stellar::core::DiskBus::Virtio) dev = QString("vd%1").arg(QChar('a' + virtioIndex++));
            else dev = QString("sd%1").arg(QChar('a' + sataIndex++));
        }
        w.writeEmptyElement("target");
        w.writeAttribute("dev", dev);
        w.writeAttribute("bus", diskBusToString(disk.bus));
        w.writeEndElement(); // disk
    }

    // CDROM / ISO
    if (!cfg.installIsoPath.isEmpty()) {
        w.writeStartElement("disk");
        w.writeAttribute("type", "file");
        w.writeAttribute("device", "cdrom");
        w.writeEmptyElement("driver");
        w.writeAttribute("name", "qemu");
        w.writeAttribute("type", "raw");
        w.writeEmptyElement("source");
        w.writeAttribute("file", cfg.installIsoPath);
        w.writeEmptyElement("target");
        w.writeAttribute("dev", "sdc");
        w.writeAttribute("bus", "sata");
        w.writeEmptyElement("readonly");
        w.writeEndElement();
    }

    // Network
    if (cfg.network.mode != stellar::core::NetworkMode::Disconnected) {
        w.writeStartElement("interface");
        if (cfg.network.mode == stellar::core::NetworkMode::User) {
            w.writeAttribute("type", "user");
        } else if (cfg.network.mode == stellar::core::NetworkMode::Nat) {
            w.writeAttribute("type", "network");
            w.writeEmptyElement("source");
            w.writeAttribute("network", cfg.network.source.isEmpty() ? "default" : cfg.network.source);
        } else if (cfg.network.mode == stellar::core::NetworkMode::Bridge) {
            w.writeAttribute("type", "bridge");
            w.writeEmptyElement("source");
            w.writeAttribute("bridge", cfg.network.source);
        } else if (cfg.network.mode == stellar::core::NetworkMode::Isolated) {
            w.writeAttribute("type", "network");
            w.writeEmptyElement("source");
            w.writeAttribute("network", cfg.network.source.isEmpty() ? "default" : cfg.network.source);
        }
        if (!cfg.network.mac.isEmpty()) {
            w.writeEmptyElement("mac");
            w.writeAttribute("address", cfg.network.mac);
        }
        w.writeEmptyElement("model");
        w.writeAttribute("type", cfg.network.model.isEmpty() ? "virtio" : cfg.network.model);
        w.writeEndElement();
    }

    // Graphics
    if (cfg.display == stellar::core::DisplayType::Vnc) {
        w.writeStartElement("graphics");
        w.writeAttribute("type", "vnc");
        w.writeAttribute("port", "-1");
        w.writeAttribute("autoport", "yes");
        w.writeAttribute("listen", "127.0.0.1");
        w.writeEmptyElement("listen");
        w.writeAttribute("type", "address");
        w.writeAttribute("address", "127.0.0.1");
        w.writeEndElement();
    } else if (cfg.display == stellar::core::DisplayType::Spice) {
        w.writeStartElement("graphics");
        w.writeAttribute("type", "spice");
        w.writeAttribute("autoport", "yes");
        w.writeAttribute("listen", "127.0.0.1");
        w.writeEndElement();
    }

    w.writeStartElement("video");
    w.writeEmptyElement("model");
    w.writeAttribute("type", cfg.videoModel.isEmpty() ? "virtio" : cfg.videoModel);
    w.writeEndElement();

    w.writeEmptyElement("memballoon");
    w.writeAttribute("model", "virtio");

    w.writeStartElement("rng");
    w.writeAttribute("model", "virtio");
    w.writeStartElement("backend");
    w.writeAttribute("model", "random");
    w.writeCharacters("/dev/urandom");
    w.writeEndElement();
    w.writeEndElement();

    w.writeEndElement(); // devices
    w.writeEndElement(); // domain
    w.writeEndDocument();
    return out;
}

} // namespace stellar::backend
