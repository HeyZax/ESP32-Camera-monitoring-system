#ifndef MAIN_H
#define MAIN_H

#include <QWidget>
#include "QSerialPort"
#include "QSerialPortInfo"

QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class Widget : public QWidget
{
    Q_OBJECT

public:
    explicit Widget(QWidget *parent = nullptr);
    ~Widget() override;

private:
    Ui::Widget *ui;
    QSerialPort *serialport;
};
#endif // MAIN_H
