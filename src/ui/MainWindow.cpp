#include "ui/MainWindow.h"
#include "ui/StellarIcons.h"
#include "core/VMManager.h"
#include "ui/VMDashboard.h"
#include "ui/VMConsolePage.h"
#include "ui/VMCreationWizard.h"
#include "ui/VMSettingsDialog.h"
#include "utils/Logger.h"

#include <QAbstractButton>
#include <QAction>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QFrame>
#include <QMouseEvent>
#include <QProgressBar>
#include <QSettings>
#include <QSizeGrip>
#include <QStyle>
#include <QTabWidget>
#include <QWindow>
#include <QXmlStreamReader>
#include <QApplication>
#include <QCloseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QTextEdit>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

using namespace stellar::core;
using stellar::ui::Glyph;
using stellar::ui::icon;

namespace {
class TitleBar : public QWidget {
public:
    explicit TitleBar(QWidget *parent) : QWidget(parent) {}
protected:
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && window()->windowHandle())
            window()->windowHandle()->startSystemMove();
    }
    void mouseDoubleClickEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton)
            window()->isMaximized() ? window()->showNormal() : window()->showMaximized();
    }
};

QFrame *card(QWidget *parent) {
    auto *frame = new QFrame(parent);
    frame->setProperty("card", true);
    return frame;
}

QLabel *heading(const QString &text, QWidget *parent) {
    auto *label = new QLabel(text, parent);
    label->setProperty("heading", true);
    return label;
}
} // namespace

MainWindow::MainWindow(VMManager *manager, QWidget *parent)
    : QMainWindow(parent), m_manager(manager) {
    setWindowTitle(tr("Stellar VM - Administrador de máquinas virtuales"));
    resize(1517, 868);
    setWindowFlag(Qt::FramelessWindowHint);
    QFile styleFile(":/stellar.qss");
    if (styleFile.open(QIODevice::ReadOnly)) setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    buildUi();
    buildToolbar();
    const QSettings settings;
    restoreGeometry(settings.value(QStringLiteral("MainWindow/geometry")).toByteArray());

    connect(m_manager, &VMManager::vmsChanged, this, [this]() {
        m_dashboard->setVms(m_manager->vms());
        if (!m_selectedUuid.isEmpty()) m_dashboard->selectUuid(m_selectedUuid);
        updateDetails();
    });
    connect(m_manager, &VMManager::errorOccurred, this, &MainWindow::showError);
    connect(m_manager, &VMManager::vmStarted, this, [this](const QString &uuid) {
        if (m_selectedUuid == uuid) onOpenConsole();
    });
    connect(m_manager, &VMManager::vmDeleted, this, [this](const QString &uuid) {
        if (m_consolePage->currentVmUuid() == uuid) m_consolePage->disconnectConsole();
    });
    connect(m_manager, &VMManager::infoMessage, this, &MainWindow::showInfo);
    connect(m_manager, &VMManager::connectionStateChanged, this, [this](bool connected) {
        m_connectionLabel->setText(connected ? tr("Conectado: %1").arg(m_manager->connectionUri()) : tr("Desconectado"));
    });
    connect(m_manager, &VMManager::taskStarted, this, [this](const QString &description) {
        ++m_pendingTasks;
        m_taskText->setText(description);
        m_taskProgress->show();
    });
    connect(m_manager, &VMManager::taskFinished, this, [this](const QString &) {
        if (--m_pendingTasks == 0) m_taskProgress->hide();
        m_taskText->setText(m_pendingTasks ? tr("Tareas en curso: %1").arg(m_pendingTasks) : tr("Sin tareas en curso"));
    });
    m_connectionLabel->setText(m_manager->isConnected()
        ? tr("●  Backend: QEMU/KVM (libvirt) · %1").arg(m_manager->connectionUri()) : tr("Desconectado"));

    m_refreshTimer.setInterval(5000);
    connect(&m_refreshTimer, &QTimer::timeout, this, &MainWindow::onRefresh);
    m_refreshTimer.start();

    onRefresh();
}

