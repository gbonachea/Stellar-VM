#include "backend/LibvirtDomainService.h"
#include "backend/DomainXmlBuilder.h"
#include "backend/LibvirtConnection.h"
#include "core/VMStateManager.h"
#include "utils/LibvirtError.h"
#include "utils/Logger.h"

#include <QMutexLocker>
#include <QDir>
#include <QDomDocument>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QXmlStreamReader>
#include <libvirt/libvirt.h>
#include <vector>

namespace stellar::backend {
using namespace stellar::core;
using namespace stellar::utils;

namespace {

QString imageDirectory() {
    return QDir::home().filePath(QStringLiteral(".local/share/libvirt/images"));
}

QDomDocument readDomainXml(virDomainPtr domain, unsigned int flags) {
    QDomDocument document;
    char *xml = virDomainGetXMLDesc(domain, flags);
    if (xml) {
        if (!document.setContent(QString::fromUtf8(xml))) document.clear();
        free(xml);
    }
    return document;
}

QStringList managedFilesIn(const QDomDocument &document) {
    QStringList files;
    const QString prefix = imageDirectory() + '/';
    auto add = [&](const QString &path) {
        if (QDir::isAbsolutePath(path) && QDir::cleanPath(path).startsWith(prefix))
            files.append(QDir::cleanPath(path));
    };
    const auto root = document.documentElement();
    const auto devices = root.firstChildElement(QStringLiteral("devices"));
    for (auto disk = devices.firstChildElement(QStringLiteral("disk"));
         !disk.isNull(); disk = disk.nextSiblingElement(QStringLiteral("disk"))) {
        if (disk.attribute(QStringLiteral("device")) == QStringLiteral("disk") &&
            disk.attribute(QStringLiteral("type")) == QStringLiteral("file") &&
            disk.firstChildElement(QStringLiteral("readonly")).isNull()) {
            add(disk.firstChildElement(QStringLiteral("source")).attribute(QStringLiteral("file")));
        }
    }
    add(root.firstChildElement(QStringLiteral("os")).firstChildElement(QStringLiteral("nvram")).text().trimmed());
    files.removeDuplicates();
    files.sort();
    return files;
}

bool referencesFiles(const QDomDocument &document, const QSet<QString> &files) {
    const auto sources = document.elementsByTagName(QStringLiteral("source"));
    for (int i = 0; i < sources.count(); ++i) {
        const auto path = sources.at(i).toElement().attribute(QStringLiteral("file"));
        if (!path.isEmpty() && files.contains(QFileInfo(path).canonicalFilePath())) return true;
    }
    const auto nvram = document.elementsByTagName(QStringLiteral("nvram"));
    for (int i = 0; i < nvram.count(); ++i) {
        const auto path = nvram.at(i).toElement().text().trimmed();
        if (!path.isEmpty() && files.contains(QFileInfo(path).canonicalFilePath())) return true;
    }
    return false;
}

QList<QDomElement> defaultNetworkAdapters(const QDomDocument &document) {
    QList<QDomElement> adapters;
    const auto devices = document.documentElement().firstChildElement(QStringLiteral("devices"));
    for (auto nic = devices.firstChildElement(QStringLiteral("interface"));
         !nic.isNull(); nic = nic.nextSiblingElement(QStringLiteral("interface"))) {
        const auto source = nic.firstChildElement(QStringLiteral("source"));
        if (nic.attribute(QStringLiteral("type")) == QStringLiteral("network") &&
            source.attribute(QStringLiteral("network")) == QStringLiteral("default")) {
            adapters.append(nic);
        }
    }
    return adapters;
}

bool defaultNetworkMissing(virConnectPtr connection) {
    virNetworkPtr *networks = nullptr;
    const int count = virConnectListAllNetworks(connection, &networks, 0);
    if (count < 0) return false;
    bool missing = true;
    for (int i = 0; i < count; ++i) {
        NetworkPtr network(networks[i]);
        if (QByteArray(virNetworkGetName(network.get())) == "default") missing = false;
    }
    free(networks);
    return missing;
}

bool switchToUserNetwork(virConnectPtr connection, virDomainPtr domain, QString &error) {
    if (!defaultNetworkMissing(connection)) return true;
    if (virDomainIsPersistent(domain) != 1 || virDomainHasManagedSaveImage(domain, 0) != 0) {
        error = QStringLiteral("No se puede cambiar la red de una VM temporal o con estado guardado.");
        return false;
    }
    char *xml = virDomainGetXMLDesc(domain, VIR_DOMAIN_XML_INACTIVE);
    if (!xml) {
        error = LibvirtError::message(QStringLiteral("No se pudo leer la configuración de la VM"));
        return false;
    }
    QDomDocument document;
    const auto parsed = document.setContent(QString::fromUtf8(xml));
    free(xml);
    if (!parsed) {
        error = QStringLiteral("No se pudo interpretar la configuración de la VM.");
        return false;
    }
    const auto adapters = defaultNetworkAdapters(document);
    if (adapters.isEmpty()) return true;
    for (auto nic : adapters) {
        nic.setAttribute(QStringLiteral("type"), QStringLiteral("user"));
        nic.removeChild(nic.firstChildElement(QStringLiteral("source")));
    }
    DomainPtr updated(virDomainDefineXML(connection, document.toByteArray().constData()));
    if (!updated) {
        error = LibvirtError::message(QStringLiteral("No se pudo cambiar la red de la VM"));
        return false;
    }
    return true;
}

DisplayInfo parseDisplay(const QString &xml) {
    DisplayInfo info;
    QXmlStreamReader r(xml);
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement() && r.name() == QLatin1String("graphics")) {
            const auto attrs = r.attributes();
            info.type = attrs.value("type").toString();
            const QString port = attrs.value("port").toString();
            info.port = port.toInt();
            info.address = attrs.value("listen").toString();
            // look for listen child
            while (!r.atEnd()) {
                r.readNext();
                if (r.isEndElement() && r.name() == QLatin1String("graphics")) break;
                if (r.isStartElement() && r.name() == QLatin1String("listen")) {
                    const auto la = r.attributes();
                    if (info.address.isEmpty()) info.address = la.value("address").toString();
                }
            }
            if (!info.type.isEmpty()) break;
        }
    }
    if (info.address.isEmpty()) info.address = "127.0.0.1";
    return info;
}

