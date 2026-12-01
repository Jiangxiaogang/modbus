#include "modbuscodec.h"

quint16 modbusCrc(const char *data, int len)
{
    quint16 crc = 0xFFFF;
    for (int i = 0; i < len; ++i)
    {
        crc ^= (quint8)data[i];
        for (int b = 0; b < 8; ++b)
        {
            if (crc & 0x0001)
            {
                crc = (crc >> 1) ^ 0xA001;
            }
            else
            {
                crc >>= 1;
            }
        }
    }
    return crc;
}

quint8 modbusLrc(const char *data, int len)
{
    int sum = 0;
    for (int i = 0; i < len; ++i)
    {
        sum += (quint8)data[i];
    }
    return (quint8)(((sum ^ 0xFF) + 1) & 0xFF);
}

static int hexNibble(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f')
    {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return -1;
}

static bool fromHexBytes(const QByteArray &hex, QByteArray &out)
{
    if (hex.size() % 2 != 0)
    {
        return false;
    }
    out.clear();
    out.reserve(hex.size() / 2);
    for (int i = 0; i < hex.size(); i += 2)
    {
        int hi = hexNibble(hex[i]);
        int lo = hexNibble(hex[i + 1]);
        if (hi < 0 || lo < 0)
        {
            return false;
        }
        out.append((char)((hi << 4) | lo));
    }
    return true;
}

QByteArray ModbusCodec::toHex(const QByteArray &bytes)
{
    QByteArray hex = bytes.toHex().toUpper();
    QByteArray out;
    out.reserve(hex.size() * 3 / 2);
    for (int i = 0; i < hex.size(); i += 2)
    {
        if (i)
        {
            out.append(' ');
        }
        out.append(hex.mid(i, 2));
    }
    return out;
}

// 计算一帧 RTU 请求的字节长度（addr+func+pdu+crc）。
// 返回 -1 表示缓冲尚不完整，需要继续接收。
static int rtuRequestLength(const QByteArray &buffer)
{
    if (buffer.size() < 4)
    {
        return -1;
    }
    const quint8 func = (quint8)buffer[1];
    switch (func)
    {
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
    case 0x05:
    case 0x06:
        return 8;
    case 0x0F:
    case 0x10:
    {
        if (buffer.size() < 7)
        {
            return -1;
        }
        const int byteCount = (quint8)buffer[6];
        return 9 + byteCount;
    }
    default:
        // 未知功能码无法推断长度，取当前缓冲全部（串口按帧间隔分隔）。
        return buffer.size();
    }
}

QByteArray ModbusCodec::tryExtractRequest(ProtocolType proto,
                                          const QByteArray &buffer, int *frameLen)
{
    *frameLen = 0;
    if (buffer.isEmpty())
    {
        return QByteArray();
    }

    if (proto == ProtocolRTU)
    {
        int need = rtuRequestLength(buffer);
        if (need < 0 || buffer.size() < need)
        {
            return QByteArray();
        }
        *frameLen = need;
        return buffer.left(need);
    }
    else if (proto == ProtocolASCII)
    {
        int start = buffer.indexOf(':');
        if (start < 0)
        {
            return QByteArray();
        }
        int end = buffer.indexOf("\r\n", start);
        if (end < 0)
        {
            return QByteArray();
        }
        *frameLen = end + 2 - start;
        return buffer.mid(start, end + 2 - start);
    }
    else
    {
        if (buffer.size() < 6)
        {
            return QByteArray();
        }
        int len = ((quint8)buffer[4] << 8) | (quint8)buffer[5];
        int total = 6 + len;
        if (buffer.size() < total)
        {
            return QByteArray();
        }
        *frameLen = total;
        return buffer.left(total);
    }
}

bool ModbusCodec::decodeRequest(ProtocolType proto, const QByteArray &frame,
                                ModbusRequest &req, ErrorCode *err)
{
    req.transactionId = 0;
    req.slave = 0;
    req.func = 0;
    req.pdu.clear();
    if (err)
    {
        *err = ErrorCode::FrameParseFailed;
    }
    if (frame.isEmpty())
    {
        return false;
    }

    if (proto == ProtocolRTU)
    {
        if (frame.size() < 4)
        {
            return false;
        }
        QByteArray body = frame.left(frame.size() - 2);
        quint16 crc = modbusCrc(body.constData(), body.size());
        quint16 got = (quint8)frame[frame.size() - 1];
        got = (got << 8) | (quint8)frame[frame.size() - 2];
        if (crc != got)
        {
            return false;
        }
        req.slave = (quint8)frame[0];
        req.func  = (quint8)frame[1];
        req.pdu   = frame.mid(2, frame.size() - 4);
        return true;
    }
    else if (proto == ProtocolASCII)
    {
        if (frame[0] != ':' || !frame.endsWith("\r\n"))
        {
            return false;
        }
        QByteArray hex = frame.mid(1, frame.size() - 3);
        QByteArray bytes;
        if (!fromHexBytes(hex, bytes) || bytes.size() < 3)
        {
            return false;
        }
        quint8 lrc = modbusLrc(bytes.constData(), bytes.size() - 1);
        if (lrc != (quint8)bytes[bytes.size() - 1])
        {
            return false;
        }
        req.slave = (quint8)bytes[0];
        req.func  = (quint8)bytes[1];
        req.pdu   = bytes.mid(2, bytes.size() - 3);
        return true;
    }
    else
    {
        if (frame.size() < 8)
        {
            if (err)
            {
                *err = ErrorCode::FrameLengthError;
            }
            return false;
        }
        int len = ((quint8)frame[4] << 8) | (quint8)frame[5];
        if (len != frame.size() - 6)
        {
            if (err)
            {
                *err = ErrorCode::FrameLengthError;
            }
            return false;
        }
        req.transactionId = ((quint8)frame[0] << 8) | (quint8)frame[1];
        req.slave = (quint8)frame[6];
        req.func  = (quint8)frame[7];
        req.pdu   = frame.mid(8);
        return true;
    }
}

QByteArray ModbusCodec::encodeResponse(ProtocolType proto, quint16 transactionId,
                                       quint8 slave, quint8 func, const QByteArray &pdu)
{
    QByteArray frame;
    frame.append((char)slave);
    frame.append((char)func);
    frame.append(pdu);

    if (proto == ProtocolRTU)
    {
        quint16 crc = modbusCrc(frame.constData(), frame.size());
        frame.append((char)(crc & 0xFF));
        frame.append((char)((crc >> 8) & 0xFF));
    }
    else if (proto == ProtocolASCII)
    {
        quint8 lrc = modbusLrc(frame.constData(), frame.size());
        QByteArray out = ":";
        out.append(frame.toHex().toUpper());
        out.append(QByteArray(1, (char)lrc).toHex().toUpper());
        out.append("\r\n");
        return out;
    }
    else
    {
        QByteArray mbap;
        mbap.append((char)((transactionId >> 8) & 0xFF));
        mbap.append((char)(transactionId & 0xFF));
        mbap.append((char)0x00);
        mbap.append((char)0x00);
        int len = frame.size();
        mbap.append((char)((len >> 8) & 0xFF));
        mbap.append((char)(len & 0xFF));
        return mbap + frame;
    }
    return frame;
}

QString ModbusCodec::exceptionText(quint8 code)
{
    switch (code)
    {
    case 0x01: return "非法功能码";
    case 0x02: return "非法数据地址";
    case 0x03: return "非法数据值";
    case 0x04: return "从站设备故障";
    case 0x05: return "确认";
    case 0x06: return "从站忙";
    case 0x08: return "存储奇偶错误";
    case 0x0A: return "网关路径不可用";
    case 0x0B: return "网关目标设备无响应";
    default:   return QString("异常码 0x%1").arg(code, 2, 16, QLatin1Char('0'));
    }
}
