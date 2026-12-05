#include "ui/VMCreationWizard.h"
#include "core/VMManager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTextEdit>
#include <QUuid>
#include <QVBoxLayout>

using namespace stellar::core;

VMCreationWizard::VMCreationWizard(VMManager *manager, QWidget *parent)
    : QWizard(parent), m_manager(manager) {
    setWindowTitle(tr("Crear máquina virtual"));
    setWizardStyle(QWizard::ModernStyle);
    resize(760, 560);
    buildUi();
}

QString VMCreationWizard::defaultDiskDir() const {
    const QString uri = m_manager ? m_manager->connectionUri() : QString();
    if (uri.startsWith("qemu:///system")) return "/var/lib/libvirt/images";
    return QDir::homePath() + "/.local/share/libvirt/images";
}

void VMCreationWizard::buildUi() {
    // Page 1 - General
    auto *p1 = new QWizardPage(this);
    p1->setTitle(tr("General"));
    p1->setSubTitle(tr("Identidad y tipo de sistema."));
    auto *f1 = new QFormLayout(p1);
    m_name = new QLineEdit(p1);
    m_name->setPlaceholderText(tr("mi-vm-ubuntu"));
    m_uuid = new QLineEdit(QUuid::createUuid().toString(QUuid::WithoutBraces), p1);
    m_uuid->setReadOnly(true);
    m_osType = new QComboBox(p1);
    m_osType->addItems({"Linux", "Windows", "Otro"});
    m_location = new QLineEdit(defaultDiskDir(), p1);
    auto *locBrowse = new QPushButton(tr("Examinar..."), p1);
    auto *locRow = new QWidget(p1);
    auto *locLayout = new QHBoxLayout(locRow);
    locLayout->setContentsMargins(0,0,0,0);
    locLayout->addWidget(m_location, 1);
    locLayout->addWidget(locBrowse);
    f1->addRow(tr("Nombre"), m_name);
    f1->addRow(tr("UUID"), m_uuid);
    f1->addRow(tr("Tipo de sistema"), m_osType);
    f1->addRow(tr("Ubicación base"), locRow);
    connect(locBrowse, &QPushButton::clicked, this, [this]() {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Seleccionar ubicación"), m_location->text());
        if (!d.isEmpty()) m_location->setText(d);
    });
    auto updateDiskPath = [this]() {
        if (m_diskPath) {
            const QString name = m_name->text().trimmed().isEmpty() ? "vm" : m_name->text().trimmed();
            m_diskPath->setText(QDir(m_location->text()).filePath(name + ".qcow2"));
        }
    };
    connect(m_name, &QLineEdit::textChanged, this, updateDiskPath);
    connect(m_location, &QLineEdit::textChanged, this, updateDiskPath);
    addPage(p1);

    // Page 2 - Installation media
    auto *p2 = new QWizardPage(this);
    p2->setTitle(tr("Medio de instalación"));
    p2->setSubTitle(tr("Seleccione una ISO o continúe sin medio de instalación."));
    auto *f2 = new QFormLayout(p2);
    m_isoPath = new QLineEdit(p2);
    m_isoBrowse = new QPushButton(tr("Seleccionar ISO..."), p2);
    auto *isoRow = new QWidget(p2);
    auto *isoLayout = new QHBoxLayout(isoRow);
    isoLayout->setContentsMargins(0,0,0,0);
    isoLayout->addWidget(m_isoPath, 1);
    isoLayout->addWidget(m_isoBrowse);
    f2->addRow(tr("Imagen ISO"), isoRow);
    f2->addRow(new QLabel(tr("Puede dejar vacío para crear la VM sin ISO."), p2));
    connect(m_isoBrowse, &QPushButton::clicked, this, [this]() {
        const QString f = QFileDialog::getOpenFileName(this, tr("Seleccionar ISO"), QDir::homePath(), tr("Imágenes ISO (*.iso);;Todos (*)"));
        if (!f.isEmpty()) m_isoPath->setText(f);
    });
    addPage(p2);

    // Page 3 - Hardware
    auto *p3 = new QWizardPage(this);
    p3->setTitle(tr("Recursos"));
    p3->setSubTitle(tr("Configure CPU, memoria y máquina."));
    auto *f3 = new QFormLayout(p3);
    m_memory = new QSpinBox(p3);
    m_memory->setRange(512, 262144);
    m_memory->setValue(4096);
    m_memory->setSuffix(" MiB");
    m_vcpus = new QSpinBox(p3);
    m_vcpus->setRange(1, 256);
    m_vcpus->setValue(2);
    m_cpuMode = new QComboBox(p3);
    m_cpuMode->addItems({"host-passthrough", "host-model", "qemu64"});
    m_machine = new QLineEdit("q35", p3);
    f3->addRow(tr("Memoria RAM"), m_memory);
    f3->addRow(tr("vCPU"), m_vcpus);
    f3->addRow(tr("Modo CPU"), m_cpuMode);
    f3->addRow(tr("Máquina"), m_machine);
    addPage(p3);

    // Page 4 - Disk
    auto *p4 = new QWizardPage(this);
    p4->setTitle(tr("Almacenamiento"));
    p4->setSubTitle(tr("Configure el disco principal de la VM."));
    auto *f4 = new QFormLayout(p4);
    m_diskPath = new QLineEdit(QDir(defaultDiskDir()).filePath("vm.qcow2"), p4);
    auto *diskBrowse = new QPushButton(tr("Examinar..."), p4);
    auto *diskRow = new QWidget(p4);
    auto *diskLayout = new QHBoxLayout(diskRow);
    diskLayout->setContentsMargins(0,0,0,0);
    diskLayout->addWidget(m_diskPath, 1);
    diskLayout->addWidget(diskBrowse);
    m_diskSize = new QSpinBox(p4);
    m_diskSize->setRange(1, 4096);
    m_diskSize->setValue(20);
    m_diskSize->setSuffix(" GiB");
    m_diskFormat = new QComboBox(p4);
    m_diskFormat->addItems({"qcow2", "raw"});
    m_diskBus = new QComboBox(p4);
    m_diskBus->addItems({"virtio", "sata", "scsi"});
    f4->addRow(tr("Ruta de disco"), diskRow);
    f4->addRow(tr("Tamaño"), m_diskSize);
    f4->addRow(tr("Formato"), m_diskFormat);
    f4->addRow(tr("Bus"), m_diskBus);
    connect(diskBrowse, &QPushButton::clicked, this, [this]() {
        const QString f = QFileDialog::getSaveFileName(this, tr("Ruta de disco"), m_diskPath->text(), tr("Discos (*.qcow2 *.img *.raw);;Todos (*)"));
        if (!f.isEmpty()) m_diskPath->setText(f);
    });
    addPage(p4);

    // Page 5 - Firmware/Display
    auto *p5 = new QWizardPage(this);
    p5->setTitle(tr("Firmware y pantalla"));
    p5->setSubTitle(tr("Seleccione firmware y consola gráfica."));
    auto *f5 = new QFormLayout(p5);
    m_firmware = new QComboBox(p5);
    m_firmware->addItems({"BIOS", "UEFI (OVMF)"});
    m_display = new QComboBox(p5);
    m_display->addItems({"VNC", "SPICE", "Ninguna"});
    f5->addRow(tr("Firmware"), m_firmware);
    f5->addRow(tr("Consola"), m_display);
    addPage(p5);

    // Page 6 - Summary
    auto *p6 = new QWizardPage(this);
    p6->setTitle(tr("Resumen y validación"));
    p6->setSubTitle(tr("Revise la configuración antes de crear la VM."));
    auto *v6 = new QVBoxLayout(p6);
    m_summary = new QTextEdit(p6);
    m_summary->setReadOnly(true);
    m_validation = new QLabel(p6);
    m_validation->setWordWrap(true);
    v6->addWidget(m_summary, 1);
    v6->addWidget(m_validation);
    addPage(p6);

    connect(this, &QWizard::currentIdChanged, this, [this](int id) {
        if (id == pageIds().last()) updateSummary();
    });
}

