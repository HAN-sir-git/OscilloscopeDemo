#ifndef OSCILLOSCOPEWIDGET_H
#define OSCILLOSCOPEWIDGET_H

#include <QWidget>
#include <QPixmap>
#include <QTimer>
#include <QVector>
#include <QColor>
#include "ringbuffer.h"

/**
 * @brief 工业级实时曲线控件（自包含黑盒，拿来即用）
 *
 * 用法：
 * @code
 *   auto *w = new OscilloscopeWidget(this);
 *   w->setChannelCount(2);
 *   w->setXAxis(10, "s");                           // X轴：10秒窗口
 *   w->setYAxis(0, -2, 2, "V");                    // CH1：±2V
 *   w->setYAxis(1, 0, 100, "°C");                  // CH2：0~100°C
 *   w->start();
 *
 *   // 从任意线程高速灌数据（无锁，线程安全）：
 *   w->pushData(0, 1.5f);
 *   w->pushData(1, 37.2f);
 *
 *   // 或对接真实设备：
 *   w->pushData(0, readTemperatureSensor());
 * @endcode
 */
class OscilloscopeWidget : public QWidget
{
    Q_OBJECT

public:
    static constexpr int MAX_CHANNELS = 4;

    explicit OscilloscopeWidget(QWidget *parent = nullptr);
    ~OscilloscopeWidget() override;

    // ======== 数据输入（线程安全，任意线程可调用）========

    /** 推入单点数据 */
    void pushData(int channel, float value);

    /** 批量推入数据 */
    void pushDataBlock(int channel, const float *data, int count);

    // ======== 坐标轴配置 ========

    /** X 轴（时间轴）：rangeSeconds=窗口总时长, unit=单位标签如"s"/"ms" */
    void setXAxis(float rangeSeconds, const QString &unit = "s");

    /** Y 轴：min=屏幕底部值, max=屏幕顶部值, unit=单位标签如"V"/"°C" */
    void setYAxis(int channel, float min, float max, const QString &unit = "");

    /** 采样率（点/秒），必须与 pushData 的实际速率一致，用于正确的时间-像素映射 */
    void setSampleRate(float samplesPerSecond);

    /** 水平时基（秒/格），由 setXAxis 自动计算，也可手动覆盖 */
    void setTimeBase(float secondsPerDiv);

    // ======== 通道配置 ========

    void setChannelCount(int count);
    int  channelCount() const { return m_channelCount; }
    void setChannelVisible(int channel, bool visible);
    bool isChannelVisible(int channel) const;
    void setChannelColor(int channel, const QColor &color);
    void setChannelName(int channel, const QString &name);

    // ======== 控制 ========

    void start();       // 启动渲染
    void stop();        // 停止渲染
    void clear();       // 清空所有历史数据
    bool isRunning() const { return m_running; }

    /** 设置渲染间隔（毫秒），范围 30~1000 */
    void setRenderInterval(int ms);

    float xAxisRange() const { return m_xRange; }
    int  bufferSize(int channel) const;    // 当前缓冲数据点数
    int  bufferCapacity() const;           // 每个通道缓冲区容量

signals:
    void fpsUpdated(float fps);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onRenderTick();

private:
    void rebuildGridCache();
    void updateLayout();

    struct Channel {
        QString name;
        QColor  color  = Qt::yellow;
        float   yMin   = -2;
        float   yMax   = 2;
        QString unit;
        bool    visible = true;
    };

    QVector<RingBuffer<float>*> m_buffers;
    QVector<Channel> m_channels;
    int m_channelCount = 0;

    float m_xRange       = 10.0f;     // X 轴窗口总时长
    float m_secondsPerDiv = 1.0f;
    float m_sampleRate    = 1000.0f;   // 默认 1kHz（用户应通过 setSampleRate 设置）
    QString m_xUnit      = "s";

    QTimer  m_renderTimer;
    QPixmap m_buffer;
    QPixmap m_gridCache;           // 网格背景缓存
    bool    m_running    = false;
    bool    m_firstFrame = true;

    int m_gridLeft, m_gridRight, m_gridTop, m_gridBottom, m_gridWidth, m_gridHeight;

    size_t m_lastWritePos[MAX_CHANNELS] = {};  // 上次读取到的写位置（增量渲染用）

    static constexpr int     HORZ_DIVS = 10, VERT_DIVS = 8;
    static constexpr int     MARGIN_L = 55, MARGIN_R = 20, MARGIN_T = 10, MARGIN_B = 25;
    static constexpr size_t  BUFFER_CAP = 1ULL << 20;  // 1M 点/通道
    static constexpr int     RENDER_MS  = 30;           // ~33 FPS
    static constexpr size_t  MAX_NEW_PER_FRAME = 200000; // 单帧最大新数据量
};

#endif
