#include "tcpservertransport.h"
#include "errorcodes.h"

#include <QTcpServer>
#include <QTcpSocket>
#include <QHostAddress>
#include <QElapsedTimer>

TcpServerTransport::TcpServerTransport(const QString &ip, int port, QObject *parent)
    : ITransport(parent), m_ip(ip), m_port(port)
{
}

TcpServerTransport::~TcpServerTransport()
{
    close();
}

ErrorCode TcpServerTransport::open()
{
    m_server = new QTcpServer(this);
    QHostAddress addr = m_ip.isEmpty() ? QHostAddress::Any : QHostAddress(m_ip);
    if (addr.isNull())
    {
        addr = QHostAddress::Any;
    }
    if (!m_server->listen(addr, (quint16)m_port))
    {
        delete m_server;
        m_server = nullptr;
        return ErrorCode::TcpListenFailed;
    }
    return ErrorCode::Ok;
}

void TcpServerTransport::close()
{
    if (m_client)
    {
        m_client->disconnectFromHost();
        m_client->deleteLater();
        m_client = nullptr;
    }
    if (m_server)
    {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
}

bool TcpServerTransport::isOpen() const
{
    return m_server && m_server->isListening();
}

void TcpServerTransport::acceptPending()
{
    while (m_server && m_server->hasPendingConnections())
    {
        QTcpSocket *c = m_server->nextPendingConnection();
        if (m_client)
        {
            m_client->disconnectFromHost();
            m_client->deleteLater();
        }
        m_client = c;
    }
}

ErrorCode TcpServerTransport::write(const char *data, qint64 len, qint64 *written)
{
    if (!m_client || m_client->state() != QAbstractSocket::ConnectedState)
    {
        return ErrorCode::ConnectionLost;
    }
    qint64 w = m_client->write(data, len);
    if (w < 0)
    {
        return ErrorCode::TcpWriteFailed;
    }
    m_client->flush();
    if (written)
    {
        *written = w;
    }
    return ErrorCode::Ok;
}

ErrorCode TcpServerTransport::read(int timeoutMs, QByteArray &data)
{
    data.clear();
    if (!m_server)
    {
        return ErrorCode::NotConnected;
    }

    QElapsedTimer timer;
    timer.start();
    while (true)
    {
        acceptPending();
        if (m_client && m_client->state() == QAbstractSocket::ConnectedState)
        {
            int remain = timeoutMs - (int)timer.elapsed();
            if (remain < 0)
            {
                remain = 0;
            }
            if (m_client->waitForReadyRead(remain))
            {
                data = m_client->readAll();
                return ErrorCode::Ok;
            }
        }
        int remain = timeoutMs - (int)timer.elapsed();
        if (remain <= 0)
        {
            return ErrorCode::TcpRecvTimeout;
        }
        m_server->waitForNewConnection(remain);
    }
}

bool TcpServerTransport::hasPeer() const
{
    return m_client && m_client->state() == QAbstractSocket::ConnectedState;
}

QString TcpServerTransport::peerInfo() const
{
    if (!m_client)
    {
        return QString();
    }
    return QString("%1:%2").arg(m_client->peerAddress().toString()).arg(m_client->peerPort());
}
