# ESP32 摄像头监控系统

一套完整的 ESP32 多板协同监控方案，由摄像头板、控制板和 PC 端上位机三部分组成，实现摄像头图像采集、网络转发与温度/状态监控。

---

## 系统拓扑

```
┌──────────────┐   HTTP (192.168.4.2)   ┌──────────────────┐   串口/网络   ┌──────────────┐
│   esp-cam    │◄──────────────────────►│    esp-ctrl       │◄────────────►│  UpperCPT    │
│  摄像头板     │    拉取 JPEG 图片       │  控制板 (SoftAP)   │   串口通讯    │  PC 上位机    │
│  ESP32-S3    │    上报 /status.json    │  ESP32 网关       │   协议交互    │  Qt 6.9      │
│  OV2640      │    发送 UDP 日志        │  192.168.4.1      │              │  C++17       │
└──────────────┘                        └──────────────────┘              └──────────────┘
```

---

## 子项目说明

| 目录 | 名称 | 平台 | 功能 |
|------|------|------|------|
| `esp-cam/` | 摄像头板固件 | ESP32-S3 + OV2640 | HTTP 图片服务端，提供 JPEG 抓拍与流 |
| `esp-ctrl/` | 控制板固件 | ESP32 | SoftAP 网关，Web UI、日志收集、摄像头代理 |
| `UpperCPT/` | PC 端上位机 | Qt 6.9.1 (MinGW) | 温度监控 MVP Demo，串口协议交互 |

---

## esp-cam — 摄像头板

### 硬件信息

- **MCU**: ESP32-S3（需 PSRAM）
- **摄像头**: OV2640 并行接口（8-bit D0-D7）
- **XCLK**: 15 MHz（LEDC Timer 0 / Channel 0）

### GPIO 引脚映射

| 功能 | GPIO | 功能 | GPIO |
|------|------|------|------|
| XCLK | 15 | D0 | 11 |
| SIOD (SDA) | 4 | D1 | 9 |
| SIOC (SCL) | 5 | D2 | 8 |
| VSYNC | 6 | D3 | 10 |
| HREF | 7 | D4 | 12 |
| PCLK | 13 | D5 | 18 |
| PWDN | -1 (未用) | D6 | 17 |
| RESET | -1 (未用) | D7 | 16 |

### 摄像头配置

| 参数 | 默认值 | 回退值 |
|------|--------|--------|
| 像素格式 | JPEG | RGB565 |
| 分辨率 | VGA (640x480) | QVGA (320x240) |
| JPEG 质量 | 12 | — |
| 帧缓冲数 | 2 | 1 |
| 帧缓冲位置 | PSRAM | PSRAM |
| 抓帧模式 | GRAB_LATEST | GRAB_WHEN_EMPTY |

> 初始化失败（传感器不支持 JPEG）时自动回退到 QVGA RGB565 模式。

### 组件架构

```
esp-cam/
├── main/main.c                  # 入口：NVS → WiFi → Camera
├── components/
│   ├── camera/
│   │   ├── include/camera.h     # 摄像头 API + 引脚宏 + 配置宏
│   │   └── camera.c             # 初始化、抓帧、状态查询（含回退逻辑）
│   └── wifi/
│       ├── include/wifi.h       # wifi_start() 接口
│       └── wifi.c               # STA 模式连接控制板
├── docs/                        # 产品规格书 + 使用教程
│   ├── 1.esp32-cam产品规格书.pdf
│   ├── 2.使用教程/
│   │   ├── 01 图像回传/          # 固件 + 教程 PDF
│   │   ├── 02 人脸识别/          # ESP32-S3 人脸识别例程
│   │   ├── 03 颜色识别/          # ESP32-S3 颜色识别 + HSV 工具
│   │   └── 04 与其他主控通讯教程/  # Arduino 主从通讯
│   └── 2.摄像头ov2640_ds_1.8_.pdf
└── sdkconfig
```

### 构建命令

```bash
cd esp-cam
idf.py set-target esp32
idf.py build
idf.py -p COMx flash monitor
```

---

## esp-ctrl — 控制板

### 硬件信息

- **MCU**: ESP32
- **网络**: SoftAP 模式（SSID: `CTRL-BOARD`，密码: `12345678`）
- **网关 IP**: 192.168.4.1
- **DHCP 范围**: 192.168.4.3 ~ 192.168.4.100

### 分区表

| 分区 | 类型 | 大小 | 用途 |
|------|------|------|------|
| nvs | data | 24 KB | NVS 配置存储 |
| phy_init | data | 4 KB | PHY 校准数据 |
| factory | app | 3 MB | 固件应用 |
| spiffs | data | 4.9 MB | Web UI 静态资源 |

### 组件架构

