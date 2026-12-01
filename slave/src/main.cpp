#include <QApplication>
#include <QCoreApplication>
#include <QTextStream>
#include <QStringList>
#include <QDateTime>
#include <QTimer>
#include "slavemainwindow.h"
#include "slavedata.h"
#include "slaveengine.h"
#include "commmonitor.h"
#include "modbuscodec.h"

static void logLine(const QString &tag, const QString &text)
{
    QTextStream out(stdout);
    out << QDateTime::currentDateTime().toString("hh:mm:ss.zzz") << " "
        << tag << " " << text << "\n";
    out.flush();
}

// 无界面测试模式，便于脚本化验证收发：
//   modbus-slave --headless tcp <port> <slaveid> [rtu|tcp|ascii]
//   modbus-slave --headless udp <port> <slaveid> [rtu|tcp|ascii]
//   modbus-slave --headless serial <port> <baud> <slaveid> [rtu|ascii]
static int runHeadless(const QStringList &args)
{
    SlaveConfig cfg;
    cfg.transport.channel = ChannelNetwork;
    cfg.transport.netType = NetworkTCP;
    cfg.transport.netAddr = "0.0.0.0";
    cfg.transport.netPort = 502;
    cfg.transport.baudRate = 9600;
    cfg.transport.parity = 0;
    cfg.protocol = ProtocolTCP;
    cfg.slave = 1;

    int idx = 2;
    const QString channel = args.value(idx++).toLower();
    if (channel == "tcp" || channel == "udp")
    {
        cfg.transport.channel = ChannelNetwork;
        cfg.transport.netType = (channel == "udp") ? NetworkUDP : NetworkTCP;
        cfg.transport.netPort = args.value(idx++).toInt();
        cfg.slave = args.value(idx++).toInt();
        const QString proto = args.value(idx++).toLower();
        cfg.protocol = (proto == "rtu") ? ProtocolRTU
                     : (proto == "ascii") ? ProtocolASCII : ProtocolTCP;
    }
    else if (channel == "serial")
    {
        cfg.transport.channel = ChannelSerial;
        cfg.transport.portName = args.value(idx++);
        cfg.transport.baudRate = args.value(idx++).toInt();
        cfg.slave = args.value(idx++).toInt();
        const QString proto = args.value(idx++).toLower();
        cfg.protocol = (proto == "ascii") ? ProtocolASCII : ProtocolRTU;
    }

    logLine("[START]", QString("channel=%1 protocol=%2 slave=%3 port=%4")
                           .arg(channel).arg(cfg.protocol).arg(cfg.slave)
                           .arg(cfg.transport.netPort));

    SlaveData data;
    SlaveEngine engine(&data);

    QObject::connect(&CommMonitor::instance(), &CommMonitor::frameReceived,
                     [](const QByteArray &f, quint8){ logLine("[RX]", ModbusCodec::toHex(f)); });
    QObject::connect(&CommMonitor::instance(), &CommMonitor::frameSent,
                     [](const QByteArray &f, quint8){ logLine("[TX]", ModbusCodec::toHex(f)); });
    QObject::connect(&CommMonitor::instance(), &CommMonitor::infoLogged,
                     [](const QString &t){ logLine("[INFO]", t); });
    QObject::connect(&CommMonitor::instance(), &CommMonitor::errorLogged,
                     [](const QString &t, quint8){ logLine("[ERR]", t); });

    engine.startListen(cfg);

    // --selftest：反复启停以验证停止/重启在轮询期间不崩溃，完成后自动退出。
    // 注意：定时器须在 exec() 期间存活，故声明在 if 块外，避免块结束即析构。
    QTimer selftestTimer;
    if (args.contains("--selftest"))
    {
        QObject::connect(&selftestTimer, &QTimer::timeout, [&engine, &cfg, &selftestTimer]{
            static int n = 0;
            if (n % 2 == 0)
            {
                engine.stopListen();
            }
            else
            {
                engine.startListen(cfg);
            }
            ++n;
            if (n >= 20)
            {
                selftestTimer.stop();
                logLine("[SELFTEST]", "启停自测完成，无崩溃");
                QCoreApplication::quit();
            }
        });
        selftestTimer.start(150);
    }

    return QCoreApplication::exec();
}

int main(int argc, char *argv[])
{
    bool headless = false;
    for (int i = 1; i < argc; ++i)
    {
        if (qstrcmp(argv[i], "--headless") == 0)
        {
            headless = true;
        }
    }

    if (headless)
    {
        QCoreApplication app(argc, argv);
        return runHeadless(app.arguments());
    }

    QApplication app(argc, argv);
    QApplication::setApplicationName("ModbusSlave");
    SlaveMainWindow w;
    w.show();
    return app.exec();
}
