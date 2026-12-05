#include "backend/HostCapabilityService.h"
#include "backend/LibvirtConnection.h"
#include "utils/Logger.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSysInfo>
#include <QThread>
#include <libvirt/libvirt.h>

namespace stellar::backend {

HostCapabilityService::HostCapabilityService(LibvirtConnection *connection)
    : m_connection(connection) {}

static bool commandExists(const QString &name) {
    QProcess p;
    p.start("sh", {"-lc", QString("command -v %1 >/dev/null 2>&1").arg(name)});
    p.waitForFinished(2000);
    return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

static QString readProcMemMiB() {
    QFile f("/proc/meminfo");
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine());
        if (line.startsWith("MemTotal:")) {
            const auto parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            if (parts.size() >= 2) return parts[1];
        }
    }
    return {};
}

HostCapabilities HostCapabilityService::detect() const {
    HostCapabilities caps;
    caps.libvncAvailable =
#ifdef STELLARVM_HAS_VNC
        STELLARVM_HAS_VNC;
#else
        false;
#endif
    caps.defaultUri = LibvirtConnection::defaultUri();
    caps.hostCpus = QThread::idealThreadCount();
    bool ok = false;
    const quint64 memKb = readProcMemMiB().toULongLong(&ok);
    caps.hostMemoryMiB = ok ? memKb / 1024 : 0;

    caps.kvmAvailable = QFileInfo::exists("/dev/kvm");
    caps.qemuAvailable = commandExists("qemu-system-x86_64");
    caps.swtpmAvailable = commandExists("swtpm");

    const QStringList ovmfCandidates = {
        "/usr/share/OVMF/OVMF_CODE_4M.fd",
        "/usr/share/OVMF/OVMF_CODE_4M.secboot.fd",
        "/usr/share/OVMF/OVMF_CODE.fd",
        "/usr/share/OVMF/OVMF_CODE.secboot.fd",
        "/usr/share/edk2/ovmf/OVMF_CODE.fd",
    };
    for (const QString &p : ovmfCandidates) {
        if (QFileInfo::exists(p)) caps.ovmfCodePaths << p;
    }
    const QStringList varsCandidates = {
        "/usr/share/OVMF/OVMF_VARS_4M.fd",
        "/usr/share/OVMF/OVMF_VARS_4M.ms.fd",
        "/usr/share/OVMF/OVMF_VARS.fd",
        "/usr/share/edk2/ovmf/OVMF_VARS.fd",
    };
    for (const QString &p : varsCandidates) {
        if (QFileInfo::exists(p)) caps.ovmfVarsPaths << p;
    }
    caps.ovmfAvailable = !caps.ovmfCodePaths.isEmpty() && !caps.ovmfVarsPaths.isEmpty();

    if (m_connection && m_connection->isConnected()) {
        QMutexLocker lock(&m_connection->mutex());
        virConnectPtr conn = m_connection->raw();
        if (conn) {
            caps.libvirtConnected = true;
            unsigned long libVer = 0;
            unsigned long hvVer = 0;
            const char *hvType = nullptr;
            if (virConnectGetLibVersion(conn, &libVer) == 0) {
                caps.libvirtVersion = QString("%1.%2.%3").arg(libVer / 1000000).arg((libVer / 1000) % 1000).arg(libVer % 1000);
            }
            hvType = virConnectGetType(conn);
            if (virConnectGetVersion(conn, &hvVer) == 0) {
                const QString ver = QString("%1.%2.%3").arg(hvVer / 1000000).arg((hvVer / 1000) % 1000).arg(hvVer % 1000);
                caps.hypervisorVersion = hvType ? QString("%1 %2").arg(QString::fromUtf8(hvType), ver) : ver;
            }
            if (hvType) {}

            char *capsXml = virConnectGetCapabilities(conn);
            if (capsXml) {
                const QString xml = QString::fromUtf8(capsXml);
                if (xml.contains("<domain type='kvm'")) caps.kvmAvailable = caps.kvmAvailable && true;
                free(capsXml);
            }
        }
    }

    if (!caps.kvmAvailable) caps.warnings << QStringLiteral("KVM no disponible; se puede usar emulación TCG con menor rendimiento.");
    if (!caps.ovmfAvailable) caps.warnings << QStringLiteral("OVMF no encontrado; UEFI no estará disponible.");
    if (!caps.swtpmAvailable) caps.warnings << QStringLiteral("swtpm no encontrado; TPM virtual no estará disponible.");
    if (!caps.libvncAvailable) caps.warnings << QStringLiteral("Consola VNC no compilada; instale libvncserver-dev.");

    return caps;
}

} // namespace stellar::backend
