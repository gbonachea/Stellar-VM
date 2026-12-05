#include "core/VMTaskManager.h"
#include "utils/Logger.h"
#include <QMetaObject>
#include <exception>

namespace stellar::core {

class FunctionRunnable : public QRunnable {
public:
    FunctionRunnable(std::function<void()> fn) : m_fn(std::move(fn)) { setAutoDelete(true); }
    void run() override { if (m_fn) m_fn(); }
private:
    std::function<void()> m_fn;
};

VMTaskManager::VMTaskManager(QObject *parent) : QObject(parent) {
    m_pool.setMaxThreadCount(4);
}

void VMTaskManager::run(const QString &description, std::function<void()> task, std::function<void(const QString &)> onError) {
    emit taskStarted(description);
    auto *r = new FunctionRunnable([this, description, task = std::move(task), onError = std::move(onError)]() {
        try {
            task();
            QMetaObject::invokeMethod(this, [this, description]() { emit taskFinished(description); }, Qt::QueuedConnection);
        } catch (const std::exception &e) {
            const QString err = QString::fromUtf8(e.what());
            QMetaObject::invokeMethod(this, [this, description, err, onError]() {
                emit taskError(description, err);
                if (onError) onError(err);
            }, Qt::QueuedConnection);
        } catch (...) {
            const QString err = QStringLiteral("Error desconocido en tarea");
            QMetaObject::invokeMethod(this, [this, description, err, onError]() {
                emit taskError(description, err);
                if (onError) onError(err);
            }, Qt::QueuedConnection);
        }
    });
    m_pool.start(r);
}

} // namespace stellar::core
