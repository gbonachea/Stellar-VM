#pragma once
#include "core/VMHardwareConfig.h"
#include <QWizard>

class QLineEdit;
class QComboBox;
class QSpinBox;
class QLabel;
class QTextEdit;
class QCheckBox;
class QPushButton;

namespace stellar::core { class VMManager; }

class VMCreationWizard : public QWizard {
    Q_OBJECT
public:
    explicit VMCreationWizard(stellar::core::VMManager *manager, QWidget *parent = nullptr);
    stellar::core::VMHardwareConfig config() const;
    bool validateCurrentPage() override;

private:
    void buildUi();
    void updateSummary();
    QString defaultDiskDir() const;

    stellar::core::VMManager *m_manager = nullptr;

    // Page 1
    QLineEdit *m_name = nullptr;
    QLineEdit *m_uuid = nullptr;
    QComboBox *m_osType = nullptr;
    QLineEdit *m_location = nullptr;

    // Page 2
    QLineEdit *m_isoPath = nullptr;
    QPushButton *m_isoBrowse = nullptr;

    // Page 3
    QSpinBox *m_memory = nullptr;
    QSpinBox *m_vcpus = nullptr;
    QComboBox *m_cpuMode = nullptr;
    QLineEdit *m_machine = nullptr;

    // Page 4
    QLineEdit *m_diskPath = nullptr;
    QSpinBox *m_diskSize = nullptr;
    QComboBox *m_diskFormat = nullptr;
    QComboBox *m_diskBus = nullptr;

    // Page 5
    QComboBox *m_firmware = nullptr;
    QComboBox *m_display = nullptr;

    // Page 6
    QTextEdit *m_summary = nullptr;
    QLabel *m_validation = nullptr;
};
