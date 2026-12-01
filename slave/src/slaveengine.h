#ifndef SLAVEENGINE_H
#define SLAVEENGINE_H

#include "modbuscodec.h"
#include "slavecontroller.h"
#include <QObject>
#include <QByteArray>

class SlaveData;
class ITransport;
class QTimer;

// 从站协议引擎：在工作线程接收主站请求、读写模拟数据并返回响应。
class SlaveEngine : public QObject, public ISlaveController
{
    Q_OBJECT
public:
    explicit SlaveEngine(SlaveData *data, QObject *parent = nullptr);
    ~SlaveEngine() override;

    void startListen(const SlaveConfig &config) override;
    void stopListen() override;

signals:
    void listenStateChanged(bool listening);
    void peerStateChanged(bool hasPeer, const QString &peerInfo);
    void infoMessage(const QString &text);
    void errorMessage(const QString &text);

private slots:
    void doStartListen(const SlaveConfig &config);
    void doStopListen();
    void doPoll();

private:
    ITransport *buildTransport(const SlaveConfig &config);
    void handleBuffer();
    void processRequest(const ModbusRequest &req);
    QByteArray buildResponse(const ModbusRequest &req, quint8 &respFunc);
    void finishStop();

    enum PendingOp { OpNone, OpStart, OpStop };

    SlaveConfig  m_config;
    SlaveConfig  m_pendingConfig;
    SlaveData   *m_data = nullptr;
    ITransport  *m_transport = nullptr;
    QTimer      *m_timer = nullptr;
    QByteArray   m_buffer;
    bool         m_listening = false;
    bool         m_hasPeer = false;
    bool         m_polling = false;
    PendingOp    m_pendingOp = OpNone;
};

#endif
