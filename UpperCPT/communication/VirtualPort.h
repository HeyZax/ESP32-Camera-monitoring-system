#ifndef VIRTUALPORT_H
#define VIRTUALPORT_H

#include "AbstractPort.h"
#include <QTimer>

class VirtualPort : public AbstractPort
{
    Q_OBJECT
public:
    explicit VirtualPort(QObject *parent = nullptr);
    ~VirtualPort();

    bool open(const QString &portName) override;
    void close() override;
    void writeData(const QByteArray &data) override;

private slots:
    void generateMockData();    // 定时模拟硬件发数据

private:
    QTimer *m_timer;
    bool m_isOpen = false;
};

#endif