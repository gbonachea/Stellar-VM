#pragma once
#include "core/VMDefinition.h"
#include "core/VMHardwareConfig.h"
#include <QString>
#include <QStringList>
#include <QVector>

namespace stellar::backend {

class LibvirtConnection;

struct DisplayInfo {
    QString type; // vnc, spice
    QString address;
    int port = -1;
};

class LibvirtDomainService {
public:
    explicit LibvirtDomainService(LibvirtConnection *connection);

    QVector<stellar::core::VMDefinition> listDomains(QString &error) const;
    bool defineDomain(const stellar::core::VMHardwareConfig &config, QString &error, QString &createdUuid);
    bool startDomain(const QString &uuid, bool useSessionUserNetwork, QString &error);
    bool setMemory(const QString &uuid, int memoryMiB, QString &error);
    bool shutdownDomain(const QString &uuid, QString &error);
    bool forceOffDomain(const QString &uuid, QString &error);
    bool pauseDomain(const QString &uuid, QString &error);
    bool resumeDomain(const QString &uuid, QString &error);
    bool undefineDomain(const QString &uuid, const QStringList &confirmedFiles, QString &error);
    static QStringList managedFiles(const QString &domainXml);
    stellar::core::VMDefinition getDomain(const QString &uuid, QString &error) const;
    DisplayInfo getDisplayInfo(const QString &uuid, QString &error) const;
    bool domainNameExists(const QString &name, QString &error) const;

private:
    LibvirtConnection *m_connection = nullptr;
};

} // namespace stellar::backend
