#ifndef CONNECTIONPANEL_H
#define CONNECTIONPANEL_H

#include "modbuscodec.h"
#include <QWidget>
#include <QComboBox>
#include <QRadioButton>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QGroupBox>

class IModbusController;

class ConnectionPanel : public QWidget
{
    Q_OBJECT
public:
    explicit ConnectionPanel(QWidget *parent = nullptr);
    const ModbusConfig& getConfig();

    void setController(IModbusController *controller);

public slots:
    void setConnected(bool connected);

private slots:
    void onConnectButton();
    void onProtocolChanged();

private:
    void refreshSerialPorts();
    void buildConfig();
    void setWidgetEnabled(bool enabled);
    void setTransportEnabled(bool enabled);
    void setProtocolEnabled(bool enabled);

    bool         m_connected;
    ModbusConfig m_config;
    IModbusController *m_controller = nullptr;

    QRadioButton *m_serialRadio;
    QRadioButton *m_networkRadio;
    QPushButton  *m_connectBtn;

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
    QSpinBox    *m_timeoutSpin;
    QSpinBox    *m_pollSpin;
    QComboBox   *m_readModeCombo;
    QComboBox   *m_coilFuncCombo;
    QComboBox   *m_regFuncCombo;
};

#endif
