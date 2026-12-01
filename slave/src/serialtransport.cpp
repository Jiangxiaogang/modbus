#include "serialtransport.h"
#include "errorcodes.h"

#include <QSerialPort>
#include <QThread>
#include <QEventLoop>
#include <QTimer>

static QSerialPort::Parity toParity(int parity)
{
    switch (parity)
    {
    case 1: return QSerialPort::OddParity;
    case 2: return QSerialPort::EvenParity;
    default: return QSerialPort::NoParity;
    }
}

SerialTransport::SerialTransport(const QString &portName, int baudRate, int parity,
                                 QObject *parent)
    : ITransport(parent), m_portName(portName), m_baudRate(baudRate), m_parity(parity)
{
}

SerialTransport::~SerialTransport()
{
    close();
}

int SerialTransport::charIntervalMs() const
{
    const double charBits = (m_parity == 0) ? 11.0 : 12.0;
    int ms = (int)(charBits * 1000.0 / (double)m_baudRate * 3.5);
    return ms < 1 ? 1 : ms;
}

ErrorCode SerialTransport::open()
{
    if (m_serial)
    {
        delete m_serial;
        m_serial = nullptr;
    }
    m_serial = new QSerialPort(this);
    m_serial->setPortName(m_portName);
    m_serial->setBaudRate(m_baudRate);
    m_serial->setDataBits(QSerialPort::Data8);
    m_serial->setStopBits(QSerialPort::OneStop);
    m_serial->setParity(toParity(m_parity));
    m_serial->setFlowControl(QSerialPort::NoFlowControl);
    if (!m_serial->open(QIODevice::ReadWrite))
    {
        delete m_serial;
        m_serial = nullptr;
        return ErrorCode::SerialOpenFailed;
    }
    m_serial->clear(QSerialPort::AllDirections);
    connect(m_serial, &QSerialPort::readyRead, this, &SerialTransport::onReadyRead);
    return ErrorCode::Ok;
}

void SerialTransport::close()
{
    if (m_serial)
    {
        m_serial->close();
        delete m_serial;
        m_serial = nullptr;
    }
    m_inBuffer.clear();
}

bool SerialTransport::isOpen() const
{
    return m_serial && m_serial->isOpen();
}

ErrorCode SerialTransport::write(const char *data, qint64 len, qint64 *written)
{
    if (!isOpen())
    {
        return ErrorCode::ConnectionLost;
    }
    qint64 w = m_serial->write(data, len);
    if (w < 0)
    {
        return ErrorCode::SerialWriteFailed;
    }
    m_serial->waitForBytesWritten(1000);
    QThread::msleep(charIntervalMs());
    if (written)
    {
        *written = w;
    }
    return ErrorCode::Ok;
}

void SerialTransport::onReadyRead()
{
    if (m_serial)
    {
        m_inBuffer += m_serial->readAll();
    }
}

void SerialTransport::drain()
{
    if (m_serial && m_serial->bytesAvailable() > 0)
    {
        m_inBuffer += m_serial->readAll();
    }
}

ErrorCode SerialTransport::read(int timeoutMs, QByteArray &data)
{
    data.clear();
    if (!isOpen())
    {
        return ErrorCode::ConnectionLost;
    }

    drain();
    if (!m_inBuffer.isEmpty())
    {
        data = m_inBuffer;
        m_inBuffer.clear();
        return ErrorCode::Ok;
    }
    if (timeoutMs <= 0)
    {
        return ErrorCode::SerialRecvTimeout;
    }

    // 信号驱动等待 readyRead 或超时，避免 waitForReadyRead 在事件循环中丢失数据。
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    timer.start(timeoutMs);
    QMetaObject::Connection c1 = connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QMetaObject::Connection c2 = connect(m_serial, &QSerialPort::readyRead, &loop, &QEventLoop::quit);
    loop.exec();
    disconnect(c1);
    disconnect(c2);

    drain();
    if (!m_inBuffer.isEmpty())
    {
        data = m_inBuffer;
        m_inBuffer.clear();
        return ErrorCode::Ok;
    }
    return ErrorCode::SerialRecvTimeout;
}

bool SerialTransport::hasPeer() const
{
    return isOpen();
}

QString SerialTransport::peerInfo() const
{
    return m_portName;
}
