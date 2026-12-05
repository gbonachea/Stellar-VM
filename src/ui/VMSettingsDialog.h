#pragma once
#include "core/VMDefinition.h"
#include <QDialog>

class QSpinBox;
class QLabel;
namespace stellar::core { class VMManager; }

class VMSettingsDialog : public QDialog {
    Q_OBJECT
public:
    VMSettingsDialog(stellar::core::VMManager *manager, const stellar::core::VMDefinition &vm, QWidget *parent = nullptr);

private slots:
    void applyChanges();

private:
    stellar::core::VMManager *m_manager = nullptr;
    stellar::core::VMDefinition m_vm;
    QSpinBox *m_memory = nullptr;
    QSpinBox *m_vcpus = nullptr;
    QLabel *m_info = nullptr;
};
