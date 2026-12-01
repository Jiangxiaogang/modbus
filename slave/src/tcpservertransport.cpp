#include "tcpservertransport.h"
#include "errorcodes.h"

#include <QTcpServer>
#include <QTcpSocket>
#include <QHostAddress>
#include <QEventLoop>
#include <QTimer>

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
    if (m_server)
    {
        delete m_server;
        m_server = nullptr;
    }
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
        m_client->disconnect(this);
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
    m_inBuffer.clear();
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
            m_client->disconnect(this);
            m_client->disconnectFromHost();
            m_client->deleteLater();
        }
        m_client = c;
        connect(c, &QAbstractSocket::readyRead, this, &TcpServerTransport::onReadyRead);
    }
}

void TcpServerTransport::onReadyRead()
{
    if (m_client)
    {
        m_inBuffer += m_client->readAll();
    }
}

void TcpServerTransport::drainClient()
{
    if (m_client && m_client->bytesAvailable() > 0)
    {
        m_inBuffer += m_client->readAll();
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

    acceptPending();
    drainClient();
    if (!m_inBuffer.isEmpty())
    {
        data = m_inBuffer;
        m_inBuffer.clear();
        return ErrorCode::Ok;
    }
    if (timeoutMs <= 0)
    {
        return ErrorCode::TcpRecvTimeout;
    }

    // 用事件循环等待 readyRead 信号或超时：信号驱动，比 waitForReadyRead 可靠。
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    timer.start(timeoutMs);

    QList<QMetaObject::Connection> conns;
    conns << connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    conns << connect(m_server, &QTcpServer::newConnection, &loop, &QEventLoop::quit);
    if (m_client)
    {
        conns << connect(m_client, &QAbstractSocket::readyRead, &loop, &QEventLoop::quit);
        conns << connect(m_client, &QAbstractSocket::disconnected, &loop, &QEventLoop::quit);
    }
    loop.exec();
    for (const QMetaObject::Connection &c : conns)
    {
        disconnect(c);
    }

    acceptPending();
    drainClient();
    if (!m_inBuffer.isEmpty())
    {
        data = m_inBuffer;
        m_inBuffer.clear();
        return ErrorCode::Ok;
    }
    return ErrorCode::TcpRecvTimeout;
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