```
esp-ctrl/
├── main/main.c                        # 入口启动链
├── components/
│   ├── app_config/
│   │   └── include/app_config.h       # 全局宏定义（IP、端口、超时、栈大小）
│   ├── ctrl_wifi/
│   │   ├── include/ctrl_wifi.h        # SoftAP 启动、站点计数
│   │   └── src/ctrl_wifi.c            # SoftAP + DHCP + 事件处理
│   ├── camera_client/
│   │   ├── include/camera_client.h    # 摄像头 HTTP 客户端（状态/抓拍/流代理）
│   │   └── src/camera_client.c        # 定时轮询摄像头板 + JPEG 透传
│   ├── web_server/
│   │   ├── include/web_server.h       # HTTP 服务器启动
│   │   └── src/web_server.c           # REST API + SPIFFS 静态文件
│   ├── log_receiver/
│   │   ├── include/log_receiver.h     # UDP 日志接收（条目结构、查询 API）
│   │   └── src/log_receiver.c         # UDP 3333 端口监听 + 环形缓冲
│   └── storage/
│       ├── include/storage.h          # SPIFFS 挂载 + 路径解析
│       └── src/storage.c              # SPIFFS 挂载到 /spiffs，Web 根目录 /spiffs/html
├── spiffs/                            # Web UI 资源目录（打包到 SPIFFS）
└── partitions.csv
```

### 启动流程

```
NVS Flash 初始化
  → camera_client_init()      初始化摄像头客户端状态
  → storage_mount_spiffs()    挂载 SPIFFS (/spiffs/html)
  → ctrl_wifi_start_softap()  启动 SoftAP (192.168.4.1)
  → camera_client_start()     启动后台摄像头状态轮询任务
  → log_receiver_start()      启动 UDP 日志监听任务
  → web_server_start()        启动 HTTP 服务器
  → 系统就绪
```

### 关键配置参数 (app_config.h)

| 参数 | 值 | 说明 |
|------|-----|------|
| `APP_CAMERA_IP` | 192.168.4.2 | 摄像头板固定 IP |
| `APP_CAMERA_STATUS_URL` | http://192.168.4.2/status.json | 状态接口 |
| `APP_CAMERA_CAPTURE_URL` | http://192.168.4.2/capture.jpg | 抓拍接口 |
| `APP_LOG_UDP_PORT` | 3333 | 日志 UDP 端口 |
| `APP_LOG_MAX_ENTRIES` | 64 | 最大日志条目数 |
| `APP_CAMERA_POLL_STACK_SIZE` | 8192 | 轮询任务栈大小 |
| `APP_HTTPD_STACK_SIZE` | 16384 | HTTPD 任务栈大小 |
| `APP_CAMERA_STATUS_POLL_MS` | 3000 | 状态轮询周期 (3s) |
| `APP_CAMERA_ONLINE_WINDOW_MS` | 15000 | 在线判定窗口 (15s) |
| `APP_HTTP_CLIENT_TIMEOUT_MS` | 5000 | HTTP 客户端超时 |

### 构建命令

```bash
cd esp-ctrl
idf.py set-target esp32
idf.py build
idf.py -p COMx flash monitor
```

---

## UpperCPT — PC 端 Qt 上位机

### 环境信息

- **Qt 版本**: 6.9.1
- **编译器**: MinGW 64-bit
- **C++ 标准**: C++17
- **Qt 模块**: widgets, core, gui, serialport, network

### MVP 架构

```
┌─────────────────────────────────────────────────────────────┐
│                    View (ui/)                                │
│  MainWindow ─ LCD 显示温度 / 连接状态 / 错误提示             │
│  Dialogs ─ ConfigDialog / AboutDialog (待实现)               │
│  Widgets ─ LedIndicator / CustomPlot (待实现)                │
└───────────────────────┬─────────────────────────────────────┘
                        │ signals/slots
┌───────────────────────▼─────────────────────────────────────┐
│                 Presenter (business/)                        │
│  DeviceManager ─ 连接管理 + 协议解析 (0xAA 0xBB + float)    │
│  DataProcessor ─ 数据处理 (待实现)                           │
└───────────────────────┬─────────────────────────────────────┘
                        │ signals/slots
┌───────────────────────▼─────────────────────────────────────┐
│               Model/Driver (communication/)                  │
│  AbstractPort ─ 抽象通信接口 (Strategy 模式)                 │
│  VirtualPort  ─ 模拟数据生成器 (每 2s 随机温度)              │
│  SerialPortWorker ─ 真实串口 (待实现)                        │
│  TcpWorker ─ TCP 网络 (待实现)                               │
└─────────────────────────────────────────────────────────────┘
```

### 通信协议

| 字段 | 长度 | 说明 |
|------|------|------|
| 帧头 | 2 bytes | `0xAA 0xBB` |
| 温度值 | 4 bytes | IEEE 754 float, little-endian |
| **总帧长** | **6 bytes** | — |

### 目录结构