void MainWindow::buildUi() {
    auto *central = new QWidget(this);
    central->setObjectName("stellar");
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);

    auto *title = new TitleBar(central);
    title->setObjectName("title");
    title->setAttribute(Qt::WA_StyledBackground);
    title->setFixedHeight(68);
    auto *titleLayout = new QHBoxLayout(title);
    titleLayout->setContentsMargins(20, 0, 8, 0);
    auto *logo = new QLabel(title);
    logo->setPixmap(QIcon(":/icons/stellarvm.svg").pixmap(54, 54));
    titleLayout->addWidget(logo);
    auto *brand = new QLabel("Stellar VM", title);
    brand->setObjectName("brand");
    titleLayout->addWidget(brand);
    titleLayout->addSpacing(16);
    auto *subtitle = new QLabel(tr("Administrador de máquinas virtuales (QEMU/KVM · libvirt)"), title);
    subtitle->setObjectName("subtitle");
    titleLayout->addWidget(subtitle, 1);
    for (const auto &text : {QString("−"), QString("□"), QString("×")}) {
        auto *button = new QPushButton(text, title);
        button->setProperty("windowButton", true);
        button->setProperty("closing", text == "×");
        button->setFixedSize(38, 36);
        button->setAccessibleName(text == "−" ? tr("Minimizar") : text == "□" ? tr("Maximizar o restaurar") : tr("Cerrar"));
        connect(button, &QPushButton::clicked, this, [this, text] {
            if (text == "−") showMinimized();
            else if (text == "×") close();
            else if (isMaximized()) showNormal();
            else showMaximized();
        });
        titleLayout->addWidget(button);
    }
    layout->addWidget(title);

    auto *body = new QWidget(central);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(10, 8, 10, 4);
    auto *left = new QWidget(body);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    auto *splitter = new QSplitter(Qt::Horizontal, left);
    splitter->setChildrenCollapsible(false);
    m_dashboard = new VMDashboard(splitter);
    m_consolePage = new VMConsolePage(m_manager, left);
    auto *consoleCard = card(left);
    auto *consoleLayout = new QVBoxLayout(consoleCard);
    consoleLayout->setContentsMargins(6, 6, 6, 6);
    m_tabs = new QTabWidget(consoleCard);
    m_tabs->setIconSize(QSize(19, 19));
    m_tabs->addTab(m_consolePage, icon(Glyph::Monitor, "#b187ff"), tr("Consola"));
    auto addDetailsTab = [this](Glyph glyph, const QString &label) {
        auto *text = new QTextEdit(m_tabs);
        text->setReadOnly(true);
        m_tabs->addTab(text, icon(glyph), label);
        return text;
    };
    m_summary = addDetailsTab(Glyph::Info, tr("Resumen"));
    m_storageDetails = addDetailsTab(Glyph::Storage, tr("Almacenamiento"));
    m_networkDetails = addDetailsTab(Glyph::Network, tr("Red"));
    auto *snapshots = addDetailsTab(Glyph::Camera, tr("Snapshots"));
    snapshots->setPlainText(tr("La gestión de snapshots llegará en la fase 4."));
    auto *settings = new QPushButton(tr("Abrir propiedades de la VM"), m_tabs);
    connect(settings, &QPushButton::clicked, this, &MainWindow::onConfigure);
    auto *settingsPage = new QWidget(m_tabs);
    auto *settingsLayout = new QVBoxLayout(settingsPage);
    settingsLayout->addWidget(settings, 0, Qt::AlignLeft);
    settingsLayout->addStretch();
    m_tabs->addTab(settingsPage, icon(Glyph::Gear), tr("Configuración"));
    consoleLayout->addWidget(m_tabs);
    splitter->addWidget(m_dashboard);
    splitter->addWidget(consoleCard);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({265, 805});
    leftLayout->addWidget(splitter, 1);
    auto *tasks = card(left);
    auto *tasksLayout = new QVBoxLayout(tasks);
    tasksLayout->addWidget(heading(tr("⇄  Tareas"), tasks));
    m_taskText = new QLabel(tr("Sin tareas en curso"), tasks);
    m_taskText->setTextFormat(Qt::PlainText);
    tasksLayout->addWidget(m_taskText);
    m_taskProgress = new QProgressBar(tasks);
    m_taskProgress->setRange(0, 0);
    m_taskProgress->hide();
    tasksLayout->addWidget(m_taskProgress);
    tasks->setMinimumHeight(88);
    leftLayout->addWidget(tasks);
    bodyLayout->addWidget(left, 3);

    auto *right = new QWidget(body);
    right->setMinimumWidth(275);
    right->setMaximumWidth(380);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    auto *machine = card(right);
    auto *machineLayout = new QVBoxLayout(machine);
    m_vmTitle = new QLabel(machine);
    m_vmTitle->setTextFormat(Qt::PlainText);
    m_vmTitle->setObjectName("vmTitle");
    machineLayout->addWidget(m_vmTitle);
    machineLayout->addWidget(new QLabel(tr("Máquina virtual (QEMU/KVM)"), machine));
    m_vmState = new QLabel(machine);
    m_vmState->setProperty("badge", true);
    machineLayout->addWidget(m_vmState, 0, Qt::AlignLeft);
    machineLayout->addSpacing(8);
    machineLayout->addWidget(heading(tr("▣  Detalles de la máquina"), machine));
    m_details = new QTextEdit(machine);
    m_details->setReadOnly(true);
    m_details->setMinimumHeight(245);
    machineLayout->addWidget(m_details);
    rightLayout->addWidget(machine);
    auto *tech = card(right);
    auto *techLayout = new QVBoxLayout(tech);
    techLayout->addWidget(heading(tr("▱  Tecnologías y formato"), tech));
    for (const auto &text : {tr("QEMU/KVM   ·   libvirt   ·   QCOW2 / RAW"), tr("BIOS / UEFI (OVMF)"), tr("Almacenamiento persistente")}) {
        auto *badge = new QLabel(text, tech);
        badge->setProperty("badge", true);
        techLayout->addWidget(badge, 0, Qt::AlignLeft);
    }
    rightLayout->addWidget(tech);
    rightLayout->addStretch();
    bodyLayout->addWidget(right, 1);
    layout->addWidget(body, 1);
    setCentralWidget(central);

    statusBar()->setSizeGripEnabled(false);
    statusBar()->addWidget(new QLabel(tr("✦  Stellar VM   v%1").arg(STELLARVM_VERSION), this));
    m_connectionLabel = new QLabel(tr("Desconectado"), this);
    statusBar()->addPermanentWidget(m_connectionLabel);
    m_count = new QLabel(this);
    statusBar()->addPermanentWidget(m_count);
    statusBar()->addPermanentWidget(new QLabel(tr("▤  QCOW2 / RAW   │   Almacenamiento persistente"), this));
    auto *about = new QToolButton(statusBar());
    about->setObjectName("aboutButton");
    about->setIcon(icon(Glyph::Info));
    about->setIconSize(QSize(14, 14));
    about->setFixedSize(22, 22);
    about->setToolTip(tr("Acerca de Stellar VM…"));
    about->setAccessibleName(tr("Acerca de Stellar VM"));
    connect(about, &QToolButton::clicked, this, &MainWindow::showAbout);
    statusBar()->addPermanentWidget(about);
    auto *resizeGrip = new QSizeGrip(statusBar());
    resizeGrip->setToolTip(tr("Arrastre para cambiar el tamaño"));
    resizeGrip->setAccessibleName(tr("Cambiar tamaño de la ventana"));
    statusBar()->addPermanentWidget(resizeGrip, 0);
    updateDetails();

    connect(m_dashboard, &VMDashboard::vmSelected, this, &MainWindow::onSelectionChanged);
    connect(m_dashboard, &VMDashboard::vmActivated, this, [this](const QString &uuid) {
        m_selectedUuid = uuid;
        onOpenConsole();
    });
}

