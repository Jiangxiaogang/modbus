#ifndef TCPSERVERTRANSPORT_H
#define TCPSERVERTRANSPORT_H

#include "modbustransport.h"
#include <QByteArray>

class QTcpServer;
class QTcpSocket;

// 从站 TCP 服务端传输：监听指定端口，接受主站连接并收发报文。
// 采用“单活跃客户端”模型：始终服务最近连接的客户端，新连接会替换旧连接。
// 接收依赖 readyRead 信号累积到内部缓冲，避免 waitForReadyRead 在事件循环中
// 与定时器等事件相互干扰而丢失数据。
class TcpServerTransport : public ITransport
{
    Q_OBJECT
public:
    explicit TcpServerTransport(const QString &ip, int port, QObject *parent = nullptr);
    ~TcpServerTransport() override;

    ErrorCode open() override;
    void close() override;
    bool isOpen() const override;
    ErrorCode write(const char *data, qint64 len, qint64 *written = nullptr) override;
    ErrorCode read(int timeoutMs, QByteArray &data) override;

    bool hasPeer() const override;
    QString peerInfo() const override;

private slots:
    void onReadyRead();

private:
    void acceptPending();
    void drainClient();

    QString    m_ip;
    int        m_port;
    QTcpServer *m_server = nullptr;
    QTcpSocket *m_client = nullptr;
    QByteArray  m_inBuffer;
};

#endif
