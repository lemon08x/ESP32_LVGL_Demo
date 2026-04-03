# ESP32 LVGL Dashboard

基于 ESP32 + 2.4 寸 ST7789V 屏幕 + 旋转编码器的 LVGL v9 仪表盘项目。

## 功能

- **仪表盘主页** — NTP 时钟、WiFi 状态、系统信息（内存、运行时间）
- **WiFi 管理** — 扫描、连接、查看连接状态
- **BLE 扫描** — 扫描附近蓝牙设备（需启用）
- **系统信息** — 查看堆内存、运行时间等
- **设置页面** — 屏幕亮度调节等

## 硬件

| 组件 | 型号/规格 |
|------|----------|
| 主控 | ESP32 (ESP32-WROOM-32) |
| 屏幕 | 2.4" ST7789V, 240x320, SPI |
| 输入 | 旋转编码器 (EC11) + 2 个按钮 |

### 接线

| ESP32 引脚 | 功能 |
|-----------|------|
| GPIO 18 | TFT SCLK |
| GPIO 23 | TFT MOSI |
| GPIO 19 | TFT MISO |
| GPIO 14 | TFT CS |
| GPIO 27 | TFT DC |
| GPIO 33 | TFT RST |
| GPIO 32 | TFT BL (背光) |
| GPIO 36 | 编码器 A 相 |
| GPIO 34 | 编码器 B 相 |
| GPIO 39 | 编码器按钮 (返回) |
| GPIO 35 | 按钮 S1 (确认) |

## 项目结构

```
ESP32/
├── ESP32_LVGL_Demo/          # Arduino IDE 版本 (单文件)
│   ├── ESP32_LVGL_Demo.ino
│   ├── User_Setup.h           # TFT_eSPI 引脚配置
│   └── lv_conf.h
│
├── ESP32_LVGL_Demo_PIO/      # PlatformIO 版本 (模块化)
│   ├── platformio.ini
│   ├── partitions.csv
│   ├── lv_conf.h
│   ├── lib/TFT_eSPI/          # 本地 TFT_eSPI 库
│   └── src/
│       ├── main.cpp
│       ├── app_state.h
│       ├── hw/                # 硬件抽象层
│       │   ├── display.cpp/h
│       │   ├── encoder.cpp/h
│       │   └── touch.cpp/h
│       ├── pages/             # 各功能页面
│       │   ├── dashboard.cpp/h
│       │   ├── wifi.cpp/h
│       │   ├── ble.cpp/h
│       │   ├── system.cpp/h
│       │   └── settings.cpp/h
│       └── ui/                # UI 通用组件
│           ├── common.cpp/h
│           └── navigator.cpp/h
│
└── lvgl_pg/                   # LVGL 页面示例
```

## 两个版本的区别

- **Arduino IDE 版** (`ESP32_LVGL_Demo/`) — 单 `.ino` 文件，适合快速上手
- **PlatformIO 版** (`ESP32_LVGL_Demo_PIO/`) — 模块化架构，代码分层清晰，推荐开发使用

## 开发环境

### Arduino IDE

1. 安装 [Arduino ESP32 支持](https://docs.espressif.com/projects/arduino-esp32/)
2. 安装库：`TFT_eSPI`、`LVGL (v9)`
3. 将 `User_Setup.h` 复制到 `TFT_eSPI` 库目录
4. 打开 `ESP32_LVGL_Demo.ino` 编译上传

### PlatformIO

1. 安装 [PlatformIO](https://platformio.org/)
2. 克隆仓库后进入 `ESP32_LVGL_Demo_PIO/`
3. 执行 `pio run -t upload` 编译上传

## 依赖

- [LVGL](https://lvgl.io/) v9.5+
- [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) (本地定制版)
- ESP32 Arduino Core

## 许可证

MIT License