void MainWindow::buildToolbar() {
    auto *tb = new QToolBar(tr("Principal"), this);
    tb->setMovable(false);
    qobject_cast<QVBoxLayout *>(centralWidget()->layout())->insertWidget(1, tb);
    tb->setIconSize(QSize(22, 22));
    tb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto addActionBtn = [&](const QIcon &symbol, const QString &text, auto slot) {
        auto *action = tb->addAction(symbol, text);
        connect(action, &QAction::triggered, this, slot);
        return action;
    };
    addActionBtn(icon(Glyph::Add, "#bfc4ff"), tr("Nueva VM"), &MainWindow::onNewVm);
    addActionBtn(icon(Glyph::Play, "#72f04a"), tr("Iniciar"), &MainWindow::onStart);
    addActionBtn(icon(Glyph::Power, "#ff495f"), tr("Apagar"), &MainWindow::onForceOff);
    m_pauseAction = addActionBtn(icon(Glyph::Pause, "#c1b7ff"), tr("Pausar"), [this] {
        for (const auto &vm : m_manager->vms()) {
            if (vm.uuid != selectedUuid()) continue;
            if (vm.state == VmState::Paused) onResume();
            else onPause();
            break;
        }
    });
    auto *save = tb->addAction(icon(Glyph::Save, "#c9c5ff"), tr("Guardar estado"));
    save->setEnabled(false);
    save->setToolTip(tr("Disponible en la fase 4"));
    addActionBtn(icon(Glyph::Gear, "#c3c8ff"), tr("Configurar"), &MainWindow::onConfigure);
    addActionBtn(icon(Glyph::Camera, "#c3c8ff"), tr("Snapshots"), [this] { m_tabs->setCurrentIndex(4); });
    addActionBtn(icon(Glyph::Trash, "#ff495f"), tr("Eliminar"), &MainWindow::onDelete);
    addActionBtn(icon(Glyph::Refresh), QString(), &MainWindow::onRefresh)->setToolTip(tr("Actualizar"));
    auto *force = new QAction(tr("Forzar apagado"), this);
    connect(force, &QAction::triggered, this, &MainWindow::onForceOff);
    m_dashboard->setContextMenuPolicy(Qt::ActionsContextMenu);
    m_dashboard->addAction(force);

}