VMHardwareConfig parseHardwareBasics(const QString &xml, const QString &name, const QString &uuid) {
    VMHardwareConfig hw;
    hw.name = name;
    hw.uuid = uuid;
    QXmlStreamReader r(xml);
    while (!r.atEnd()) {
        r.readNext();
        if (!r.isStartElement()) continue;
        const auto n = r.name();
        if (n == QLatin1String("memory")) {
            const QString unit = r.attributes().value("unit").toString();
            const quint64 val = r.readElementText().toULongLong();
            if (unit == "KiB") hw.memoryMiB = static_cast<int>(val / 1024);
            else if (unit == "MiB") hw.memoryMiB = static_cast<int>(val);
            else if (unit == "GiB") hw.memoryMiB = static_cast<int>(val * 1024);
            else hw.memoryMiB = static_cast<int>(val / 1024);
        } else if (n == QLatin1String("vcpu")) {
            hw.vcpus = r.readElementText().toInt();
        } else if (n == QLatin1String("os")) {
            while (!r.atEnd()) {
                r.readNext();
                if (r.isEndElement() && r.name() == QLatin1String("os")) break;
                if (r.isStartElement() && r.name() == QLatin1String("type")) {
                    hw.machine = r.attributes().value("machine").toString();
                    r.readElementText();
                } else if (r.isStartElement() && r.name() == QLatin1String("loader")) {
                    hw.firmware = Firmware::Uefi;
                    hw.ovmfCodePath = r.readElementText();
                } else if (r.isStartElement() && r.name() == QLatin1String("nvram")) {
                    hw.nvramPath = r.readElementText();
                }
            }
        } else if (n == QLatin1String("graphics")) {
            const QString t = r.attributes().value("type").toString();
            if (t == "vnc") hw.display = DisplayType::Vnc;
            else if (t == "spice") hw.display = DisplayType::Spice;
        }
    }
    return hw;
}

VMDefinition domainToDefinition(virDomainPtr dom) {
    VMDefinition def;
    const char *name = virDomainGetName(dom);
    char uuidBuf[VIR_UUID_STRING_BUFLEN] = {};
    virDomainGetUUIDString(dom, uuidBuf);
    def.name = name ? QString::fromUtf8(name) : QString();
    def.uuid = QString::fromUtf8(uuidBuf);
    def.persistent = virDomainIsPersistent(dom) == 1;
    def.active = virDomainIsActive(dom) == 1;
    def.hasManagedSave = virDomainHasManagedSaveImage(dom, 0) == 1;

    int state = 0;
    int reason = 0;
    if (virDomainGetState(dom, &state, &reason, 0) == 0) {
        def.state = VMStateManager::fromLibvirtState(state, reason);
    } else if (def.hasManagedSave) {
        def.state = VmState::Saved;
    }

    char *xml = virDomainGetXMLDesc(dom, VIR_DOMAIN_XML_INACTIVE);
    if (xml) {
        def.domainXml = QString::fromUtf8(xml);
        def.hardware = parseHardwareBasics(def.domainXml, def.name, def.uuid);
        free(xml);
    } else {
        def.hardware.name = def.name;
        def.hardware.uuid = def.uuid;
    }
    return def;
}

} // namespace

