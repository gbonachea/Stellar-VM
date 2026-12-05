#pragma once
#include <QLoggingCategory>
#include <QString>

Q_DECLARE_LOGGING_CATEGORY(lcApp)
Q_DECLARE_LOGGING_CATEGORY(lcLibvirt)
Q_DECLARE_LOGGING_CATEGORY(lcVm)
Q_DECLARE_LOGGING_CATEGORY(lcDisplay)

namespace stellar::utils {

class Logger {
public:
    static void init();
    static QString logFilePath();
};

} // namespace stellar::utils
