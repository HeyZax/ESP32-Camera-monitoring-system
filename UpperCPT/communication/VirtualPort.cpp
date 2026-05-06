#include "VirtualPort.h"
#include <QDebug>
#include <QRandomGenerator>

VirtualPort::VirtualPort(QObject *parent) : AbstractPort(parent)
{
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &VirtualPort::generateMockData);
}

VirtualPort::~VirtualPort()
{
    close();
}

bool VirtualPort::open(const QString &portName)
{
    Q_UNUSED(portName)
    if (m_isOpen) return true;

    m_isOpen = true;
    m_timer->start(2000);   // 每2秒模拟一次数据上报
    qDebug() << "[VirtualPort] Opened, start generating mock data...";
    emit errorOccurred(""); // 清空错误
    return true;
}

void VirtualPort::close()
{
    if (!m_isOpen) return;
    m_timer->stop();
    m_isOpen = false;
    qDebug() << "[VirtualPort] Closed.";
}

void VirtualPort::writeData(const QByteArray &data)
{
    QDebug() << "[VirtualPort] Write (ignored):" << data.toHex();
    // 模拟硬件不处理写入，只上报
}

void VirtualPort::generateMockData()
{
    if (!m_isOpen) return;
    // 模拟协议：固定头 0xAA 0xBB + 4字节浮点数温度(小端)
    QByteArray mockFrame;
    mockFrame.append(0xAA);
    mockFrame.append(0xBB);

    float temp = 25.0f + QRandomGenerator::global()->bounded(15.0f);    // 25~40度随机
    mockFrame.append(reinterpret_cast<const char*>(&temp), sizeof(temp));

    qDebug() << "[VirtualPort] Generated frame:" << mockFrame.toHex();
    emit dataReceived(mockFrame);
}