void VMCreationWizard::updateSummary() {
    const auto cfg = config();
    QString text;
    text += tr("Nombre: %1\n").arg(cfg.name);
    text += tr("UUID: %1\n").arg(cfg.uuid);
    text += tr("Tipo: %1\n").arg(m_osType->currentText());
    text += tr("ISO: %1\n").arg(cfg.installIsoPath.isEmpty() ? tr("(ninguna)") : cfg.installIsoPath);
    text += tr("RAM: %1 MiB\n").arg(cfg.memoryMiB);
    text += tr("vCPU: %1\n").arg(cfg.vcpus);
    text += tr("CPU: %1\n").arg(cfg.cpuMode);
    text += tr("Máquina: %1\n").arg(cfg.machine);
    text += tr("Firmware: %1\n").arg(firmwareToString(cfg.firmware));
    text += tr("Consola: %1\n").arg(displayTypeToString(cfg.display));
    if (!cfg.disks.isEmpty()) {
        const auto &d = cfg.disks.first();
        text += tr("Disco: %1 (%2 GiB, %3, %4)\n").arg(d.path).arg(d.sizeGiB).arg(diskFormatToString(d.format), diskBusToString(d.bus));
    }
    m_summary->setPlainText(text);

    if (m_manager) {
        auto vr = m_manager->validate(cfg);
        QString msg;
        if (!vr.errors.isEmpty()) msg += "<b style='color:#dc2626'>Errores:</b><br>" + vr.errors.join("<br>") + "<br>";
        if (!vr.warnings.isEmpty()) msg += "<b style='color:#d97706'>Avisos:</b><br>" + vr.warnings.join("<br>");
        if (msg.isEmpty()) msg = "<span style='color:#16a34a'>Validación correcta.</span>";
        m_validation->setText(msg);
    }
}

