#include "core/VMManager.h"
#include "utils/Logger.h"
#include <QFile>
#include <QMetaObject>

namespace stellar::core {
using namespace stellar::backend;

VMManager::VMManager(QObject *parent)
    : QObject(parent),
      m_connection(this),
      m_caps(&m_connection),
      m_domains(&m_connection),
      m_networks(&m_connection),
      m_tasks(this) {
    connect(&m_tasks, &VMTaskManager::taskStarted, this, &VMManager::taskStarted);
    connect(&m_tasks, &VMTaskManager::taskFinished, this, &VMManager::taskFinished);
    connect(&m_tasks, &VMTaskManager::taskError, this, [this](const QString &, const QString &err) { emit errorOccurred(err); });
}

bool VMManager::initialize(const QString &uri) {
    QString target = uri.isEmpty() ? LibvirtConnection::defaultUri() : uri;
    if (!m_connection.connectTo(target)) {
        if (uri.isEmpty() && target == QStringLiteral("qemu:///system")) {
            qCWarning(lcLibvirt) << "System connection failed, falling back to qemu:///session";
            target = QStringLiteral("qemu:///session");
            if (!m_connection.connectTo(target)) {
                setError(m_connection.lastError());
                emit connectionStateChanged(false);
                return false;
            }
        } else {
            setError(m_connection.lastError());
            emit connectionStateChanged(false);
            return false;
        }
    }
    QString netErr;
    if (target == QStringLiteral("qemu:///system") && !m_networks.ensureDefaultNetwork(netErr)) {
        qCWarning(lcLibvirt) << "Default network not ready:" << netErr;
        emit infoMessage(netErr);
    }
    emit connectionStateChanged(true);
    refresh();
    return true;
}

void VMManager::refresh() {
    QString err;
    auto list = m_domains.listDomains(err);
    if (!err.isEmpty()) {
        setError(err);
        emit errorOccurred(err);
        return;
    }
    m_vms = list;
    emit vmsChanged();
}

const QVector<VMDefinition> &VMManager::vms() const { return m_vms; }

HostCapabilities VMManager::capabilities() const { return m_caps.detect(); }

QString VMManager::connectionUri() const { return m_connection.uri(); }
bool VMManager::isConnected() const { return m_connection.isConnected(); }
QString VMManager::lastError() const { return m_lastError; }

void VMManager::setError(const QString &msg) {
    m_lastError = msg;
    qCWarning(lcVm) << msg;
}

VMDefinition VMManager::findByUuid(const QString &uuid) const {
    for (const auto &vm : m_vms) if (vm.uuid == uuid) return vm;
    return {};
}

ValidationResult VMManager::validate(const VMHardwareConfig &cfg) const {
    QString err;
    const bool exists = m_domains.domainNameExists(cfg.name, err);
    return m_validator.validate(cfg, capabilities(), exists);
}

void VMManager::createVm(const VMHardwareConfig &cfg) {
    m_tasks.run(QStringLiteral("Creando VM %1").arg(cfg.name), [this, cfg]() {
        // Validate
        QString nameErr;
        const bool exists = m_domains.domainNameExists(cfg.name, nameErr);
        auto caps = m_caps.detect();
        auto vr = m_validator.validate(cfg, caps, exists);
        if (!vr.ok) {
            const QString msg = vr.errors.join("\n");
            QMetaObject::invokeMethod(this, [this, msg]() { emit errorOccurred(msg); }, Qt::QueuedConnection);
            return;
        }

        // Create disks
        QStringList createdDisks;
        for (const auto &disk : cfg.disks) {
            if (disk.isCdrom) continue;
            auto res = m_storage.createDisk(disk.path, disk.format, disk.sizeGiB);
            if (!res.ok) {
                for (const QString &p : createdDisks) QFile::remove(p);
                QMetaObject::invokeMethod(this, [this, res]() { emit errorOccurred(res.message); }, Qt::QueuedConnection);
                return;
            }
            createdDisks << disk.path;
        }

        QString netErr;
        if (cfg.network.mode == NetworkMode::Nat) m_networks.ensureDefaultNetwork(netErr);

        QString uuid;
        QString defErr;
        if (!m_domains.defineDomain(cfg, defErr, uuid)) {
            for (const QString &p : createdDisks) QFile::remove(p);
            QMetaObject::invokeMethod(this, [this, defErr]() { emit errorOccurred(defErr); }, Qt::QueuedConnection);
            return;
        }

        QMetaObject::invokeMethod(this, [this, uuid, name = cfg.name]() {
            emit infoMessage(QStringLiteral("VM '%1' creada correctamente.").arg(name));
            emit vmCreated(uuid);
            refresh();
        }, Qt::QueuedConnection);
    });
}

void VMManager::startVm(const QString &uuid, bool useSessionUserNetwork) {
    m_tasks.run(QStringLiteral("Iniciando VM"), [this, uuid, useSessionUserNetwork]() {
        QString err;
        if (!m_domains.startDomain(uuid, useSessionUserNetwork, err)) {
            QMetaObject::invokeMethod(this, [this, err]() { emit errorOccurred(err); }, Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(this, [this, uuid]() {
            refresh();
            emit vmStarted(uuid);
        }, Qt::QueuedConnection);
    });
}

void VMManager::shutdownVm(const QString &uuid) {
    m_tasks.run(QStringLiteral("Apagando VM"), [this, uuid]() {
        QString err;
        if (!m_domains.shutdownDomain(uuid, err)) {
            QMetaObject::invokeMethod(this, [this, err]() { emit errorOccurred(err); }, Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(this, [this]() { refresh(); }, Qt::QueuedConnection);
    });
}

void VMManager::setVmMemory(const QString &uuid, int memoryMiB) {
    m_tasks.run(QStringLiteral("Guardando la RAM de la VM"), [this, uuid, memoryMiB]() {
        QString error;
        const auto totalMiB = m_caps.detect().hostMemoryMiB;
        if (memoryMiB < 512 || (totalMiB > 0 && static_cast<quint64>(memoryMiB) > totalMiB))
            error = QStringLiteral("La RAM debe estar entre 512 MiB y la memoria total del anfitrión.");
        else
            m_domains.setMemory(uuid, memoryMiB, error);
        QMetaObject::invokeMethod(this, [this, error]() {
            if (error.isEmpty()) refresh();
            else emit errorOccurred(error);
        }, Qt::QueuedConnection);
    });
}

void VMManager::forceOffVm(const QString &uuid) {
    m_tasks.run(QStringLiteral("Forzando apagado"), [this, uuid]() {
        QString err;
        if (!m_domains.forceOffDomain(uuid, err)) {
            QMetaObject::invokeMethod(this, [this, err]() { emit errorOccurred(err); }, Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(this, [this]() { refresh(); }, Qt::QueuedConnection);
    });
}

void VMManager::pauseVm(const QString &uuid) {
    m_tasks.run(QStringLiteral("Pausando VM"), [this, uuid]() {
        QString err;
        if (!m_domains.pauseDomain(uuid, err)) {
            QMetaObject::invokeMethod(this, [this, err]() { emit errorOccurred(err); }, Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(this, [this]() { refresh(); }, Qt::QueuedConnection);
    });
}

void VMManager::resumeVm(const QString &uuid) {
    m_tasks.run(QStringLiteral("Reanudando VM"), [this, uuid]() {
        QString err;
        if (!m_domains.resumeDomain(uuid, err)) {
            QMetaObject::invokeMethod(this, [this, err]() { emit errorOccurred(err); }, Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(this, [this]() { refresh(); }, Qt::QueuedConnection);
    });
}

void VMManager::deleteVm(const QString &uuid, const QStringList &confirmedFiles) {
    m_tasks.run(QStringLiteral("Eliminando VM"), [this, uuid, confirmedFiles]() {
        QString err;
        if (!m_domains.undefineDomain(uuid, confirmedFiles, err)) {
            QMetaObject::invokeMethod(this, [this, err]() {
                refresh();
                emit errorOccurred(err);
            }, Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(this, [this, uuid]() {
            emit vmDeleted(uuid);
            refresh();
        }, Qt::QueuedConnection);
    });
}

DisplayInfo VMManager::displayInfo(const QString &uuid, QString &error) const {
    return m_domains.getDisplayInfo(uuid, error);
}

} // namespace stellar::core
