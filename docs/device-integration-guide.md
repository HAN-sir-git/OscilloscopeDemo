# 对接实际设备数据指南

## 核心原理

整个示波器的流水线中，**只有数据入口需要改**：

```
[你的设备] ──> AcquisitionThread::run() ──> RingBuffer ──> OscilloscopeWidget ──> 屏幕
                   ↑
              只改这里的读取代码
```

RingBuffer、降采样、双缓冲、滚动刷新全部复用，**零改动**。

## 通用对接模板

在 `src/acquisitionthread.cpp` 的 `run()` 循环中，找到这两行：

```cpp
m_bufferCH1.push(m_genCH1.generateNext());  // ← 替换为真实数据
m_bufferCH2.push(m_genCH2.generateNext());  // ← 替换为真实数据
```

换成你的设备读取代码即可。下面按常见接口分别说明。

---

## 场景一：串口设备（最常见）

适用于：RS232/RS485 温度传感器、PLC、Arduino、STM32 等。

```cpp
#include <QSerialPort>

void AcquisitionThread::run()
{
    // 打开串口
    QSerialPort serial;
    serial.setPortName("COM3");           // Windows
    // serial.setPortName("/dev/ttyUSB0"); // Linux
    serial.setBaudRate(QSerialPort::Baud115200);
    serial.setDataBits(QSerialPort::Data8);
    serial.setParity(QSerialPort::NoParity);
    serial.setStopBits(QSerialPort::OneStop);
    if (!serial.open(QIODevice::ReadOnly)) {
        emit errorOccurred("串口打开失败");
        return;
    }

    while (m_running.loadAcquire()) {
        if (serial.waitForReadyRead(10)) {      // 最多等 10ms
            QByteArray data = serial.readAll();
            // 解析你的设备协议，例如:
            // "T:25.6\r\n" → 温度 25.6°C
            float temperature = parseTemperature(data);
            m_bufferCH1.push(temperature);
        }
    }
}
```

---

## 场景二：网络设备（TCP）

适用于：以太网温湿度传感器、WiFi 模块（ESP8266/ESP32）、Modbus TCP 网关。

```cpp
#include <QTcpSocket>

void AcquisitionThread::run()
{
    QTcpSocket socket;
    socket.connectToHost("192.168.1.100", 502);  // 设备 IP 和端口
    if (!socket.waitForConnected(3000)) {
        emit errorOccurred("TCP 连接失败");
        return;
    }

    while (m_running.loadAcquire()) {
        if (socket.waitForReadyRead(100)) {
            QByteArray data = socket.readAll();
            float value = parseYourProtocol(data);
            m_bufferCH1.push(value);
        }
    }
}
```

---

## 场景三：Modbus RTU（工业标准）

适用于：PLC、工业温控仪表、电力仪表。

```cpp
// .pro 文件添加: LIBS += -lmodbus   (libmodbus)
#include <modbus/modbus.h>

void AcquisitionThread::run()
{
    modbus_t *ctx = modbus_new_rtu("COM3", 115200, 'N', 8, 1);
    if (!ctx) return;

    while (m_running.loadAcquire()) {
        uint16_t reg[2];
        // 读取保持寄存器 地址0x0000, 2个寄存器（32位浮点）
        int rc = modbus_read_registers(ctx, 0x0000, 2, reg);
        if (rc == 2) {
            float temp = modbus_get_float(reg);   // 大端 IEEE754
            m_bufferCH1.push(temp);
        }
        QThread::msleep(100);  // Modbus 轮询间隔
    }
    modbus_close(ctx);
    modbus_free(ctx);
}
```

---

## 场景四：使用 Qt 定时器轮询（低速设备）

适用于：USB HID、DLL/SDK 封装的设备、主动读取型传感器。

不用 QThread 的 `run()`，而是在主线程用 `QTimer` 轮询（适合 ≤100Hz 的低速设备）：

```cpp
// AcquisitionThread 中的替代方案
class DevicePoller : public QObject
{
    Q_OBJECT
public:
    DevicePoller(RingBuffer<float> *buf) : m_buf(buf)
    {
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, &DevicePoller::poll);
        m_timer->start(100); // 每100ms读取一次（10Hz）
    }

private slots:
    void poll()
    {
        float value = yourDeviceReadFunction();  // SDK/API 读取
        m_buf->push(value);
    }

private:
    QTimer *m_timer;
    RingBuffer<float> *m_buf;
};
```

---

## 自定义解析函数示例

```cpp
/**
 * @brief 解析常见的 ASCII 温度协议
 * @param raw 原始字节流
 * @return 温度值(°C)，解析失败返回 NaN
 *
 * 支持的格式：
 *   "T:+25.6\r\n"
 *   "25.6\n"
 *   "$TEMP,25.6*CS\r\n"  (NMEA 风格)
 */
float parseTemperature(const QByteArray &raw)
{
    QString str = QString::fromUtf8(raw).trimmed();

    // 方式1：正则提取浮点数
    static QRegularExpression re(R"(([-+]?\d+\.?\d*))");
    QRegularExpressionMatch m = re.match(str);
    if (m.hasMatch()) {
        return m.captured(1).toFloat();
    }

    // 方式2：已知固定格式 "T:值"
    if (str.startsWith("T:")) {
        return str.mid(2).toFloat();
    }

    return qQNaN();
}

/**
 * @brief 解析 Modbus 双寄存器为 float（大端 ABCD 序）
 */
float modbusToFloat(uint16_t regHi, uint16_t regLo)
{
    uint32_t raw = (static_cast<uint32_t>(regHi) << 16) | regLo;
    float result;
    memcpy(&result, &raw, sizeof(float));
    return result;
}
```

---

## 适配现有控制面板

如果温度是单通道，建议：

1. **隐藏 CH2**：`m_checkCH2->setChecked(false)` 或移除 CH2 控件组
2. **调整 Y 轴标签**：在 OscilloscopeWidget 中把单位从 "V" 改成 "°C"
3. **修改默认量程**：如 `setYRange(0, 100)` 显示 0~100°C

```cpp
// mainwindow.cpp 中修改标签
// OscilloscopeWidget 的 drawGridBackground() 中：
QString label = QString::number(voltage, 'f', 1) + "°C";  // 原来是 "V"
```

---

## 关键原则

| 原则 | 说明 |
|------|------|
| **只改 run()** | 数据入口之外的所有代码零改动 |
| **保持采样率合理** | 温度变化慢，10~100Hz 足够；高速采样用原始架构 |
| **异常处理** | 设备断线时 set 特殊值（NaN）或跳过，不要崩溃 |
| **线程安全** | RingBuffer 是无锁的，设备线程直接 push 即可 |
