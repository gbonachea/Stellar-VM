#pragma once
#include "utils/LibvirtError.h"
#include <QObject>
#include <QMutex>
#include <QString>
#include <libvirt/libvirt.h>

namespace stellar::backend {

class LibvirtConnection : public QObject {
    Q_OBJECT
public:
    explicit LibvirtConnection(QObject *parent = nullptr);
    ~LibvirtConnection() override;

    bool connectTo(const QString &uri);
    void disconnect();
    bool isConnected() const;
    QString uri() const;
    QString lastError() const;

    virConnectPtr raw() const;
    QMutex &mutex();

    static QString defaultUri();

signals:
    void connected(const QString &uri);
    void disconnected();
    void errorOccurred(const QString &message);

private:
    mutable QMutex m_mutex;
    stellar::utils::ConnectPtr m_conn;
    QString m_uri;
    QString m_lastError;
};

} // namespace stellar::backend