LibvirtDomainService::LibvirtDomainService(LibvirtConnection *connection)
    : m_connection(connection) {}

QVector<VMDefinition> LibvirtDomainService::listDomains(QString &error) const {
    QVector<VMDefinition> out;
    if (!m_connection || !m_connection->isConnected()) {
        error = QStringLiteral("No hay conexión con libvirt.");
        return out;
    }
    const bool session = m_connection->uri() == QStringLiteral("qemu:///session");
    QMutexLocker lock(&m_connection->mutex());
    virDomainPtr *domains = nullptr;
    const int count = virConnectListAllDomains(m_connection->raw(), &domains, 0);
    if (count < 0) {
        error = LibvirtError::message(QStringLiteral("No se pudieron listar los dominios"));
        return out;
    }
    const bool sessionMissingDefault = session && count > 0 && defaultNetworkMissing(m_connection->raw());
    for (int i = 0; i < count; ++i) {
        auto vm = domainToDefinition(domains[i]);
        if (sessionMissingDefault && !vm.active && vm.persistent && !vm.hasManagedSave) {
            QDomDocument document;
            if (document.setContent(vm.domainXml))
                vm.usesDefaultNetwork = !defaultNetworkAdapters(document).isEmpty();
        }
        out.push_back(vm);
        virDomainFree(domains[i]);
    }
    free(domains);
    return out;
}

bool LibvirtDomainService::defineDomain(const VMHardwareConfig &config, QString &error, QString &createdUuid) {
    if (!m_connection || !m_connection->isConnected()) {
        error = QStringLiteral("No hay conexión con libvirt.");
        return false;
    }
    const QString xml = DomainXmlBuilder::build(config);
    qCDebug(lcVm).noquote() << "Defining domain XML:\n" << xml;

    QMutexLocker lock(&m_connection->mutex());
    virDomainPtr dom = virDomainDefineXML(m_connection->raw(), xml.toUtf8().constData());
    if (!dom) {
        error = LibvirtError::message(QStringLiteral("No se pudo definir la VM"));
        return false;
    }
    char uuidBuf[VIR_UUID_STRING_BUFLEN] = {};
    virDomainGetUUIDString(dom, uuidBuf);
    createdUuid = QString::fromUtf8(uuidBuf);
    virDomainFree(dom);
    qCInfo(lcVm) << "Defined domain" << config.name << createdUuid;
    return true;
}

bool LibvirtDomainService::startDomain(const QString &uuid, bool useSessionUserNetwork, QString &error) {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    const bool changeNetwork = useSessionUserNetwork && m_connection->uri() == QStringLiteral("qemu:///session");
    QMutexLocker lock(&m_connection->mutex());
    DomainPtr dom(virDomainLookupByUUIDString(m_connection->raw(), uuid.toUtf8().constData()));
    if (!dom) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return false; }
    if (virDomainIsActive(dom.get()) == 1) return true;
    if (changeNetwork && !switchToUserNetwork(m_connection->raw(), dom.get(), error)) return false;
    if (virDomainCreate(dom.get()) < 0) {
        error = LibvirtError::message(QStringLiteral("No se pudo iniciar la VM"));
        return false;
    }
    return true;
}

bool LibvirtDomainService::setMemory(const QString &uuid, int memoryMiB, QString &error) {
    QMutexLocker lock(&m_connection->mutex());
    auto *connection = m_connection->raw();
    if (!connection) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    DomainPtr domain(virDomainLookupByUUIDString(connection, uuid.toUtf8().constData()));
    if (!domain) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return false; }
    if (virDomainIsActive(domain.get()) != 0 || virDomainIsPersistent(domain.get()) != 1 ||
        virDomainHasManagedSaveImage(domain.get(), 0) != 0) {
        error = QStringLiteral("Apague la VM y asegúrese de que no tenga estado guardado antes de cambiar su RAM.");
        return false;
    }
    char *xml = virDomainGetXMLDesc(domain.get(), VIR_DOMAIN_XML_INACTIVE);
    if (!xml) { error = LibvirtError::message(QStringLiteral("No se pudo leer la configuración")); return false; }
    QDomDocument document;
    const auto parsed = document.setContent(QString::fromUtf8(xml));
    free(xml);
    if (!parsed) { error = QStringLiteral("No se pudo interpretar la configuración de la VM."); return false; }
    auto root = document.documentElement();
    for (const auto &name : {QStringLiteral("memory"), QStringLiteral("currentMemory")}) {
        auto element = root.firstChildElement(name);
        if (element.isNull()) {
            element = document.createElement(name);
            root.appendChild(element);
        }
        element.setAttribute(QStringLiteral("unit"), QStringLiteral("MiB"));
        while (element.hasChildNodes()) element.removeChild(element.firstChild());
        element.appendChild(document.createTextNode(QString::number(memoryMiB)));
    }
    DomainPtr updated(virDomainDefineXML(connection, document.toByteArray().constData()));
    if (!updated) { error = LibvirtError::message(QStringLiteral("No se pudo guardar la RAM")); return false; }
    return true;
}

