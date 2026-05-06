#ifndef DEVICEMANAGER_H
#define DEVICEMANAGER_H

#include <QObject>
#include "GlobalDefine.h"
#include "AbstractPort.h"

class DeviceManager : public QObject {
public:
    explicit DeviceManager(QObject *parent = nullptr);
    ~DeviceManager();

    void setPort(AbstractPort *port);

public slots:
    void connectDevice();
    void disconnectDevice();
    void onRawDataReceived(const QByteArray &data);

signals:
    void deviceStatusChanged(bool connected);
    void temperatureUpdated(float temp);    // 用于通知view更新
    void errorMessage(const QString &msg);

private:
    AbstractPort *m_port = nullptr;
    bool m_connected = false;
};

#endif