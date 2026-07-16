#include "tempsimulator.h"
#include <QElapsedTimer>
#include <QtMath>
#include <cstdlib>
#include <ctime>

TempSimulator::TempSimulator(OscilloscopeWidget *widget, QObject *parent)
    : QThread(parent), m_widget(widget)
{
    m_running.storeRelease(false);
    srand(static_cast<unsigned>(time(nullptr)));
}

TempSimulator::~TempSimulator()
{
    stop();
    wait(2000);
}

void TempSimulator::setBaseTemperature(float celsius) { m_baseTemp = celsius; }
void TempSimulator::setNoiseLevel(float noise)         { m_noise = noise; }
void TempSimulator::setIntervalMs(int ms)              { m_intervalMs = qMax(10, ms); }

void TempSimulator::stop()
{
    m_running.storeRelease(false);
    emit stopped();
}

void TempSimulator::start()
{
    if (m_running.loadAcquire()) return;
    m_running.storeRelease(true);
    QThread::start();
    emit started();
}

void TempSimulator::run()
{
    // 用运行时间模拟自然温度变化：缓慢漂移 + 随机波动
    QElapsedTimer timer;
    timer.start();
    float phase = 0.0f;

    while (m_running.loadAcquire()) {
        // 每100ms推进一次
        usleep(static_cast<useconds_t>(m_intervalMs * 1000));

        float elapsed = timer.elapsed() / 1000.0f;  // 秒

        // 模拟缓慢温度变化：
        //   - 正弦漂移：周期 120 秒，幅度 ±1°C（模拟环境微小波动）
        //   - 随机噪声：±0.3°C（模拟传感器精度限制）
        float drift  = sinf(elapsed * 2.0f * M_PI / 120.0f) * 1.0f;
        float noise  = (rand() % 100 - 50) / 50.0f * m_noise;
        float value  = m_baseTemp + drift + noise;

        m_widget->pushData(0, value);
    }
}