bool LibvirtDomainService::shutdownDomain(const QString &uuid, QString &error) {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    QMutexLocker lock(&m_connection->mutex());
    DomainPtr dom(virDomainLookupByUUIDString(m_connection->raw(), uuid.toUtf8().constData()));
    if (!dom) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return false; }
    if (virDomainIsActive(dom.get()) != 1) return true;
    if (virDomainShutdown(dom.get()) < 0) {
        error = LibvirtError::message(QStringLiteral("No se pudo apagar la VM por ACPI"));
        return false;
    }
    return true;
}

bool LibvirtDomainService::forceOffDomain(const QString &uuid, QString &error) {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    QMutexLocker lock(&m_connection->mutex());
    DomainPtr dom(virDomainLookupByUUIDString(m_connection->raw(), uuid.toUtf8().constData()));
    if (!dom) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return false; }
    if (virDomainIsActive(dom.get()) != 1) return true;
    if (virDomainDestroy(dom.get()) < 0) {
        error = LibvirtError::message(QStringLiteral("No se pudo forzar el apagado de la VM"));
        return false;
    }
    return true;
}

bool LibvirtDomainService::pauseDomain(const QString &uuid, QString &error) {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    QMutexLocker lock(&m_connection->mutex());
    DomainPtr dom(virDomainLookupByUUIDString(m_connection->raw(), uuid.toUtf8().constData()));
    if (!dom) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return false; }
    if (virDomainSuspend(dom.get()) < 0) { error = LibvirtError::message(QStringLiteral("No se pudo pausar la VM")); return false; }
    return true;
}

bool LibvirtDomainService::resumeDomain(const QString &uuid, QString &error) {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    QMutexLocker lock(&m_connection->mutex());
    DomainPtr dom(virDomainLookupByUUIDString(m_connection->raw(), uuid.toUtf8().constData()));
    if (!dom) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return false; }
    if (virDomainResume(dom.get()) < 0) { error = LibvirtError::message(QStringLiteral("No se pudo reanudar la VM")); return false; }
    return true;
}

QStringList LibvirtDomainService::managedFiles(const QString &domainXml) {
    QDomDocument document;
    return document.setContent(domainXml) ? managedFilesIn(document) : QStringList{};
}