QString MainWindow::selectedUuid() const { return m_selectedUuid; }

void MainWindow::showAbout() {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Acerca de Stellar VM"));
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 20, 24, 16);
    layout->setSpacing(10);

    auto *image = new QLabel(&dialog);
    image->setPixmap(QIcon(":/icons/about.png").pixmap(QSize(112, 112), dialog.devicePixelRatioF()));
    layout->addWidget(image, 0, Qt::AlignHCenter);
    auto *title = new QLabel(QStringLiteral("Stellar VM"), &dialog);
    title->setObjectName("vmTitle");
    layout->addWidget(title, 0, Qt::AlignHCenter);
    layout->addWidget(new QLabel(tr("Versión %1").arg(STELLARVM_VERSION), &dialog), 0, Qt::AlignHCenter);
    auto *description = new QLabel(tr("Administrador de máquinas virtuales para GNU/Linux con QEMU/KVM y libvirt."), &dialog);
    description->setAlignment(Qt::AlignCenter);
    description->setWordWrap(true);
    description->setFixedWidth(300);
    layout->addWidget(description);

    auto *buttons = new QDialogButtonBox(&dialog);
    auto *close = buttons->addButton(tr("Cerrar"), QDialogButtonBox::AcceptRole);
    close->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    layout->addWidget(buttons, 0, Qt::AlignHCenter);
    dialog.exec();
}

void MainWindow::showError(const QString &msg) {
    qCWarning(lcApp) << msg;
    QMessageBox::critical(this, tr("Error"), msg);
    statusBar()->showMessage(msg, 8000);
}

void MainWindow::showInfo(const QString &msg) {
    qCInfo(lcApp) << msg;
    statusBar()->showMessage(msg, 5000);
    m_taskText->setText(msg);
}

void MainWindow::onRefresh() {
    if (m_manager) m_manager->refresh();
}

void MainWindow::onSelectionChanged(const QString &uuid) {
    m_selectedUuid = uuid;
    updateDetails();
}

