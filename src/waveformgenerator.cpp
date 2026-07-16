#include "waveformgenerator.h"
#include <QtMath>
#include <QDateTime>
#include <cstdlib>

static bool randSeeded = false;

WaveformGenerator::WaveformGenerator()
    : m_type(WaveformType::Sine)
    , m_frequency(1000.0f)
    , m_amplitude(1.0f)
    , m_offset(0.0f)
    , m_noiseLevel(0.0f)
    , m_sampleRate(100000.0f)
    , m_phase(0.0f)
    , m_phaseIncrement(0.0f)
{
    if (!randSeeded) {
        qsrand(static_cast<uint>(QDateTime::currentMSecsSinceEpoch()));
        randSeeded = true;
    }
    m_phaseIncrement = m_frequency / m_sampleRate;
}

void WaveformGenerator::configure(WaveformType type, float frequency, float amplitude,
                                  float offset, float noiseLevel, float sampleRate)
{
    m_type = type;
    m_frequency = frequency;
    m_amplitude = amplitude;
    m_offset = offset;
    m_noiseLevel = noiseLevel;
    m_sampleRate = sampleRate;
    m_phaseIncrement = m_frequency / m_sampleRate;
    if (m_phase >= 1.0f) {
        m_phase = fmodf(m_phase, 1.0f);
    }
}

float WaveformGenerator::generateNext()
{
    float value = 0.0f;
    float t = m_phase; // [0, 1) 归一化相位

    switch (m_type) {
    case WaveformType::Sine:
        value = sinf(2.0f * static_cast<float>(M_PI) * t);
        break;

    case WaveformType::Square:
        // 占空比 50% 方波
        value = (t < 0.5f) ? 1.0f : -1.0f;
        break;

    case WaveformType::Triangle:
        // 三角波：0→1 上升, 1→-1 下降, -1→0 下降
        if (t < 0.25f) {
            value = 4.0f * t;               // 0 → 1
        } else if (t < 0.75f) {
            value = 2.0f - 4.0f * t;        // 1 → -1
        } else {
            value = 4.0f * t - 4.0f;        // -1 → 0
        }
        break;

    case WaveformType::Sawtooth:
        // 锯齿波：-1 → +1 线性上升
        value = 2.0f * t - 1.0f;
        break;
    }

    // 添加噪声
    if (m_noiseLevel > 0.0f) {
        float noise = (static_cast<float>(qrand()) / RAND_MAX * 2.0f - 1.0f) * m_noiseLevel;
        value += noise;
    }

    // 推进相位
    m_phase += m_phaseIncrement;
    if (m_phase >= 1.0f) {
        m_phase -= 1.0f;
    }

    return value * m_amplitude + m_offset;
}

void WaveformGenerator::reset()
{
    m_phase = 0.0f;
}
