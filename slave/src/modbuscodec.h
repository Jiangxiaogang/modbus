#ifndef MODBUSCODEC_H
#define MODBUSCODEC_H

#include "errorcodes.h"
#include <QByteArray>
#include <QString>

enum ChannelType
{
    ChannelSerial = 0,
    ChannelNetwork,
};

enum NetworkType
{
    NetworkTCP = 0,
    NetworkUDP
};

enum ProtocolType
{
    ProtocolRTU  = 0,
    ProtocolTCP,
    ProtocolASCII
};

struct TransportConfig
{
    ChannelType  channel;

    QString portName;
    int     baudRate;
    int     parity;

    NetworkType netType;
    QString netAddr;
    int     netPort;
};

// 从站模拟配置：监听通道 + 协议类型 + 本站地址。
struct SlaveConfig
{
    TransportConfig transport;
    ProtocolType    protocol;
    int             slave;
};

// 解析出的 Modbus 请求帧。
struct ModbusRequest
{
    quint16   transactionId;  // TCP MBAP 事务号（RTU/ASCII 为 0）
    quint8    slave;
    quint8    func;
    QByteArray pdu;
};

quint16 modbusCrc(const char *data, int len);

quint8  modbusLrc(const char *data, int len);

class ModbusCodec
{
public:

    // 从站：从累积缓冲中提取一帧完整请求，返回空表示数据尚不完整。
    static QByteArray tryExtractRequest(ProtocolType proto,
                                        const QByteArray &buffer, int *frameLen);

    // 从站：解析请求帧，提取事务号、从站地址、功能码与 PDU。
    static bool decodeRequest(ProtocolType proto, const QByteArray &frame,
                              ModbusRequest &req, ErrorCode *err = nullptr);

    // 从站：编码响应帧，TCP 时回显请求事务号。
    static QByteArray encodeResponse(ProtocolType proto, quint16 transactionId,
                                     quint8 slave, quint8 func, const QByteArray &pdu);

    static QByteArray toHex(const QByteArray &bytes);

    static QString exceptionText(quint8 code);
};

#endif