void MainWindow::updateDetails() {
    const auto &vms = m_manager->vms();
    m_count->setText(tr("▣  %1 VMs").arg(vms.size()));
    for (const auto &vm : vms) {
        if (vm.uuid != m_selectedUuid) continue;
        m_vmTitle->setText(vm.name);
        m_vmState->setText(vmStateDisplayName(vm.state));
        m_vmState->setProperty("state", vmStateToString(vm.state));
        m_vmState->style()->unpolish(m_vmState);
        m_vmState->style()->polish(m_vmState);
        if (m_pauseAction) {
            const bool paused = vm.state == VmState::Paused;
            static const QIcon resumeIcon = icon(Glyph::Play, "#72f04a");
            static const QIcon pauseIcon = icon(Glyph::Pause, "#c1b7ff");
            m_pauseAction->setText(paused ? tr("Reanudar") : tr("Pausar"));
            m_pauseAction->setIcon(paused ? resumeIcon : pauseIcon);
        }

        QStringList disks, networks;
        QString iso, diskPath, diskFormat;
        bool tpm = false;
        QXmlStreamReader xml(vm.domainXml);
        while (!xml.atEnd()) {
            xml.readNext();
            if (!xml.isStartElement()) continue;
            if (xml.name() == u"tpm") tpm = true;
            if (xml.name() == u"disk") {
                const bool optical = xml.attributes().value("device") == u"cdrom";
                QString path, format, bus;
                while (xml.readNextStartElement()) {
                    if (xml.name() == u"source") {
                        for (const auto &key : {"file", "dev", "name", "volume"}) {
                            if (!xml.attributes().hasAttribute(key)) continue;
                            path = xml.attributes().value(key).toString();
                            break;
                        }
                    }
                    if (xml.name() == u"driver") format = xml.attributes().value("type").toString();
                    if (xml.name() == u"target") bus = xml.attributes().value("bus").toString();
                    xml.skipCurrentElement();
                }
                if (optical) iso = path;
                else if (diskPath.isEmpty()) { diskPath = path; diskFormat = format.toUpper(); }
                disks << tr("%1  ·  %2  ·  %3").arg(path.isEmpty() ? tr("Sin medio") : path, format, bus);
            } else if (xml.name() == u"interface") {
                const auto type = xml.attributes().value("type").toString();
                QString source, mac;
                while (xml.readNextStartElement()) {
                    if (xml.name() == u"source") {
                        for (const auto &key : {"network", "bridge", "dev"}) {
                            if (!xml.attributes().hasAttribute(key)) continue;
                            source = xml.attributes().value(key).toString();
                            break;
                        }
                    }
                    if (xml.name() == u"mac") mac = xml.attributes().value("address").toString();
                    xml.skipCurrentElement();
                }
                const auto label = type == QStringLiteral("user") ? tr("NAT de usuario (QEMU)") : type;
                networks << QStringList{label, source, mac}.filter(QRegularExpression(".+")).join("  ·  ");
            }
        }
        const auto empty = tr("—");
        const auto firmware = vm.hardware.firmware == Firmware::Uefi ? tr("UEFI (OVMF)") : tr("BIOS");
        const QString details = QStringList{
            tr("▣   CPU          %1 vCPU").arg(vm.hardware.vcpus),
            tr("▤   RAM          %1 MiB").arg(vm.hardware.memoryMiB),
            tr("▱   Disco         %1").arg(diskFormat.isEmpty() ? empty : diskFormat),
            tr("♧   Red           %1").arg(networks.isEmpty() ? tr("Desconectada") : networks.first().section("  ·  ", 0, 1)),
            tr("⚙   Firmware   %1").arg(firmware),
            tr("◇   TPM          %1").arg(tpm ? tr("Presente") : empty),
            tr("◉   ISO            %1").arg(iso.isEmpty() ? empty : QFileInfo(iso).fileName()),
            tr("▱   Ubicación  %1").arg(diskPath.isEmpty() ? empty : diskPath)
        }.join("\n\n");
        m_details->setPlainText(details);
        m_summary->setPlainText(tr("Nombre: %1\nUUID: %2\nEstado: %3\nMáquina: %4\n\n%5")
            .arg(vm.name, vm.uuid, vmStateDisplayName(vm.state), vm.hardware.machine, details));
        m_storageDetails->setPlainText(disks.isEmpty() ? tr("Sin discos configurados") : disks.join("\n"));
        m_networkDetails->setPlainText(networks.isEmpty() ? tr("Sin adaptadores configurados") : networks.join("\n"));
        return;
    }
    m_vmTitle->setText(tr("Sin selección"));
    m_vmState->setText(tr("—"));
    m_vmState->setProperty("state", QString());
    m_vmState->style()->unpolish(m_vmState);
    m_vmState->style()->polish(m_vmState);
    for (auto *text : {m_details, m_summary, m_storageDetails, m_networkDetails})
        text->setPlainText(tr("Seleccione una VM."));
}

void MainWindow::onNewVm() {
    VMCreationWizard wiz(m_manager, this);
    if (wiz.exec() == QDialog::Accepted) {
        m_manager->createVm(wiz.config());
    }
}