```
UpperCPT/
├── UpperCPT.pro                 # qmake 工程文件
├── app/
│   ├── main.cpp                 # 入口：创建组件 + 依赖注入 + 事件循环
│   ├── Application.h/.cpp       # (空桩) 全局应用类
│   └── include/
├── business/
│   ├── DeviceManager.h/.cpp     # 核心 Presenter：协议解析 + 状态管理
│   └── DataProcessor.h/.cpp     # (空桩) 数据处理器
├── communication/
│   ├── AbstractPort.h           # 抽象通信接口
│   ├── VirtualPort.h/.cpp       # 模拟端口实现
│   ├── SerialPortWorker.h/.cpp  # (空桩) 串口
│   └── TcpWorker.h/.cpp         # (空桩) TCP
├── ui/
│   ├── MainWindow/
│   │   ├── mainwindow.h/.cpp    # 主窗口实现
│   │   └── mainwindow.ui        # Qt Designer 界面
│   ├── Dialogs/                 # (空桩) AboutDialog / ConfigDialog
│   ├── Widgets/                 # (空桩) LedIndicator / CustomPlot
│   └── ...
├── common/
│   └── GlobalDefine.h           # SensorData 结构体 + Q_DECLARE_METATYPE
├── deploy/                      # (空) 交叉编译/远程部署脚本
├── resources/                   # (空) images/ translations/
├── tests/                       # (空) 单元测试
├── third_party/                 # (空) 第三方库
└── README.md                    # 项目架构规范文档
```

### 实现进度

| 模块 | 状态 | 说明 |
|------|------|------|
| main.cpp | ✅ 已实现 | 入口 + 依赖注入 |
| DeviceManager | ✅ 已实现 | 协议解析 + 信号发射 |
| AbstractPort | ✅ 已实现 | 纯虚接口 |
| VirtualPort | ✅ 已实现 | 模拟温度数据生成 |
| MainWindow | ✅ 已实现 | LCD 显示 + 按钮状态 |
| mainwindow.ui | ✅ 已实现 | 300x200 界面布局 |
| GlobalDefine.h | ✅ 已实现 | SensorData 类型定义 |
| Application | ⬜ 空桩 | 全局应用管理 |
| DataProcessor | ⬜ 空桩 | 数据处理 |
| SerialPortWorker | ⬜ 空桩 | 真实串口通讯 |
| TcpWorker | ⬜ 空桩 | TCP 网络通讯 |
| LedIndicator | ⬜ 空桩 | LED 状态控件 |
| CustomPlot | ⬜ 空桩 | 温度曲线图 |
| AboutDialog | ⬜ 空桩 | 关于对话框 |
| ConfigDialog | ⬜ 空桩 | 配置对话框 |
| tests/ | ⬜ 空 | 单元测试 |
| deploy/ | ⬜ 空 | 部署脚本 |

### 构建命令

```bash
cd UpperCPT
# 使用 Qt Creator 打开 UpperCPT.pro 或执行：
qmake UpperCPT.pro
make
```

---

## 开发约定

### 通用规范

- 编码风格：4 空格缩进，`snake_case` 命名函数/变量，`UPPER_SNAKE_CASE` 宏
- 日志：ESP-IDF 项目使用 `ESP_LOGI/W/E`，禁止 `printf`
- 返回值：所有 ESP-IDF 函数必须检查 `esp_err_t`，致命路径使用 `ESP_ERROR_CHECK()`
- 禁止在 RTOS 任务中使用 `malloc`/`new`，优先静态分配或内存池
- ISRs 中只使用 `FromISR` 变体 API，最小化中断处理逻辑

### ESP-IDF 项目

- 代码修改后至少通过 `idf.py build`
- 涉及摄像头/WiFi/PSRAM 变更需 `idf.py flash monitor` 硬件验证
- 配置变更优先编辑 `sdkconfig.defaults`，避免提交本地 `sdkconfig` 噪声

### Qt 上位机项目

- UI 层（`ui/`）禁止包含业务逻辑
- 通信 I/O 必须在子线程运行（`moveToThread`）
- 协议变更需同时更新本文件协议表

### 提交规范

- 简洁祈使句式 commit message，如 `camera: fix frame buffer release`
- 单次提交只包含一个逻辑变更
- PR 需说明目标板、配置变更、验证方式
- 涉及运行时行为变更需附带串口日志或截图

---

## 故障排查

| 问题 | 可能原因 | 解决方案 |
|------|----------|----------|
| Camera init 返回 `ESP_ERR_NOT_SUPPORTED` | 传感器不支持硬件 JPEG | 固件自动回退到 QVGA RGB565 |
| NVS 初始化失败 | 分区数据损坏 | 自动擦除并重新初始化（已在代码中处理） |
| 上位机无法连接 | 串口未选择 / 波特率不匹配 | 检查 COM 端口号和波特率配置 |
| 温度显示异常 | 协议帧不对齐 | 检查帧头 0xAA 0xBB 是否匹配，确认 little-endian |
| Web UI 无法加载 | SPIFFS 未烧录 | 执行 `idf.py spiffs` 烧录 Web 资源到 spiffs 分区 |
| 摄像头板状态显示离线 | SoftAP 未连接 / 超时 | 确认摄像头板已连接 WiFi 且 IP 为 192.168.4.2 |
