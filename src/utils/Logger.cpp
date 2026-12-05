#include "utils/Logger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QStandardPaths>
#include <QTextStream>

Q_LOGGING_CATEGORY(lcApp, "stellar.app")
Q_LOGGING_CATEGORY(lcLibvirt, "stellar.libvirt")
Q_LOGGING_CATEGORY(lcVm, "stellar.vm")
Q_LOGGING_CATEGORY(lcDisplay, "stellar.display")

namespace stellar::utils {
namespace {
QFile g_logFile;
QMutex g_logMutex;

QString levelName(QtMsgType type) {
    switch (type) {
    case QtDebugMsg: return "DEBUG";
    case QtInfoMsg: return "INFO";
    case QtWarningMsg: return "WARN";
    case QtCriticalMsg: return "CRITICAL";
    case QtFatalMsg: return "FATAL";
    }
    return "LOG";
}

void handler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg) {
    const QString line = QString("%1 [%2] %3: %4")
                             .arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs),
                                  levelName(type),
                                  ctx.category ? ctx.category : "default",
                                  msg);
    {
        QMutexLocker lock(&g_logMutex);
        if (g_logFile.isOpen()) {
            QTextStream out(&g_logFile);
            out << line << '\n';
            out.flush();
        }
    }
    fprintf(stderr, "%s\n", line.toLocal8Bit().constData());
    if (type == QtFatalMsg) {
        abort();
    }
}
} // namespace

void Logger::init() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dir);
    g_logFile.setFileName(dir + "/stellarvm.log");
    g_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    qInstallMessageHandler(handler);
}

QString Logger::logFilePath() {
    return g_logFile.fileName();
}

} // namespace stellar::utils