void MainWindow::onStart() {
    if (m_selectedUuid.isEmpty()) return;
    const QString uuid = m_selectedUuid;
    bool useSessionUserNetwork = false;
    for (const auto &vm : m_manager->vms()) {
        if (vm.uuid != uuid || !vm.usesDefaultNetwork) continue;
        auto response = QMessageBox::question(this, tr("Cambiar red de la VM"),
            tr("La red «default» no existe en qemu:///session. ¿Cambiar el adaptador de esta VM"
               " a red de usuario de QEMU e iniciar? El cambio se guardará en la configuración."),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
        if (response != QMessageBox::Yes) return;
        useSessionUserNetwork = true;
        break;
    }
    m_manager->startVm(uuid, useSessionUserNetwork);
}

void MainWindow::onForceOff() {
    const QString uuid = m_selectedUuid;
    for (const auto &vm : m_manager->vms()) {
        if (vm.uuid != uuid || !vm.active) continue;
        if (QMessageBox::question(this, tr("Forzar apagado"),
            tr("¿Forzar el apagado de «%1»? El invitado puede perder datos sin guardar.").arg(vm.name),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes) {
            m_manager->forceOffVm(uuid);
        }
        return;
    }
}

void MainWindow::onPause() {
    if (m_selectedUuid.isEmpty()) return;
    m_manager->pauseVm(m_selectedUuid);
}

void MainWindow::onResume() {
    if (m_selectedUuid.isEmpty()) return;
    m_manager->resumeVm(m_selectedUuid);
}

void MainWindow::onOpenConsole() {
    if (m_selectedUuid.isEmpty()) return;
    m_tabs->setCurrentIndex(0);
    m_consolePage->openForVm(m_selectedUuid);
}

void MainWindow::onConfigure() {
    if (m_selectedUuid.isEmpty()) return;
    const auto &vms = m_manager->vms();
    for (const auto &vm : vms) {
        if (vm.uuid == m_selectedUuid) {
            VMSettingsDialog dlg(m_manager, vm, this);
            dlg.exec();
            return;
        }
    }
}

void MainWindow::onDelete() {
    for (const auto &vm : m_manager->vms()) {
        if (vm.uuid != m_selectedUuid) continue;
        if (vm.active) {
            showInfo(tr("Apaga «%1» antes de eliminarla.").arg(vm.name));
            return;
        }
        const QString uuid = vm.uuid;
        const auto files = stellar::backend::LibvirtDomainService::managedFiles(vm.domainXml);
        QMessageBox prompt(QMessageBox::Warning, tr("Eliminar VM"),
            tr("¿Eliminar «%1» de forma permanente?").arg(vm.name),
            QMessageBox::Yes | QMessageBox::Cancel, this);
        prompt.setTextFormat(Qt::PlainText);
        prompt.setDefaultButton(QMessageBox::Cancel);
        prompt.setInformativeText(files.isEmpty()
            ? tr("No hay archivos de esta VM en ~/.local/share/libvirt/images. Se eliminará su definición.")
            : tr("Se eliminará la definición y se borrarán estos archivos:\n\n%1").arg(files.join('\n')));
        if (prompt.exec() == QMessageBox::Yes) m_manager->deleteVm(uuid, files);
        return;
    }
}

void MainWindow::closeEvent(QCloseEvent *event) {
    bool hasActive = false;
    for (const auto &vm : m_manager->vms()) {
        if (vm.state == VmState::Running || vm.state == VmState::Paused) { hasActive = true; break; }
    }
    if (!hasActive) {
        saveWindowGeometry();
        event->accept();
        return;
    }

    QMessageBox box(this);
    box.setWindowTitle(tr("VMs activas"));
    box.setText(tr("Hay máquinas virtuales en ejecución o pausadas."));
    box.setInformativeText(tr("Puede mantenerlas en ejecución, solicitar apagado ACPI o cancelar el cierre."));
    QAbstractButton *keep = box.addButton(tr("Mantener activas"), QMessageBox::AcceptRole);
    QAbstractButton *shutdownBtn = box.addButton(tr("Solicitar apagado"), QMessageBox::DestructiveRole);
    QPushButton *cancel = box.addButton(tr("Cancelar"), QMessageBox::RejectRole);
    box.setDefaultButton(cancel);
    box.exec();

    if (box.clickedButton() == cancel) { event->ignore(); return; }
    if (box.clickedButton() == keep) {
        saveWindowGeometry();
        event->accept();
        return;
    }
    if (box.clickedButton() == shutdownBtn) {
        for (const auto &vm : m_manager->vms()) {
            if (vm.state == VmState::Running) m_manager->shutdownVm(vm.uuid);
        }
        // Do not claim success; inform user shutdown was requested.
        QMessageBox::information(this, tr("Apagado solicitado"), tr("Se solicitó apagado ACPI a las VMs activas. Verifique su estado antes de cerrar si es necesario."));
        event->ignore(); // let user confirm after seeing state
        return;
    }
    event->ignore();
}

void MainWindow::saveWindowGeometry() const {
    QSettings settings;
    settings.setValue(QStringLiteral("MainWindow/geometry"), saveGeometry());
}