bool LibvirtDomainService::undefineDomain(const QString &uuid, const QStringList &confirmedFiles, QString &error) {
    if (!m_connection) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    QMutexLocker lock(&m_connection->mutex());
    auto *connection = m_connection->raw();
    if (!connection) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    DomainPtr dom(virDomainLookupByUUIDString(connection, uuid.toUtf8().constData()));
    if (!dom) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return false; }
    if (virDomainIsActive(dom.get()) != 0 || virDomainIsPersistent(dom.get()) != 1) {
        error = QStringLiteral("Solo se puede eliminar una VM persistente que esté apagada.");
        return false;
    }
    const int snapshots = virDomainSnapshotNum(dom.get(), 0);
    if (snapshots != 0) {
        error = snapshots < 0
            ? LibvirtError::message(QStringLiteral("No se pudieron comprobar los snapshots de la VM"))
            : QStringLiteral("La VM tiene snapshots. No se eliminó para evitar perder datos de la cadena de discos.");
        return false;
    }

    const auto document = readDomainXml(dom.get(), VIR_DOMAIN_XML_INACTIVE);
    if (document.documentElement().isNull() || managedFilesIn(document) != confirmedFiles) {
        error = QStringLiteral("No se pudo comprobar la lista de archivos. Actualiza y vuelve a confirmar.");
        return false;
    }
    QSet<QString> existingFiles;
    for (const auto &path : confirmedFiles) {
        const QFileInfo info(path);
        const QFileInfo parent(info.absolutePath());
        if (info.isSymLink() || (parent.exists() && parent.canonicalFilePath() != info.absolutePath()) ||
            (info.exists() && (!info.isFile() || info.canonicalFilePath() != path || !parent.isWritable()))) {
            error = QStringLiteral("El archivo no se puede eliminar de forma segura: %1").arg(path);
            return false;
        }
        if (info.exists()) existingFiles.insert(path);
    }
    if (!existingFiles.isEmpty()) {
        virDomainPtr *domains = nullptr;
        const int count = virConnectListAllDomains(connection, &domains, 0);
        if (count < 0) {
            error = LibvirtError::message(QStringLiteral("No se pudo comprobar si los discos están compartidos"));
            return false;
        }
        std::vector<DomainPtr> others;
        for (int i = 0; i < count; ++i) others.emplace_back(domains[i]);
        free(domains);
        for (const auto &other : others) {
            char otherUuid[VIR_UUID_STRING_BUFLEN] = {};
            if (virDomainGetUUIDString(other.get(), otherUuid) == 0 && uuid == QString::fromLatin1(otherUuid)) continue;
            const auto current = readDomainXml(other.get(), 0);
            const auto persistent = virDomainIsPersistent(other.get());
            const auto inactive = persistent == 1 ? readDomainXml(other.get(), VIR_DOMAIN_XML_INACTIVE) : QDomDocument();
            if (current.documentElement().isNull() || persistent < 0 ||
                (persistent == 1 && inactive.documentElement().isNull()) ||
                referencesFiles(current, existingFiles) || referencesFiles(inactive, existingFiles)) {
                error = QStringLiteral("No se pudo descartar que «%1» use esos archivos. No se eliminó la VM.")
                    .arg(QString::fromUtf8(virDomainGetName(other.get())));
                return false;
            }
        }
    }

    unsigned int flags = VIR_DOMAIN_UNDEFINE_MANAGED_SAVE;
    const auto os = document.documentElement().firstChildElement(QStringLiteral("os"));
    if (!os.firstChildElement(QStringLiteral("nvram")).isNull()) flags |= VIR_DOMAIN_UNDEFINE_KEEP_NVRAM;
    if (virDomainUndefineFlags(dom.get(), flags) < 0) {
        error = LibvirtError::message(QStringLiteral("No se pudo eliminar la definición de la VM"));
        return false;
    }
    QStringList failed;
    for (const auto &path : confirmedFiles) {
        if (existingFiles.contains(path) && !QFile::remove(path) && QFileInfo::exists(path)) failed.append(path);
    }
    if (!failed.isEmpty()) {
        error = QStringLiteral("Se eliminó la VM, pero no se pudieron borrar estos archivos:\n%1").arg(failed.join('\n'));
        return false;
    }
    return true;
}

VMDefinition LibvirtDomainService::getDomain(const QString &uuid, QString &error) const {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return {}; }
    QMutexLocker lock(&m_connection->mutex());
    DomainPtr dom(virDomainLookupByUUIDString(m_connection->raw(), uuid.toUtf8().constData()));
    if (!dom) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return {}; }
    return domainToDefinition(dom.get());
}

DisplayInfo LibvirtDomainService::getDisplayInfo(const QString &uuid, QString &error) const {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return {}; }
    QMutexLocker lock(&m_connection->mutex());
    DomainPtr dom(virDomainLookupByUUIDString(m_connection->raw(), uuid.toUtf8().constData()));
    if (!dom) { error = LibvirtError::message(QStringLiteral("No se encontró la VM")); return {}; }
    char *xml = virDomainGetXMLDesc(dom.get(), 0);
    if (!xml) { error = LibvirtError::message(QStringLiteral("No se pudo obtener el XML de la VM")); return {}; }
    const QString xmlStr = QString::fromUtf8(xml);
    free(xml);
    DisplayInfo info = parseDisplay(xmlStr);
    // For VNC autoport, port may be -1 in inactive XML; get from live XML
    if (info.port <= 0 && virDomainIsActive(dom.get()) == 1) {
        char *live = virDomainGetXMLDesc(dom.get(), 0);
        if (live) { info = parseDisplay(QString::fromUtf8(live)); free(live); }
    }
    if (info.port <= 0) error = QStringLiteral("La VM no tiene una consola gráfica activa.");
    return info;
}

bool LibvirtDomainService::domainNameExists(const QString &name, QString &error) const {
    if (!m_connection || !m_connection->isConnected()) { error = QStringLiteral("No hay conexión con libvirt."); return false; }
    QMutexLocker lock(&m_connection->mutex());
    DomainPtr dom(virDomainLookupByName(m_connection->raw(), name.toUtf8().constData()));
    return static_cast<bool>(dom);
}

} // namespace stellar::backend
