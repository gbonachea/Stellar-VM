#pragma once
#include <QWidget>
#include <QString>

namespace stellar::core { class VMManager; }
namespace stellar::display { class VncConsoleWidget; }

class QLabel;
class QPushButton;

class VMConsolePage : public QWidget {
    Q_OBJECT
public:
    explicit VMConsolePage(stellar::core::VMManager *manager, QWidget *parent = nullptr);
    void openForVm(const QString &uuid);
    void disconnectConsole();
    QString currentVmUuid() const;

signals:
    void consoleDisconnected();

private:
    void setStatus(const QString &text);

    stellar::core::VMManager *m_manager = nullptr;
    QString m_currentUuid;
    bool m_consoleRequested = false;
    QLabel *m_status = nullptr;
    QPushButton *m_reconnectBtn = nullptr;
    QPushButton *m_disconnectBtn = nullptr;
#if STELLARVM_HAS_VNC
    stellar::display::VncConsoleWidget *m_vnc = nullptr;
#else
    QWidget *m_placeholder = nullptr;
#endif
};