VMHardwareConfig VMCreationWizard::config() const {
    VMHardwareConfig cfg;
    cfg.name = m_name->text().trimmed();
    cfg.uuid = m_uuid->text().trimmed();
    cfg.installIsoPath = m_isoPath->text().trimmed();
    cfg.memoryMiB = m_memory->value();
    cfg.vcpus = m_vcpus->value();
    cfg.cpuMode = m_cpuMode->currentText();
    cfg.machine = m_machine->text().trimmed().isEmpty() ? "q35" : m_machine->text().trimmed();
    cfg.firmware = m_firmware->currentIndex() == 1 ? Firmware::Uefi : Firmware::Bios;
    const int disp = m_display->currentIndex();
    cfg.display = disp == 0 ? DisplayType::Vnc : (disp == 1 ? DisplayType::Spice : DisplayType::None);
    if (cfg.firmware == Firmware::Uefi) {
        // sensible defaults for Ubuntu
        cfg.ovmfCodePath = "/usr/share/OVMF/OVMF_CODE_4M.fd";
        cfg.ovmfVarsTemplatePath = "/usr/share/OVMF/OVMF_VARS_4M.fd";
        cfg.nvramPath = QDir(defaultDiskDir()).filePath(cfg.name + "_VARS.fd");
    }
    DiskConfig disk;
    disk.path = m_diskPath->text().trimmed();
    disk.sizeGiB = m_diskSize->value();
    disk.format = m_diskFormat->currentText() == "raw" ? DiskFormat::Raw : DiskFormat::Qcow2;
    disk.bus = diskBusFromString(m_diskBus->currentText());
    cfg.disks.push_back(disk);
    cfg.network.mode = m_manager && m_manager->connectionUri() == QStringLiteral("qemu:///session")
        ? NetworkMode::User : NetworkMode::Nat;
    cfg.network.source = "default";
    cfg.network.model = "virtio";
    cfg.bootFromCdromFirst = !cfg.installIsoPath.isEmpty();
    return cfg;
}


bool VMCreationWizard::validateCurrentPage() {
    if (currentPage() == page(pageIds().last())) {
        const auto cfg = config();
        if (m_manager) {
            auto vr = m_manager->validate(cfg);
            if (!vr.ok) {
                QMessageBox::warning(this, tr("Validación"), vr.errors.join("\n"));
                return false;
            }
        }
        if (cfg.name.trimmed().isEmpty()) {
            QMessageBox::warning(this, tr("Validación"), tr("El nombre es obligatorio."));
            return false;
        }
    }
    return QWizard::validateCurrentPage();
}
