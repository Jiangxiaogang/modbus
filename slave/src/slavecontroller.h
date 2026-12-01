#ifndef SLAVECONTROLLER_H
#define SLAVECONTROLLER_H

#include "modbuscodec.h"

// 从站模拟器控制器显式接口，UI 通过它向工作线程投递调用。
class ISlaveController
{
public:
    virtual ~ISlaveController() = default;

    virtual void startListen(const SlaveConfig &config) = 0;
    virtual void stopListen() = 0;
};

#endif
