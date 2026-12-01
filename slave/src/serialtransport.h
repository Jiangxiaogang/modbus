#ifndef SERIALTRANSPORT_H
#define SERIALTRANSPORT_H

#include "modbustransport.h"

class QSerialPort;

// 从站串口传输：打开串口接收主站请求、发送响应。
// 与主站不同，写响应前不清理输入缓冲，避免丢弃已排队的后续请求。
class SerialTransport : public ITransport
{
    Q_OBJECT
public:
    explicit SerialTransport(const QString &portName, int baudRate, int parity,
                             QObject *parent = nullptr);
    ~SerialTransport() override;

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
    int charIntervalMs() const;
    void drain();

    QString      m_portName;
    int          m_baudRate;
    int          m_parity;
    QSerialPort *m_serial = nullptr;
    QByteArray   m_inBuffer;
};

#endif
