#pragma once
#include <QObject>
#include <QFuture>
#include <QRunnable>
#include <QThreadPool>
#include <functional>

namespace stellar::core {

class VMTaskManager : public QObject {
    Q_OBJECT
public:
    explicit VMTaskManager(QObject *parent = nullptr);

    void run(const QString &description, std::function<void()> task, std::function<void(const QString &)> onError = {});

signals:
    void taskStarted(const QString &description);
    void taskFinished(const QString &description);
    void taskError(const QString &description, const QString &error);

private:
    QThreadPool m_pool;
};

} // namespace stellar::core
