#include "slaveengine.h"
#include "slavedata.h"
#include "commmonitor.h"
#include "errorcodes.h"
#include "serialtransport.h"
#include "tcpservertransport.h"
#include "udpservertransport.h"

#include <QTimer>
#include <QVector>

static int be16(const QByteArray &p, int off)
{
    return ((quint8)p[off] << 8) | (quint8)p[off + 1];
}

SlaveEngine::SlaveEngine(SlaveData *data, QObject *parent)
    : QObject(parent), m_data(data)
{
}

SlaveEngine::~SlaveEngine()
{
    if (m_timer)
    {
        m_timer->stop();
    }
    // 兜底释放：若引擎在监听状态下被销毁（如退出时排队的 stopListen 未执行），
    // 确保 transport 及其 socket/串口资源被关闭释放。
    if (m_transport)
    {
        m_transport->close();
        delete m_transport;
        m_transport = nullptr;
    }
}

void SlaveEngine::startListen(const SlaveConfig &config)
{
    QMetaObject::invokeMethod(this, [this, config]{ doStartListen(config); }, Qt::QueuedConnection);
}

void SlaveEngine::stopListen()
{
    QMetaObject::invokeMethod(this, [this]{ doStopListen(); }, Qt::QueuedConnection);
}

ITransport *SlaveEngine::buildTransport(const SlaveConfig &config)
{
    const TransportConfig &t = config.transport;
    if (t.channel == ChannelSerial)
    {
        return new SerialTransport(t.portName, t.baudRate, t.parity, this);
    }
    if (t.netType == NetworkTCP)
    {
        return new TcpServerTransport(t.netAddr, t.netPort, this);
    }
    return new UdpServerTransport(t.netAddr, t.netPort, this);
}

void SlaveEngine::doStartListen(const SlaveConfig &config)
{
    // 轮询期间 transport 正被 read 使用，不能销毁重建，延迟到 doPoll 结束处理。
    if (m_polling)
    {
        m_pendingOp = OpStart;
        m_pendingConfig = config;
        return;
    }
    m_pendingOp = OpNone;
    if (m_transport)
    {
        m_transport->close();
        delete m_transport;
        m_transport = nullptr;
    }
    m_config = config;
    m_buffer.clear();

    m_transport = buildTransport(m_config);
    ErrorCode ec = m_transport->open();
    if (ec != ErrorCode::Ok)
    {
        delete m_transport;
        m_transport = nullptr;
        emit errorMessage(errorText(ec));
        emit listenStateChanged(false);
        return;
    }

    if (!m_timer)
    {
        m_timer = new QTimer(this);
        m_timer->setTimerType(Qt::PreciseTimer);
        connect(m_timer, &QTimer::timeout, this, &SlaveEngine::doPoll);
    }
    m_timer->start(10);

    m_listening = true;
    m_hasPeer = false;
    emit listenStateChanged(true);
    emit infoMessage(QString("监听已启动：本站地址 %1").arg(m_config.slave));
}

void SlaveEngine::doStopListen()
{
    // 轮询期间 transport 正被 read 使用，不能在此销毁，延迟到 doPoll 结束清理。
    if (m_polling)
    {
        m_pendingOp = OpStop;
        return;
    }
    finishStop();
}

void SlaveEngine::finishStop()
{
    if (m_timer)
    {
        m_timer->stop();
    }
    if (m_transport)
    {
        m_transport->close();
        delete m_transport;
        m_transport = nullptr;
    }
    m_buffer.clear();
    m_listening = false;
    m_hasPeer = false;
    m_pendingOp = OpNone;
    emit peerStateChanged(false, QString());
    emit listenStateChanged(false);
    emit infoMessage("监听已停止");
}

