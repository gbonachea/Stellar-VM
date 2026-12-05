#include "core/VMManager.h"
#include "ui/MainWindow.h"
#include "utils/Logger.h"

#include <QApplication>
#include <QEventLoop>
#include <QIcon>
#include <QMessageBox>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QTimer>

namespace {
void checkPortableDependencies() {
    const auto script = qEnvironmentVariable("STELLARVM_PORTABLE_CHECK");
    if (script.isEmpty()) return;

    QProcess check;
    QEventLoop checking;
    QTimer deadline;
    deadline.setSingleShot(true);
    QObject::connect(&check, &QProcess::finished, &checking, &QEventLoop::quit);
    QObject::connect(&check, &QProcess::errorOccurred, &checking, &QEventLoop::quit);
    QObject::connect(&deadline, &QTimer::timeout, &checking, &QEventLoop::quit);
    check.start(script, {QStringLiteral("--faltantes")});
    deadline.start(5000);
    checking.exec();
    if (!deadline.isActive() || check.error() == QProcess::FailedToStart ||
        check.exitStatus() != QProcess::NormalExit || check.exitCode() != 0) {
        qCWarning(lcApp) << "No se pudo comprobar la lista de paquetes del anfitrión:"
                         << check.readAllStandardError();
        return;
    }

    const auto missing = QString::fromUtf8(check.readAllStandardOutput()).trimmed();
    if (missing.isEmpty()) return;

    QMessageBox prompt(QMessageBox::Question, QObject::tr("Dependencias de Stellar VM"),
        QObject::tr("Faltan paquetes del anfitrión para ejecutar máquinas virtuales:\n\n%1"
                    "\n\nSi elige instalar, PolicyKit solicitará autorización en una ventana del sistema.")
            .arg(missing));
    prompt.setTextFormat(Qt::PlainText);
    auto *install = prompt.addButton(QObject::tr("&Instalar…"), QMessageBox::AcceptRole);
    auto *skip = prompt.addButton(QObject::tr("Continuar sin instalar"), QMessageBox::RejectRole);
    prompt.setDefaultButton(skip);
    prompt.setEscapeButton(skip);
    prompt.exec();
    if (prompt.clickedButton() != install) return;

    QProgressDialog progress(QObject::tr("Esperando autorización o instalación de paquetes…"),
                             QString(), 0, 0);
    progress.setWindowTitle(QObject::tr("Instalando dependencias"));
    progress.setCancelButton(nullptr);
    progress.setWindowFlag(Qt::WindowCloseButtonHint, false);
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setMinimumDuration(0);
    progress.show();

    QProcess installer;
    installer.setProcessChannelMode(QProcess::MergedChannels);
    QEventLoop installing;
    QObject::connect(&installer, &QProcess::finished, &installing, &QEventLoop::quit);
    QObject::connect(&installer, &QProcess::errorOccurred, &installing, &QEventLoop::quit);
    installer.start(script, {QStringLiteral("--instalar")});
    installing.exec();
    progress.close();

    if (installer.error() != QProcess::FailedToStart &&
        installer.exitStatus() == QProcess::NormalExit && installer.exitCode() == 0) {
        QMessageBox::information(nullptr, QObject::tr("Dependencias de Stellar VM"),
                                 QObject::tr("Los paquetes necesarios están instalados."));
        return;
    }

    const auto output = QString::fromUtf8(installer.readAll()).trimmed();
    qCWarning(lcApp) << "Instalación incompleta:" << output;
    QMessageBox result(QMessageBox::Warning, QObject::tr("Dependencias de Stellar VM"),
        QObject::tr("La instalación no se completó. Stellar VM continuará abriéndose."),
        QMessageBox::Ok);
    result.setDetailedText(output.isEmpty() ? installer.errorString() : output);
    result.exec();
}
} // namespace

int main(int argc, char *argv[]) {
    const QString bundledPlugins = qEnvironmentVariable("STELLARVM_PORTABLE_PLUGINS");
    if (!bundledPlugins.isEmpty()) QApplication::setLibraryPaths({bundledPlugins});
    QApplication app(argc, argv);
    QApplication::setApplicationName("StellarVM");
    QApplication::setApplicationDisplayName("Stellar VM");
    QApplication::setOrganizationName("StellarVM");
    QApplication::setApplicationVersion(STELLARVM_VERSION);
    QApplication::setWindowIcon(QIcon(":/icons/stellarvm.svg"));

    stellar::utils::Logger::init();
    qCInfo(lcApp) << "Starting Stellar VM" << STELLARVM_VERSION;
    checkPortableDependencies();

    stellar::core::VMManager manager;
    if (!manager.initialize()) {
        QMessageBox::warning(nullptr, QStringLiteral("Conexión libvirt"),
                             QStringLiteral("No se pudo conectar a libvirt al iniciar:\n%1\n\nPuede verificar el servicio y usar Actualizar.").arg(manager.lastError()));
    }

    MainWindow win(&manager);
    win.show();

    return app.exec();
}
