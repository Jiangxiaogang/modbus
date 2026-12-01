#include "slavedata.h"

static const int DefaultAreaSize = 10000;

SlaveData::SlaveData(QObject *parent)
    : QObject(parent)
{
    for (int i = 0; i < 2; ++i)
    {
        m_bits[i].resize(DefaultAreaSize);
        m_bits[i].fill(false);
        m_regs[i].resize(DefaultAreaSize);
        m_regs[i].fill(0);
    }
}

bool SlaveData::isBitArea(int area) const
{
    return area == 0 || area == 1;
}

int SlaveData::regIndex(int area) const
{
    return area - 2;
}

void SlaveData::ensureSizeLocked(int area, int size)
{
    if (size <= 0)
    {
        return;
    }
    if (isBitArea(area))
    {
        QVector<bool> &v = m_bits[area];
        if (v.size() < size)
        {
            v.resize(size);
        }
    }
    else if (area >= 2 && area <= 3)
    {
        QVector<quint16> &v = m_regs[regIndex(area)];
        if (v.size() < size)
        {
            v.resize(size);
        }
    }
}

void SlaveData::ensureSize(int area, int size)
{
    QMutexLocker lock(&m_mutex);
    ensureSizeLocked(area, size);
}

int SlaveData::areaSize(int area) const
{
    QMutexLocker lock(&m_mutex);
    if (isBitArea(area))
    {
        return m_bits[area].size();
    }
    if (area >= 2 && area <= 3)
    {
        return m_regs[regIndex(area)].size();
    }
    return 0;
}

bool SlaveData::readBits(int area, int start, int count, QVector<bool> &out)
{
    out.clear();
    if (!isBitArea(area) || start < 0 || count < 0)
    {
        return false;
    }
    QMutexLocker lock(&m_mutex);
    const QVector<bool> &v = m_bits[area];
    if (start + count > v.size())
    {
        return false;
    }
    out.reserve(count);
    for (int i = 0; i < count; ++i)
    {
        out.append(v[start + i]);
    }
    return true;
}

bool SlaveData::readRegs(int area, int start, int count, QVector<quint16> &out)
{
    out.clear();
    if (area < 2 || area > 3 || start < 0 || count < 0)
    {
        return false;
    }
    QMutexLocker lock(&m_mutex);
    const QVector<quint16> &v = m_regs[regIndex(area)];
    if (start + count > v.size())
    {
        return false;
    }
    out.reserve(count);
    for (int i = 0; i < count; ++i)
    {
        out.append(v[start + i]);
    }
    return true;
}

bool SlaveData::writeBits(int area, int start, const QVector<bool> &vals)
{
    if (!isBitArea(area) || start < 0 || vals.isEmpty())
    {
        return false;
    }
    {
        QMutexLocker lock(&m_mutex);
        ensureSizeLocked(area, start + vals.size());
        QVector<bool> &v = m_bits[area];
        for (int i = 0; i < vals.size(); ++i)
        {
            v[start + i] = vals[i];
        }
    }
    for (int i = 0; i < vals.size(); ++i)
    {
        emit pointValueChanged(area, start + i);
    }
    return true;
}

bool SlaveData::writeRegs(int area, int start, const QVector<quint16> &vals)
{
    if (area < 2 || area > 3 || start < 0 || vals.isEmpty())
    {
        return false;
    }
    {
        QMutexLocker lock(&m_mutex);
        ensureSizeLocked(area, start + vals.size());
        QVector<quint16> &v = m_regs[regIndex(area)];
        for (int i = 0; i < vals.size(); ++i)
        {
            v[start + i] = vals[i];
        }
    }
    for (int i = 0; i < vals.size(); ++i)
    {
        emit pointValueChanged(area, start + i);
    }
    return true;
}

qint64 SlaveData::pointValue(int area, int addr, DataType type, ByteOrder byteOrder)
{
    if (isBitArea(area))
    {
        QMutexLocker lock(&m_mutex);
        if (addr < 0 || addr >= m_bits[area].size())
        {
            return 0;
        }
        return m_bits[area][addr] ? 1 : 0;
    }
    if (area < 2 || area > 3)
    {
        return 0;
    }

    QMutexLocker lock(&m_mutex);
    const QVector<quint16> &v = m_regs[regIndex(area)];
    if (addr < 0 || addr >= v.size())
    {
        return 0;
    }
    if (is32BitType(type))
    {
        if (addr + 1 >= v.size())
        {
            return 0;
        }
        quint32 bits = decode32(v[addr], v[addr + 1], byteOrder);
        return (type == TypeS32) ? (qint32)bits : (qint64)bits;
    }

    qint64 val = v[addr];
    if (byteOrder == ByteOrderBA)
    {
        val = swapBytes16((quint16)val);
    }
    if (type == TypeS16)
    {
        val = (qint16)(quint16)val;
    }
    return val;
}

void SlaveData::setPointValue(int area, int addr, DataType type, ByteOrder byteOrder, qint64 value)
{
    if (isBitArea(area))
    {
        {
            QMutexLocker lock(&m_mutex);
            ensureSizeLocked(area, addr + 1);
            if (addr < 0)
            {
                return;
            }
            m_bits[area][addr] = (value != 0);
        }
        emit pointValueChanged(area, addr);
        return;
    }
    if (area < 2 || area > 3 || addr < 0)
    {
        return;
    }

    int count = is32BitType(type) ? 2 : 1;
    {
        QMutexLocker lock(&m_mutex);
        ensureSizeLocked(area, addr + count);
        QVector<quint16> &v = m_regs[regIndex(area)];
        if (is32BitType(type))
        {
            quint16 w0 = 0, w1 = 0;
            encode32((quint32)value, byteOrder, w0, w1);
            v[addr] = w0;
            v[addr + 1] = w1;
        }
        else
        {
            quint16 out = (quint16)value;
            if (byteOrder == ByteOrderBA)
            {
                out = swapBytes16(out);
            }
            v[addr] = out;
        }
    }
    for (int i = 0; i < count; ++i)
    {
        emit pointValueChanged(area, addr + i);
    }
}

void SlaveData::clear()
{
    {
        QMutexLocker lock(&m_mutex);
        for (int i = 0; i < 2; ++i)
        {
            m_bits[i].fill(false);
            m_regs[i].fill(0);
        }
    }
    emit pointValueChanged(0, -1);
}