void SlaveEngine::doPoll()
{
    // 重入保护：doPoll 内的阻塞 I/O 不应触发事件循环重入。
    if (m_polling)
    {
        return;
    }
    m_polling = true;
    // 阻塞读期间暂停定时器，避免 timeout 事件与 socket 的 readyRead 事件
    // 在 waitForReadyRead 的事件循环里相互干扰，导致数据迟迟不被取走。
    if (m_timer)
    {
        m_timer->stop();
    }

    if (!m_transport || !m_transport->isOpen())
    {
        if (m_timer)
        {
            m_timer->start(10);
        }
        m_polling = false;
        return;
    }

    const bool peer = m_transport->hasPeer();
    if (peer != m_hasPeer)
    {
        m_hasPeer = peer;
        emit peerStateChanged(peer, m_transport->peerInfo());
    }

    QByteArray data;
    // 保留阻塞式读取以正确取到数据；重入保护阻断 waitForReadyRead
    // 在等待期间处理事件循环而触发 QTimer 造成的递归。
    ErrorCode ec = m_transport->read(20, data);
    if (ec == ErrorCode::Ok && !data.isEmpty() && m_pendingOp != OpStop)
    {
        m_buffer.append(data);
        // 防止无法成帧的垃圾数据导致接收缓冲无上限增长。
        if (m_buffer.size() > 65536)
        {
            m_buffer.clear();
        }
        handleBuffer();
    }

    m_polling = false;
    if (m_pendingOp == OpStop)
    {
        finishStop();
        return;
    }
    if (m_pendingOp == OpStart)
    {
        const SlaveConfig cfg = m_pendingConfig;
        m_pendingOp = OpNone;
        doStartListen(cfg);
        return;
    }
    if (m_timer)
    {
        m_timer->start(10);
    }
}

void SlaveEngine::handleBuffer()
{
    while (true)
    {
        int frameLen = 0;
        QByteArray frame = ModbusCodec::tryExtractRequest(m_config.protocol, m_buffer, &frameLen);
        if (frame.isEmpty())
        {
            break;
        }
        m_buffer.remove(0, frameLen);

        ModbusRequest req;
        ErrorCode err;
        if (!ModbusCodec::decodeRequest(m_config.protocol, frame, req, &err))
        {
            CommMonitor::instance().recordError(errorText(err));
            continue;
        }
        CommMonitor::instance().recordRx(frame, req.func);
        processRequest(req);
    }
}

void SlaveEngine::processRequest(const ModbusRequest &req)
{
    // 非本站地址（且非广播地址 0）则忽略，不作任何处理。
    if (req.slave != (quint8)m_config.slave && req.slave != 0)
    {
        CommMonitor::instance().recordInfo(
            QString("忽略从站地址 %1 的请求").arg(req.slave));
        return;
    }

    quint8 respFunc = req.func;
    QByteArray respPdu = buildResponse(req, respFunc);

    // 广播地址只执行写入、不返回响应。
    if (req.slave == 0)
    {
        return;
    }

    QByteArray frame = ModbusCodec::encodeResponse(m_config.protocol, req.transactionId,
                                                   req.slave, respFunc, respPdu);
    CommMonitor::instance().recordTx(frame, respFunc);
    if (m_transport)
    {
        m_transport->write(frame.constData(), frame.size());
    }
}

