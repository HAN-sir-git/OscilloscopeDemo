#ifndef DEMOGENERATOR_H
#define DEMOGENERATOR_H

#include <QThread>
#include <QAtomicInteger>
#include "oscilloscopewidget.h"
#include "waveformgenerator.h"

/**
 * @brief Demo 数据发生器（可被真实设备完全替换）
 *
 * 在独立线程中生成波形并通过 pushData() 灌入 OscilloscopeWidget。
 * 真实设备只需参考此模式，把 generateNext() 换成硬件读取即可。
 */
class DemoGenerator : public QThread
{
    Q_OBJECT
public:
    struct Config {
        WaveformType type   = WaveformType::Sine;
        float frequency     = 1000.0f;
        float amplitude     = 2.0f;
        float offset        = 0.0f;
        float noiseLevel    = 0.05f;
    };

    /**
     * @param widget 目标示波器控件
     * @param parent QObject 父对象
     */
    explicit DemoGenerator(OscilloscopeWidget *widget, QObject *parent = nullptr);
    ~DemoGenerator() override;

    void setChannelConfig(int ch, const Config &cfg);
    void setSampleRate(float sps);
    void stopGen();
    void startGen();

signals:
    void started();
    void stopped();

private:
    void run() override;

    OscilloscopeWidget *m_widget;
    WaveformGenerator   m_gens[OscilloscopeWidget::MAX_CHANNELS];
    Config              m_configs[OscilloscopeWidget::MAX_CHANNELS];
    float               m_sampleRate = 100000.0f;
    QAtomicInteger<bool> m_running;
};

#endif
