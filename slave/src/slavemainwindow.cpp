#include "slavemainwindow.h"
#include "slavepanel.h"
#include "slaveview.h"
#include "commlogview.h"
#include "slavedata.h"
#include "slaveengine.h"
#include "commmonitor.h"
#include "errorcodes.h"
#include "modbuscodec.h"
#include "aboutdialog.h"
#include "version.h"

#include <QSplitter>
#include <QStatusBar>
#include <QLabel>
#include <QThread>
#include <QShortcut>
#include <QKeySequence>

SlaveMainWindow::SlaveMainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QString("%1 v%2").arg(APP_PRODUCT_NAME).arg(APP_VERSION_STR));
    setMinimumSize(1024, 576);
    QSplitter *split = new QSplitter(Qt::Horizontal, this);
    m_panel = new SlavePanel(split);
    m_view  = new SlaveView(split);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);

    m_log = new CommLogView(this);
    QSplitter *vsplit = new QSplitter(Qt::Vertical, this);
    vsplit->addWidget(split);
    vsplit->addWidget(m_log);
    vsplit->setStretchFactor(0, 1);
    vsplit->setStretchFactor(1, 0);
    vsplit->setSizes({320, 130});
    setCentralWidget(vsplit);

    m_lblConn = new QLabel("未监听", this);
    m_lblPeer = new QLabel("无主站连接", this);
    m_lblStats = new QLabel("TX:0  RX:0  ERR:0", this);
    statusBar()->addWidget(m_lblConn, 1);
    statusBar()->addPermanentWidget(m_lblPeer);
    statusBar()->addPermanentWidget(m_lblStats);
    statusBar()->setStyleSheet("QStatusBar {border-top: 1px solid palette(mid);}");

    QShortcut *aboutSc = new QShortcut(QKeySequence(Qt::Key_F1), this);
    connect(aboutSc, &QShortcut::activated, this, [this]{ AboutDialog dlg(this); dlg.exec(); });

    m_data = new SlaveData(this);
    m_view->setSlaveData(m_data);

    m_thread = new QThread(this);
    m_engine = new SlaveEngine(m_data);
    m_panel->setController(m_engine);
    m_engine->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, m_engine, &QObject::deleteLater);
    m_thread->start();

    connect(m_engine, &SlaveEngine::listenStateChanged, this, &SlaveMainWindow::onListenState);
    connect(m_engine, &SlaveEngine::peerStateChanged, this, &SlaveMainWindow::onPeerState);
    connect(m_engine, &SlaveEngine::infoMessage, this, &SlaveMainWindow::onInfoMessage);
    connect(m_engine, &SlaveEngine::errorMessage, this, &SlaveMainWindow::onErrorMessage);

    connect(&CommMonitor::instance(), &CommMonitor::frameSent, m_log,
            [this](const QByteArray &frame, quint8 func){ m_log->appendFrame(true, frame, func); });
    connect(&CommMonitor::instance(), &CommMonitor::frameReceived, m_log,
            [this](const QByteArray &frame, quint8 func){ m_log->appendFrame(false, frame, func); });
    connect(&CommMonitor::instance(), &CommMonitor::errorLogged, m_log,
            [this](const QString &text, quint8){ m_log->appendError(text); });
    connect(&CommMonitor::instance(), &CommMonitor::infoLogged, m_log, &CommLogView::appendInfo);
    connect(&CommMonitor::instance(), &CommMonitor::countersChanged, this, &SlaveMainWindow::onCountersChanged);

    connect(m_data, &SlaveData::pointValueChanged, m_view, &SlaveView::onPointChanged);
}

SlaveMainWindow::~SlaveMainWindow()
{
    m_engine->stopListen();
    m_thread->quit();
    m_thread->wait();
    // 引擎随线程 deleteLater 销毁（其析构兜底释放 transport）；
    // 这里清空指针，避免面板持有的控制器变成悬空指针。
    m_engine = nullptr;
    m_panel->setController(nullptr);
}

void SlaveMainWindow::onListenState(bool listening)
{
    m_panel->setListening(listening);
    if (listening)
    {
        CommMonitor::instance().resetCounters();

        const SlaveConfig &cfg = m_panel->getConfig();
        QString endpoint = (cfg.transport.channel == ChannelSerial)
                           ? cfg.transport.portName
                           : QString("%1:%2").arg(cfg.transport.netAddr).arg(cfg.transport.netPort);
        m_lblConn->setText(QString("监听中(%1)").arg(endpoint));
        m_lblConn->setStyleSheet("QLabel{color:#0a;}");
    }
    else
    {
        m_lblConn->setText("未监听");
        m_lblConn->setStyleSheet("QLabel{color:#a00;}");
        m_lblPeer->setText("无主站连接");
    }
}

void SlaveMainWindow::onPeerState(bool hasPeer, const QString &peerInfo)
{
    if (hasPeer)
    {
        m_lblPeer->setText(QString("主站:%1").arg(peerInfo));
    }
    else
    {
        m_lblPeer->setText("无主站连接");
    }
}

void SlaveMainWindow::onCountersChanged(quint32 tx, quint32 rx, quint32 errors)
{
    m_lblStats->setText(QString("TX:%1  RX:%2  ERR:%3").arg(tx).arg(rx).arg(errors));
}

void SlaveMainWindow::onInfoMessage(const QString &text)
{
    m_log->appendInfo(text);
}

void SlaveMainWindow::onErrorMessage(const QString &text)
{
    m_log->appendError(text);
}
