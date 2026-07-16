#ifndef TEMPSIMULATOR_H
#define TEMPSIMULATOR_H

#include <QThread>
#include <QAtomicInteger>
#include "oscilloscopewidget.h"

/**
 * @brief 温度模拟器 —— 模拟缓慢变化的温度数据
 *
 * 产生带自然波动的温度曲线，模拟真实传感器行为：
 * - 基线温度 + 昼夜漂移 + 小幅随机噪声
 * - 默认 10Hz，适合温度这种缓慢信号
 *
 * 真实设备只需参考此模式，把 generateValue() 换成传感器读取即可。
 */
class TempSimulator : public QThread
{
    Q_OBJECT
public:
    explicit TempSimulator(OscilloscopeWidget *widget, QObject *parent = nullptr);
    ~TempSimulator() override;

    /** 设置基线温度 */
    void setBaseTemperature(float celsius);
    /** 设置噪声幅度（±值） */
    void setNoiseLevel(float noise);
    /** 设置采样间隔（毫秒） */
    void setIntervalMs(int ms);

    void stop();
    void start();

signals:
    void started();
    void stopped();

private:
    void run() override;

    OscilloscopeWidget *m_widget;
    float   m_baseTemp  = 25.0f;
    float   m_noise     = 0.3f;
    int     m_intervalMs = 100;        // 默认 100ms = 10Hz
    QAtomicInteger<bool> m_running;
};

#endif
