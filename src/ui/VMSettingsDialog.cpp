#include "ui/VMSettingsDialog.h"
#include "core/VMManager.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

using namespace stellar::core;

VMSettingsDialog::VMSettingsDialog(VMManager *manager, const VMDefinition &vm, QWidget *parent)
    : QDialog(parent), m_manager(manager), m_vm(vm) {
    setWindowTitle(tr("Configuración - %1").arg(vm.name));
    resize(520, 360);
    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    form->addRow(tr("Nombre"), new QLabel(vm.name, this));
    form->addRow(tr("UUID"), new QLabel(vm.uuid, this));
    form->addRow(tr("Estado"), new QLabel(vmStateDisplayName(vm.state), this));
    form->addRow(tr("Firmware"), new QLabel(firmwareToString(vm.hardware.firmware), this));

    m_memory = new QSpinBox(this);
    m_memory->setRange(512, 262144);
    m_memory->setValue(vm.hardware.memoryMiB);
    m_memory->setSuffix(" MiB");
    m_vcpus = new QSpinBox(this);
    m_vcpus->setRange(1, 256);
    m_vcpus->setValue(vm.hardware.vcpus);
    m_vcpus->setReadOnly(true);
    form->addRow(tr("RAM"), m_memory);
    form->addRow(tr("vCPU"), m_vcpus);

    QString diskInfo;
    if (!vm.hardware.disks.isEmpty()) {
        const auto &d = vm.hardware.disks.first();
        diskInfo = QString("%1 (%2, %3)").arg(d.path, diskFormatToString(d.format), diskBusToString(d.bus));
    } else {
        diskInfo = tr("(no disponible en resumen)");
    }
    form->addRow(tr("Disco"), new QLabel(diskInfo, this));

    m_info = new QLabel(this);
    m_info->setWordWrap(true);
    if (vm.active || vm.hasManagedSave || !vm.persistent) {
        m_info->setText(tr("Para cambiar la RAM, la VM debe ser persistente, estar apagada y no tener un estado guardado."));
        m_memory->setEnabled(false);
    }
    layout->addLayout(form);
    layout->addWidget(m_info);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &VMSettingsDialog::applyChanges);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void VMSettingsDialog::applyChanges() {
    if (m_memory->isEnabled() && m_memory->value() != m_vm.hardware.memoryMiB)
        m_manager->setVmMemory(m_vm.uuid, m_memory->value());
    accept();
}
