# OscilloscopeDemo — 工业级实时曲线控件

基于 Qt5/Qt6 的自包含黑盒控件。**只需 `pushData()` 灌数据 + 设置坐标轴**，其余（环形缓冲、Min-Max降采样、双缓冲、无锁线程、局部滚动刷新）全部封装。

## 最简用法

```cpp
auto *w = new OscilloscopeWidget(this);
w->setChannelCount(2);
w->setXAxis(10.0f, "s");                     // X轴：10 秒窗口
w->setYAxis(0, -2.0f, 2.0f, "V");           // CH1：±2V
w->setYAxis(1, 0.0f, 100.0f, "°C");         // CH2：0~100°C
w->start();

// 从任意线程高速灌数据：
w->pushData(0, readVoltageSensor());
w->pushData(1, readTemperatureSensor());
```

## 项目结构

```
OscilloscopeDemo/
├── OscilloscopeDemo.pro
│
├── include/                       # 头文件
│   ├── ringbuffer.h               # 无锁环形缓冲区（QAtomicInteger）
│   ├── waveformgenerator.h        # 波形生成器（Demo用，可替换）
│   ├── oscilloscopewidget.h       # [核心] 示波器控件（自包含黑盒）
│   ├── demogenerator.h            # Demo数据源（QThread → pushData）
│   └── mainwindow.h               # 主窗口 + 控制面板
│
├── src/                           # 源文件
│   ├── main.cpp                   # 入口 + 暗色主题
│   ├── waveformgenerator.cpp
│   ├── oscilloscopewidget.cpp
│   ├── demogenerator.cpp
│   └── mainwindow.cpp
│
├── docs/                          # 文档
│   ├── oscilloscope-qt-industrial-real-time-curve.md   # 理论知识
│   └── device-integration-guide.md                     # 设备对接指南
│
├── build/                         # 构建中间产物
├── README.md
└── .gitignore
```

## 架构图

```
  ┌───────────────────────────────────────┐
  │        外部数据源（任意线程）           │
  │  硬件ADC / 串口传感器 / TCP / CAN ... │
  └──────────────┬────────────────────────┘
                 │ pushData(ch, val)           ← 唯一的对外接口
                 ▼
  ┌─────────────────────────────────────────┐
  │        OscilloscopeWidget (黑盒)         │
  │                                          │
  │  ┌──────────────────────────────────┐   │
  │  │ RingBuffer<float>[4]             │   │  ← 内置无锁缓冲
  │  │ (1M 点/通道, QAtomicInteger)     │   │
  │  └──────────┬───────────────────────┘   │
  │             │ QTimer 30ms                 │
  │             ▼                             │
  │  ┌──────────────────────────────────┐   │
  │  │ Min-Max 降采样 (1M → ~1920列)    │   │
  │  │ scroll() + clipRect + 局部刷新    │   │
  │  │ QPixmap 双缓冲 + m_gridCache      │   │
  │  └──────────┬───────────────────────┘   │
  │             │ paintEvent                 │
  └─────────────┼───────────────────────────┘
                ▼
         ┌──────────────┐
         │   屏幕显示    │  暗色主题, 10×8 网格, 坐标轴标签
         │  CH1 黄色 ❬  │  1~4 通道, 33 FPS
         │  CH2 青色 ❬  │  支持任意物理单位
         └──────────────┘
```

## OscilloscopeWidget API

```cpp
// ===== 数据输入（线程安全，任意线程可调用）=====
void pushData(int channel, float value);
void pushDataBlock(int channel, const float *data, int count);

// ===== 坐标轴配置 =====
void setXAxis(float rangeSeconds, const QString &unit = "s");
void setYAxis(int channel, float min, float max, const QString &unit = "");

// ===== 通道配置 =====
void setChannelCount(int count);        // 1~4
void setChannelVisible(int ch, bool v);
void setChannelColor(int ch, const QColor &color);

// ===== 控制 =====
void start();
void stop();
void clear();
```

## 核心栈

| 层级 | 技术 | 说明 |
|------|------|------|
| **输入** | `pushData()` 无锁 `QAtomicInteger` | 任意线程直接写入 RingBuffer，零等待 |
| **缓冲** | `RingBuffer<T>` 容量 2^20 | 内存固定 ~4MB/通道，位运算索引 |
| **算法** | Min-Max 降采样 | 每像素列取极值，100万点 → 3840 线段（260×减少） |
| **渲染** | `QPixmap` 双缓冲 + `m_gridCache` | 网格零重绘，scroll+clipRect 局部刷新 |
| **显示** | `paintEvent` → `drawPixmap` | 仅贴脏区到屏幕，~33FPS |

## 如何对接真实设备

只需把 DemoGenerator 替换为你的数据源，核心模式不变：

```cpp
// 你的设备读取线程
void DeviceThread::run() {
    while (running) {
        float temp = readTemperatureFromSerialPort();
        m_oscWidget->pushData(0, temp);       // 灌进去即可
        QThread::usleep(100);                  // 10Hz 采样
    }
}
```

详细指南见 [docs/device-integration-guide.md](docs/device-integration-guide.md)。

## 编译与运行

```bash
qmake OscilloscopeDemo.pro
mingw32-make        # or make on Linux/macOS
./OscilloscopeDemo.exe
```

**依赖**：Qt5/Qt6 (Core, Gui, Widgets)，C++17

## 性能指标

| 指标 | 数值 |
|------|------|
| 采样率 | 100 kHz（可配置） |
| 缓冲区 | 1,048,576 点/通道 (~4MB) |
| 通道数 | 1~4（可配置） |
| UI 刷新 | ~33 FPS（30ms） |
| 绘制图元 | ~3,840 线段（降采样后） |
| 内存 | 运行期间恒定，无泄漏 |
