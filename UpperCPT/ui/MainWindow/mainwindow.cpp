#include "MainWindow.h"
#include "ui_MainWindow.h"
#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    setWindowTitle("温度监控器 (MVP Demo)");
    ui->lcdTemp->display("--.-");

    // 初始状态
    ui->btnDisconnect->setEnabled(false);
    ui->statusBar->showMessage("未连接");
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setPresenter(DeviceManager *manager)
{
    m_presenter = manager;
    if (!m_presenter) return;

    connect(m_presenter, &DeviceManager::temperatureUpdated,
            this, &MainWindow::updateTemperatureDisplay);
    connect(m_presenter, &DeviceManager::deviceStatusChanged,
            this, &MainWindow::updateConnectionStatus);
    connect(m_presenter, &DeviceManager::errorMessage,
            this, &MainWindow::showErrorMessage);
}

void MainWindow::on_btnConnect_clicked()
{
    if (m_presenter) {
        m_presenter->connectDevice();
    }
}

void MainWindow::on_btnDisconnect_clicked()
{
    if (m_presenter) {
        m_presenter->disconnectDevice();
    }
}

void MainWindow::updateTemperatureDisplay(float temp)
{
    ui->lcdTemp->display(QString::number(temp, 'f', 1));
}

void MainWindow::updateConnectionStatus(bool connected)
{
    ui->btnConnect->setEnabled(!connected);
    ui->btnDisconnect->setEnabled(connected);
    ui->statusBar->showMessage(connected ? "已连接 (模拟数据)" : "未连接");
}

void MainWindow::showErrorMessage(const QString &msg)
{
    if (!msg.isEmpty()) {
        QMessageBox::warning(this, "错误", msg);
    }
}