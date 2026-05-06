#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "business/DeviceManager.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void setPresenter(DeviceManager *manager);

private slots:
    void on_btnConnect_clicked();
    void on_btnDisconnect_clicked();
    void updateTemperatureDisplay(float temp);
    void updateConnectionStatus(bool connected);
    void showErrorMessage(const QString &msg);

private:
    Ui::MainWindow *ui;
    DeviceManager *m_presenter = nullptr;
};

#endif // MAINWINDOW_H