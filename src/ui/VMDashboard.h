#pragma once
#include "core/VMDefinition.h"
#include <QWidget>
#include <QVector>

class QListWidget;
class QListWidgetItem;

class VMDashboard : public QWidget {
    Q_OBJECT
public:
    explicit VMDashboard(QWidget *parent = nullptr);
    void setVms(const QVector<stellar::core::VMDefinition> &vms);
    QString selectedUuid() const;
    void selectUuid(const QString &uuid);

signals:
    void vmSelected(const QString &uuid);
    void vmActivated(const QString &uuid);

private:
    QListWidget *m_list = nullptr;
};
