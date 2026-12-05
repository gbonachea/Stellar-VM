#pragma once
#include <QMainWindow>
#include <QTimer>

namespace stellar::core { class VMManager; }
class VMDashboard;
class VMConsolePage;
class QLabel;
class QTextEdit;
class QListWidgetItem;
class QTabWidget;
class QProgressBar;
class QAction;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(stellar::core::VMManager *manager, QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onNewVm();
    void onStart();
    void onForceOff();
    void onPause();
    void onResume();
    void onConfigure();
    void onDelete();
    void onOpenConsole();
    void onRefresh();
    void showAbout();
    void onSelectionChanged(const QString &uuid);
    void updateDetails();

private:
    void buildUi();
    void buildToolbar();
    void showError(const QString &msg);
    void showInfo(const QString &msg);
    QString selectedUuid() const;
    void saveWindowGeometry() const;

    stellar::core::VMManager *m_manager = nullptr;
    VMDashboard *m_dashboard = nullptr;
    VMConsolePage *m_consolePage = nullptr;
    QLabel *m_connectionLabel = nullptr;
    QTextEdit *m_details = nullptr;
    QTextEdit *m_storageDetails = nullptr;
    QTextEdit *m_networkDetails = nullptr;
    QTextEdit *m_summary = nullptr;
    QLabel *m_vmTitle = nullptr;
    QLabel *m_vmState = nullptr;
    QLabel *m_taskText = nullptr;
    QLabel *m_count = nullptr;
    QProgressBar *m_taskProgress = nullptr;
    QTabWidget *m_tabs = nullptr;
    QAction *m_pauseAction = nullptr;
    int m_pendingTasks = 0;
    QTimer m_refreshTimer;
    QString m_selectedUuid;
};