QByteArray SlaveEngine::buildResponse(const ModbusRequest &req, quint8 &respFunc)
{
    respFunc = req.func;
    const QByteArray &pdu = req.pdu;

    auto makeException = [req, &respFunc](quint8 code) {
        respFunc = req.func | 0x80;
        return QByteArray(1, (char)code);
    };

    switch (req.func)
    {
    case 0x01:   // 读线圈
    case 0x02:   // 读离散输入
    {
        if (pdu.size() < 4)
        {
            return makeException(0x03);
        }
        int start = be16(pdu, 0);
        int count = be16(pdu, 2);
        if (count < 1 || count > 2000)
        {
            return makeException(0x03);
        }
        int area = (req.func == 0x01) ? 0 : 1;
        QVector<bool> bits;
        if (!m_data->readBits(area, start, count, bits))
        {
            return makeException(0x02);
        }
        int byteCount = (count + 7) / 8;
        QByteArray p;
        p.append((char)byteCount);
        for (int i = 0; i < byteCount; ++i)
        {
            quint8 b = 0;
            for (int j = 0; j < 8; ++j)
            {
                int idx = i * 8 + j;
                if (idx < count && bits[idx])
                {
                    b |= (quint8)(1 << j);
                }
            }
            p.append((char)b);
        }
        return p;
    }

    case 0x03:   // 读保持寄存器
    case 0x04:   // 读输入寄存器
    {
        if (pdu.size() < 4)
        {
            return makeException(0x03);
        }
        int start = be16(pdu, 0);
        int count = be16(pdu, 2);
        if (count < 1 || count > 125)
        {
            return makeException(0x03);
        }
        int area = (req.func == 0x03) ? 2 : 3;
        QVector<quint16> regs;
        if (!m_data->readRegs(area, start, count, regs))
        {
            return makeException(0x02);
        }
        QByteArray p;
        p.append((char)(count * 2));
        for (quint16 r : regs)
        {
            p.append((char)((r >> 8) & 0xFF));
            p.append((char)(r & 0xFF));
        }
        return p;
    }

    case 0x05:   // 写单个线圈
    {
        if (pdu.size() < 4)
        {
            return makeException(0x03);
        }
        int addr = be16(pdu, 0);
        int value = be16(pdu, 2);
        if (value != 0xFF00 && value != 0x0000)
        {
            return makeException(0x03);
        }
        QVector<bool> bits;
        bits.append(value == 0xFF00);
        if (!m_data->writeBits(0, addr, bits))
        {
            return makeException(0x02);
        }
        return pdu.left(4);
    }

    case 0x06:   // 写单个寄存器
    {
        if (pdu.size() < 4)
        {
            return makeException(0x03);
        }
        int addr = be16(pdu, 0);
        quint16 value = (quint16)be16(pdu, 2);
        QVector<quint16> regs;
        regs.append(value);
        if (!m_data->writeRegs(2, addr, regs))
        {
            return makeException(0x02);
        }
        return pdu.left(4);
    }

    case 0x0F:   // 写多个线圈
    {
        if (pdu.size() < 5)
        {
            return makeException(0x03);
        }
        int start = be16(pdu, 0);
        int count = be16(pdu, 2);
        int byteCount = (quint8)pdu[4];
        if (count < 1 || count > 1968 || byteCount != (count + 7) / 8
            || pdu.size() < 5 + byteCount)
        {
            return makeException(0x03);
        }
        QVector<bool> bits;
        for (int i = 0; i < count; ++i)
        {
            quint8 b = (quint8)pdu[5 + i / 8];
            bits.append((b >> (i % 8)) & 1);
        }
        if (!m_data->writeBits(0, start, bits))
        {
            return makeException(0x02);
        }
        QByteArray p;
        p.append((char)((start >> 8) & 0xFF));
        p.append((char)(start & 0xFF));
        p.append((char)((count >> 8) & 0xFF));
        p.append((char)(count & 0xFF));
        return p;
    }

    case 0x10:   // 写多个寄存器
    {
        if (pdu.size() < 5)
        {
            return makeException(0x03);
        }
        int start = be16(pdu, 0);
        int count = be16(pdu, 2);
        int byteCount = (quint8)pdu[4];
        if (count < 1 || count > 123 || byteCount != count * 2
            || pdu.size() < 5 + byteCount)
        {
            return makeException(0x03);
        }
        QVector<quint16> regs;
        for (int i = 0; i < count; ++i)
        {
            quint16 r = (quint16)be16(pdu, 5 + i * 2);
            regs.append(r);
        }
        if (!m_data->writeRegs(2, start, regs))
        {
            return makeException(0x02);
        }
        QByteArray p;
        p.append((char)((start >> 8) & 0xFF));
        p.append((char)(start & 0xFF));
        p.append((char)((count >> 8) & 0xFF));
        p.append((char)(count & 0xFF));
        return p;
    }

    default:
        return makeException(0x01);   // 非法功能码
    }
}
