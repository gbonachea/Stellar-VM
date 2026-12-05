#pragma once
#include "backend/HostCapabilityService.h"
#include "backend/LibvirtConnection.h"
#include "backend/LibvirtDomainService.h"
#include "backend/LibvirtNetworkService.h"
#include "backend/LibvirtStorageService.h"
#include "core/VMDefinition.h"
#include "core/VMTaskManager.h"
#include "core/VMValidationService.h"
#include <QObject>
#include <QVector>

namespace stellar::core {

class VMManager : public QObject {
    Q_OBJECT
public:
    explicit VMManager(QObject *parent = nullptr);

    bool initialize(const QString &uri = QString());
    void refresh();
    const QVector<VMDefinition> &vms() const;
    stellar::backend::HostCapabilities capabilities() const;
    QString connectionUri() const;
    bool isConnected() const;
    QString lastError() const;

    ValidationResult validate(const VMHardwareConfig &cfg) const;
    void createVm(const VMHardwareConfig &cfg);
    void startVm(const QString &uuid, bool useSessionUserNetwork = false);
    void setVmMemory(const QString &uuid, int memoryMiB);
    void shutdownVm(const QString &uuid);
    void forceOffVm(const QString &uuid);
    void pauseVm(const QString &uuid);
    void resumeVm(const QString &uuid);
    void deleteVm(const QString &uuid, const QStringList &confirmedFiles);
    stellar::backend::DisplayInfo displayInfo(const QString &uuid, QString &error) const;

signals:
    void vmsChanged();
    void connectionStateChanged(bool connected);
    void errorOccurred(const QString &message);
    void infoMessage(const QString &message);
    void taskStarted(const QString &description);
    void taskFinished(const QString &description);
    void vmCreated(const QString &uuid);
    void vmStarted(const QString &uuid);
    void vmDeleted(const QString &uuid);

private:
    void setError(const QString &msg);
    VMDefinition findByUuid(const QString &uuid) const;

    stellar::backend::LibvirtConnection m_connection;
    stellar::backend::HostCapabilityService m_caps;
    stellar::backend::LibvirtStorageService m_storage;
    stellar::backend::LibvirtDomainService m_domains;
    stellar::backend::LibvirtNetworkService m_networks;
    VMValidationService m_validator;
    VMTaskManager m_tasks;
    QVector<VMDefinition> m_vms;
    QString m_lastError;
};

} // namespace stellar::core
