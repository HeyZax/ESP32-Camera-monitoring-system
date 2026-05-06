#include <QApplication>
#include "MainWindow.h"
#include "DeviceManager.h"
#include "VirtualPort.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 注册自定义类型（允许信号槽传SensorData，此处虽未用但保留）
    qRegisterMetaType<SensorData>();

    // 1. 创建通信层（Model/Driver）
    VirtualPort virtualPort;

    // 2. 创建业务层（Presenter）
    DeviceManager manager;
    manager.setPort(&virtualPort);

    // 3. 创建界面层（View）
    MainWindow w;
    w.setPresenter(&manager);
    w.show();

    // 4. 启动（如需自动连接可在此调用 manager.connectDevice() ）

    return a.exec();
}