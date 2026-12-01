#ifndef SLAVEMAINWINDOW_H
#define SLAVEMAINWINDOW_H

#include <QMainWindow>

class SlavePanel;
class SlaveView;
class CommLogView;
class SlaveData;
class SlaveEngine;
class QThread;
class QLabel;

class SlaveMainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit SlaveMainWindow(QWidget *parent = nullptr);
    ~SlaveMainWindow() override;

private slots:
    void onListenState(bool listening);
    void onPeerState(bool hasPeer, const QString &peerInfo);
    void onCountersChanged(quint32 tx, quint32 rx, quint32 errors);
    void onInfoMessage(const QString &text);
    void onErrorMessage(const QString &text);

private:
    SlavePanel   *m_panel;
    SlaveView    *m_view;
    CommLogView  *m_log;
    SlaveData    *m_data;
    SlaveEngine  *m_engine;
    QThread      *m_thread;

    QLabel *m_lblConn;
    QLabel *m_lblPeer;
    QLabel *m_lblStats;
};

#endif
