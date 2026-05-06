# Qt 嵌入式上位机项目结构说明

本文档定义了基于 Qt Widgets 的嵌入式上位机项目的标准目录结构与设计规范，旨在实现界面与业务逻辑的彻底分离，提高代码的可维护性与可移植性。

## 1. 推荐的目录结构

```c++
/****
----------------------------------------------------------------------------------------
ProjectName/
├── [ProjectName.pro](https://projectname.pro/) # 主工程文件
├── app/ # 主应用程序入口
│ ├── main.cpp
│ └── Application.h/.cpp # 全局应用类（管理启动、清理、崩溃日志）
├── ui/ # 界面层 (View)
│ ├── MainWindow/
│ │ ├── MainWindow.h/.cpp
│ │ └── MainWindow.ui # 可选，如果手写UI则无此文件
│ ├── Dialogs/ # 各类弹窗
│ │ ├── ConfigDialog.h/.cpp/.ui
│ │ └── AboutDialog.h/.cpp/.ui
│ └── Widgets/ # 自定义可复用控件（如仪表盘、曲线图）
│ ├── LedIndicator.h/.cpp
│ └── CustomPlot.h/.cpp
├── business/ # 业务逻辑层 (Presenter/Controller)
│ ├── DeviceManager.h/.cpp # 设备状态机、业务调度
│ ├── DataProcessor.h/.cpp # 数据解析、协议封装
│ └── AlarmHandler.h/.cpp # 告警判断逻辑
├── communication/ # 通信层 (Model/Driver)
│ ├── AbstractPort.h # 抽象接口（便于模拟调试）
│ ├── SerialPortWorker.h/.cpp # 串口实现（QSerialPort）
│ ├── TcpWorker.h/.cpp # 网络实现
│ └── VirtualPort.h/.cpp # 虚拟端口（用于PC端模拟调试）
├── common/ # 公共基础库
│ ├── Singleton.h # 单例模板
│ ├── Logger.h/.cpp # 日志系统（带文件输出、等级控制）
│ ├── ConfigHelper.h/.cpp # INI/JSON 配置读写
│ └── GlobalDefine.h # 全局枚举、类型定义
├── resources/ # 资源文件
│ ├── images/
│ ├── styles.qss # 全局样式表（嵌入式常需深色主题抗反光）
│ └── translations/ # 国际化（.ts/.qm）
├── third_party/ # 第三方库（如qcustomplot、串口调试助手源码）
│ └── qcustomplot/
├── deploy/ # 嵌入式部署相关脚本
│ ├── cross-build.sh # 交叉编译脚本
│ ├── target/ # 目标板运行所需文件（字体、配置文件）
│ └── run.sh # 远程启动脚本
└── tests/ # 单元测试（可选）
└── test_protocol.cpp
----------------------------------------------------------------------------------------
****/
```



## 2. 核心设计模式（嵌入式上位机特化）

本项目采用 **Model-View-Presenter (MVP)** 变体模式，各层职责如下：

- **View (界面层 `ui/`)**
  - 纯界面显示，不包含任何业务逻辑。
  - 信号槽中仅调用 Presenter 层的方法。
  - 接收 Presenter 的数据更新指令并刷新界面。

- **Presenter (业务逻辑层 `business/`)**
  - 接收 View 的交互指令，调用 Communication 层发送数据。
  - 接收 Communication 层上报的原始数据，进行协议解析与逻辑处理后更新 View。
  - 维护设备状态机与核心业务调度。

- **Model (通信层 `communication/`)**
  - 纯粹的硬件 I/O 线程封装。
  - 只负责字节流的收发，不解析数据含义。

### 2.1 通信线程独立（必须）

嵌入式设备串口/网络数据收发必须在**子线程**中进行，否则界面会卡死。

**实现方式：**

`SerialPortWorker` 继承 `QObject`，内部持有 `QSerialPort` 实例，使用 `moveToThread` 将其放入单独的 `QThread` 中运行。



## 3. .pro 工程文件管理技巧

嵌入式开发通常需要区分 PC 调试版与 ARM 交叉编译版。建议在 `.pro` 文件中使用条件编译宏：

```qmake
# ProjectName.pro
QT += core gui widgets serialport network

# 根据编译目标架构切换
contains(QT_ARCH, arm) | contains(QT_ARCH, arm64) {
    message("Building for Embedded Linux (ARM)")
    DEFINES += EMBEDDED_LINUX
    target.path = /opt/MyApp/bin
    INSTALLS += target
    # 可在此处链接特定的交叉编译库路径
} else {
    message("Building for PC Debug")
    DEFINES += PC_DEBUG
    # PC调试时启用虚拟串口模拟器
    SOURCES += communication/VirtualPort.cpp
}
```

## 4. 代码示例：界面与逻辑分离

### 4.1 **MainWindow.h (View)**

```c++
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    void setPresenter(DeviceManager *manager); // 依赖注入逻辑层

public slots:
    void updateTemperatureDisplay(float temp);

private slots:
    void on_btnConnect_clicked();

private:
    Ui::MainWindow *ui;       // 若使用.ui文件；手写UI则为控件指针
    DeviceManager *m_presenter;
};
```

### 4.2 **DeviceManager.h (Presenter)**

```c++
class DeviceManager : public QObject {
    Q_OBJECT
public:
    explicit DeviceManager(QObject *parent = nullptr);
    void initConnection(AbstractPort *port);

public slots:
    void connectDevice(const QString &portName);
    void sendCommand(int cmdId);

signals:
    void temperatureUpdated(float temp); // 用于通知View更新

private slots:
    void onRawDataReceived(const QByteArray &data); // 解析硬件协议
};
```

## 5. 嵌入式特别注意事项

### 5.1 字体与缩放

```c++
// 嵌入式屏幕分辨率可能非标准（如 800x480）。在 main.cpp 中强制设置环境变量与默认字体：
QApplication a(argc, argv);
QFont defaultFont("WenQuanYi Micro Hei", 10); // 使用矢量字体防止锯齿
a.setFont(defaultFont);
```

### 5.2 开机自启动与崩溃守护

建议项目包含一个简单的 Watchdog 守护脚本（存放于 `deploy/` 目录下），用于监控上位机进程存活状态并在异常退出后自动重启。

### 5.3 配置文件路径

避免硬编码文件路径，使用 `QStandardPaths::AppConfigLocation` 获取可写配置目录，以适配嵌入式文件系统的只读分区限制。

## 总结

对于嵌入式 Qt Widgets 上位机开发，**强制分离 UI 与硬件逻辑**是保障项目长期健康演进的核心原则。遵循上述目录结构，当需要更换硬件接口（例如从串口切换为 CAN 总线）时，仅需修改 `communication/` 目录下的类，上层 `business/` 与 `ui/` 可完全保持稳定。
