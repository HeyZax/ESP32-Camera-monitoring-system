#include "DeviceManager.h"
#include <QDebug>

DeviceManager::DeviceManager(QObject *parent) : QObject(parent) {}

DeviceManager::~DeviceManager()
{
    disconnectDevice();
}

void DeviceManager::setPort(AbstractPort *port)
{
    if (m_port) {
        disconnect(m_port, nullptr, this, nullptr);
    }
    m_port = port;
    if (m_port) {
        connect(m_port, &AbstractPort::dataReceived, this, &DeviceManager::onRawDataReceived);
        connect(m_port, &AbstractPort::errorOccurred, this, &DeviceManager::errorMessage);
    }
}

void DeviceManager::connectDevice()
{
    if (!m_port) {
        emit errorMessage("未设置通信端口");
        return;
    }

    // 虚拟端口名随意填，实际串口需传入 "/dev/ttyS0"
    if (m_port->open("SIM")) {
        m_connected = true;
        emit deviceStatusChanged(true);
        qDebug() << "[DeviceManager] Connected.";
    } else {
        emit errorMessage("连接失败");
    }
}

void DeviceManager::disconnectDevice()
{
    if (m_port) {
        m_port->close();
    }
    m_connected = false;
    emit deviceStatusChanged(false);
    qDebug() << "[DeviceManager] Disconnected.";
}

void DeviceManager::onRawDataReceived(const QByteArray &data)
{
    // 简单协议解析：头部 0xAA 0xBB + 4字节float
    if (data.size() < 6) return;
    if (static_cast<quint8>(data[0]) != 0xAA || static_cast<quint8>(data[1]) != 0xBB) return;
    float temp = 0.0f;
    memcpy(&temp, data.constData() + 2, sizeof(temp));

    qDebug() << "[DeviceManager] Parsed temperature:" << temp;
    emit temperatureUpdated(temp);
}
