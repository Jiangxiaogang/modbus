#ifndef UDPSERVERTRANSPORT_H
#define UDPSERVERTRANSPORT_H

#include "modbustransport.h"
#include <QHostAddress>

class QUdpSocket;

// 从站 UDP 服务端传输：绑定本地端口接收主站报文，响应发回最近一次请求的来源。
class UdpServerTransport : public ITransport
{
    Q_OBJECT
public:
    explicit UdpServerTransport(const QString &ip, int port, QObject *parent = nullptr);
    ~UdpServerTransport() override;

    ErrorCode open() override;
    void close() override;
    bool isOpen() const override;
    ErrorCode write(const char *data, qint64 len, qint64 *written = nullptr) override;
    ErrorCode read(int timeoutMs, QByteArray &data) override;

    bool hasPeer() const override;
    QString peerInfo() const override;

private:
    QString     m_ip;
    int         m_port;
    QUdpSocket *m_socket = nullptr;
    QHostAddress m_peer;
    quint16     m_peerPort = 0;
};

#endif
