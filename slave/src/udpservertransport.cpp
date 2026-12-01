#include "udpservertransport.h"
#include "errorcodes.h"

#include <QUdpSocket>

UdpServerTransport::UdpServerTransport(const QString &ip, int port, QObject *parent)
    : ITransport(parent), m_ip(ip), m_port(port)
{
}

UdpServerTransport::~UdpServerTransport()
{
    close();
}

ErrorCode UdpServerTransport::open()
{
    if (m_socket)
    {
        delete m_socket;
        m_socket = nullptr;
    }
    m_socket = new QUdpSocket(this);
    QHostAddress addr = m_ip.isEmpty() ? QHostAddress::Any : QHostAddress(m_ip);
    if (addr.isNull())
    {
        addr = QHostAddress::Any;
    }
    if (!m_socket->bind(addr, (quint16)m_port))
    {
        delete m_socket;
        m_socket = nullptr;
        return ErrorCode::UdpBindFailed;
    }
    return ErrorCode::Ok;
}

void UdpServerTransport::close()
{
    if (m_socket)
    {
        m_socket->close();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_peer = QHostAddress();
    m_peerPort = 0;
}

bool UdpServerTransport::isOpen() const
{
    return m_socket && m_socket->state() == QAbstractSocket::BoundState;
}

ErrorCode UdpServerTransport::write(const char *data, qint64 len, qint64 *written)
{
    if (!m_socket || m_peer.isNull())
    {
        return ErrorCode::ConnectionLost;
    }
    qint64 w = m_socket->writeDatagram(data, len, m_peer, m_peerPort);
    if (w < 0)
    {
        return ErrorCode::UdpWriteFailed;
    }
    if (written)
    {
        *written = w;
    }
    return ErrorCode::Ok;
}

ErrorCode UdpServerTransport::read(int timeoutMs, QByteArray &data)
{
    data.clear();
    if (!m_socket)
    {
        return ErrorCode::NotConnected;
    }
    if (!m_socket->waitForReadyRead(timeoutMs))
    {
        return ErrorCode::UdpRecvTimeout;
    }
    data.resize((int)m_socket->pendingDatagramSize());
    qint64 got = m_socket->readDatagram(data.data(), data.size(), &m_peer, &m_peerPort);
    if (got < 0)
    {
        data.clear();
        return ErrorCode::UdpRecvTimeout;
    }
    data.resize((int)got);
    return ErrorCode::Ok;
}

bool UdpServerTransport::hasPeer() const
{
    return !m_peer.isNull();
}

QString UdpServerTransport::peerInfo() const
{
    if (m_peer.isNull())
    {
        return QString();
    }
    return QString("%1:%2").arg(m_peer.toString()).arg(m_peerPort);
}
