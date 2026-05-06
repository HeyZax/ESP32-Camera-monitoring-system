#ifndef ABSTRACTPORT_H
#define ABSTRACTPORT_H

#include <QObject>

class AbstractPort : public QObject
{
    Q_OBJECT
public:
    explicit AbstractPort(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~AbstractPort() {}

    virtual bool open(const QString &portName) = 0;
    virtual void close() = 0;
    virtual void writeData(const QByteArray &data) = 0;

signals:
    void dataReceived(const QByteArray &data);  // 收到原始字节
    void errorOccurred(const QString &error);
};

#endif