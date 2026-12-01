#ifndef SLAVEDATA_H
#define SLAVEDATA_H

#include "registertypes.h"
#include <QObject>
#include <QVector>
#include <QMutex>

// 从站模拟数据模型：维护 4 个数据区的原始数据（线圈/离散量为位、
// 保持/输入寄存器为 16 位字），并提供按数据类型与字节序组合的点位视图。
// 工作线程（协议引擎）与 UI 线程都会访问，所有接口内部加锁。
class SlaveData : public QObject
{
    Q_OBJECT
public:
    explicit SlaveData(QObject *parent = nullptr);

    // 协议层：位区（area 0/1）、寄存器区（area 2/3）
    int  areaSize(int area) const;
    bool readBits(int area, int start, int count, QVector<bool> &out);
    bool readRegs(int area, int start, int count, QVector<quint16> &out);
    bool writeBits(int area, int start, const QVector<bool> &vals);
    bool writeRegs(int area, int start, const QVector<quint16> &vals);

    // UI 层：点位值（按数据类型与字节序组合）
    qint64 pointValue(int area, int addr, DataType type, ByteOrder byteOrder);
    void   setPointValue(int area, int addr, DataType type, ByteOrder byteOrder, qint64 value);

    void ensureSize(int area, int size);
    void clear();

signals:
    void pointValueChanged(int area, int addr);

private:
    bool isBitArea(int area) const;
    int  regIndex(int area) const;
    void ensureSizeLocked(int area, int size);

    QVector<bool>    m_bits[2];   // [0] 线圈 area0，[1] 离散量 area1
    QVector<quint16> m_regs[2];   // [0] 保持寄存器 area2，[1] 输入寄存器 area3
    mutable QMutex   m_mutex;
};

#endif
