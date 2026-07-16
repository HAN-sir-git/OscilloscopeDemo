#ifndef WAVEFORMGENERATOR_H
#define WAVEFORMGENERATOR_H

#include <QtMath>

/**
 * @brief 波形类型
 */
enum class WaveformType {
    Sine,
    Square,
    Triangle,
    Sawtooth
};

/**
 * @brief 软件波形生成器
 *
 * 使用相位累加器生成精确的周期波形。
 * 每次调用 generateNext() 推进一个采样点。
 */
class WaveformGenerator
{
public:
    WaveformGenerator();

    /**
     * @brief 设置波形参数
     * @param type      波形类型
     * @param frequency 信号频率 (Hz)
     * @param amplitude 幅度 (V)
     * @param offset    DC 偏移 (V)
     * @param noiseLevel 噪声水平 (V, 0 = 无噪声)
     * @param sampleRate 采样率 (S/s)
     */
    void configure(WaveformType type, float frequency, float amplitude,
                   float offset, float noiseLevel, float sampleRate);

    /**
     * @brief 生成下一个采样点
     * @return 采样值
     */
    float generateNext();

    /**
     * @brief 重置相位累加器
     */
    void reset();

    // -- 参数访问 --
    WaveformType type() const { return m_type; }
    float frequency() const { return m_frequency; }
    float amplitude() const { return m_amplitude; }
    float offset() const { return m_offset; }
    float noiseLevel() const { return m_noiseLevel; }
    float sampleRate() const { return m_sampleRate; }

private:
    WaveformType m_type;
    float m_frequency;
    float m_amplitude;
    float m_offset;
    float m_noiseLevel;
    float m_sampleRate;

    float m_phase;          // 当前相位 [0, 1)
    float m_phaseIncrement; // 每次采样的相位增量
};

#endif // WAVEFORMGENERATOR_H
