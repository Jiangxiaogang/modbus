#ifndef SLAVEPANEL_H
#define SLAVEPANEL_H

#include "modbuscodec.h"
#include <QWidget>
#include <QComboBox>
#include <QRadioButton>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QGroupBox>

class ISlaveController;

// 从站监听配置面板：界面布局与主站连接面板一致，用于配置监听通道与本站协议参数。
class SlavePanel : public QWidget
{
    Q_OBJECT
public:
    explicit SlavePanel(QWidget *parent = nullptr);
    const SlaveConfig& getConfig();

    void setController(ISlaveController *controller);

public slots:
    void setListening(bool listening);

private slots:
    void onStartButton();

private:
    void refreshSerialPorts();
    void buildConfig();
    void setWidgetEnabled(bool enabled);

    bool         m_listening;
    SlaveConfig  m_config;
    ISlaveController *m_controller = nullptr;

    QRadioButton *m_serialRadio;
    QRadioButton *m_networkRadio;
    QPushButton  *m_startBtn;

    QGroupBox   *m_serGroup;
    QComboBox   *m_serPortCombo;
    QComboBox   *m_baudRateCombo;
    QComboBox   *m_parityCombo;

    QGroupBox   *m_netGroup;
    QComboBox   *m_netTypeCombo;
    QLineEdit   *m_netAddrEdit;
    QSpinBox    *m_netPortSpin;

    QComboBox   *m_protoCombo;
    QSpinBox    *m_slaveSpin;
};

#endif
