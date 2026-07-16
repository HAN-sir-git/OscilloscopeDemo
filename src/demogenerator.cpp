#include "demogenerator.h"
#include <QElapsedTimer>

DemoGenerator::DemoGenerator(OscilloscopeWidget *widget, QObject *parent)
    : QThread(parent), m_widget(widget)
{
    m_running.storeRelease(false);

    // CH1: 1kHz 正弦 2V
    m_configs[0].type = WaveformType::Sine;
    m_configs[0].frequency = 1000.0f;
    m_configs[0].amplitude = 2.0f;
    m_configs[0].noiseLevel = 0.05f;

    // CH2: 500Hz 方波 1.5V
    m_configs[1].type = WaveformType::Square;
    m_configs[1].frequency = 500.0f;
    m_configs[1].amplitude = 1.5f;
    m_configs[1].noiseLevel = 0.02f;
}

DemoGenerator::~DemoGenerator()
{
    stopGen();
    wait(2000);
}

void DemoGenerator::setChannelConfig(int ch, const Config &cfg)
{
    if (ch < 0 || ch >= OscilloscopeWidget::MAX_CHANNELS) return;
    m_configs[ch] = cfg;
    m_gens[ch].configure(cfg.type, cfg.frequency, cfg.amplitude,
                         cfg.offset, cfg.noiseLevel, m_sampleRate);
}

void DemoGenerator::setSampleRate(float sps)
{
    m_sampleRate = qMax(1.0f, sps);
    for (int c = 0; c < OscilloscopeWidget::MAX_CHANNELS; ++c) {
        m_gens[c].configure(m_configs[c].type, m_configs[c].frequency,
                            m_configs[c].amplitude, m_configs[c].offset,
                            m_configs[c].noiseLevel, m_sampleRate);
    }
}

void DemoGenerator::stopGen()
{
    m_running.storeRelease(false);
    emit stopped();
}

void DemoGenerator::startGen()
{
    if (m_running.loadAcquire()) return;
    for (int c = 0; c < OscilloscopeWidget::MAX_CHANNELS; ++c) {
        m_gens[c].configure(m_configs[c].type, m_configs[c].frequency,
                            m_configs[c].amplitude, m_configs[c].offset,
                            m_configs[c].noiseLevel, m_sampleRate);
    }
    m_running.storeRelease(true);
    QThread::start();
    emit started();
}

void DemoGenerator::run()
{
    qint64 intervalNs = static_cast<qint64>(1.0e9 / m_sampleRate);
    QElapsedTimer timer;
    timer.start();
    qint64 next = intervalNs;

    int channels = m_widget->channelCount();

    while (m_running.loadAcquire()) {
        qint64 now = timer.nsecsElapsed();
        if (now >= next) {
            // 直接 pushData —— 无锁，高速
            for (int c = 0; c < channels; ++c)
                m_widget->pushData(c, m_gens[c].generateNext());

            next += intervalNs;
            if (now - next > intervalNs / 2)
                next = now + intervalNs;
        }
        // 自适应休眠
        qint64 remain = next - timer.nsecsElapsed();
        if (remain > 50000)
            usleep(static_cast<useconds_t>((remain - 30000) / 1000));
    }
}
