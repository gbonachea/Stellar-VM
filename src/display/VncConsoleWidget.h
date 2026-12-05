#pragma once
#include <QImage>
#include <QMutex>
#include <QWidget>
#include <atomic>
#include <thread>

#include <rfb/rfbclient.h>

namespace stellar::display {

class VncConsoleWidget : public QWidget {
    Q_OBJECT
public:
    explicit VncConsoleWidget(QWidget *parent = nullptr);
    ~VncConsoleWidget() override;

    bool connectToHost(const QString &host, int port);
    void disconnectFromHost();
    bool isConnected() const;
    QString lastError() const;

signals:
    void connected();
    void reconnecting();
    void disconnected();
    void errorOccurred(const QString &message);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool focusNextPrevChild(bool) override { return false; }

private:
    void runLoop();
    bool runSession();
    void updateFrameBuffer();
    QPoint mapToRemote(const QPoint &pos) const;
    int qtKeyToRfb(int key, const QString &text) const;

    static rfbBool resizeCb(rfbClient *client);
    static void updateCb(rfbClient *client, int x, int y, int w, int h);

    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_connected{false};
    std::thread m_thread;
    rfbClient *m_client = nullptr;
    QMutex m_clientMutex;
    mutable QMutex m_mutex;
    QImage m_frame;
    QString m_host;
    int m_port = 0;
    QString m_lastError;
    int m_buttonMask = 0;
};

} // namespace stellar::display
