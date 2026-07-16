#include "oscilloscopewidget.h"
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QtMath>
#include <algorithm>

static const QColor GRID_COLOR(40, 40, 40), GRID_MAJOR(60, 60, 60);
static const QColor BG_COLOR(10, 10, 12), TEXT_COLOR(180, 180, 180);

OscilloscopeWidget::OscilloscopeWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAutoFillBackground(false);
    resize(900, 500);
    updateLayout();

    connect(&m_renderTimer, &QTimer::timeout, this, &OscilloscopeWidget::onRenderTick);
}

OscilloscopeWidget::~OscilloscopeWidget()
{
    stop();
    for (auto *b : m_buffers) delete b;
}

// ==================== 数据输入（无锁，线程安全）====================

void OscilloscopeWidget::pushData(int channel, float value)
{
    if (channel >= 0 && channel < m_channelCount)
        m_buffers[channel]->push(value);
}

void OscilloscopeWidget::pushDataBlock(int channel, const float *data, int count)
{
    if (channel >= 0 && channel < m_channelCount) {
        for (int i = 0; i < count; ++i)
            m_buffers[channel]->push(data[i]);
    }
}

// ==================== 坐标轴配置 ====================

void OscilloscopeWidget::setXAxis(float rangeSeconds, const QString &unit)
{
    m_xRange = qMax(0.001f, rangeSeconds);
    m_secondsPerDiv = m_xRange / HORZ_DIVS;
    m_xUnit = unit;
    rebuildGridCache();
}

void OscilloscopeWidget::setYAxis(int channel, float min, float max, const QString &unit)
{
    if (channel < 0 || channel >= m_channelCount) return;
    m_channels[channel].yMin = min;
    m_channels[channel].yMax = max;
    m_channels[channel].unit = unit;
    rebuildGridCache();
}

void OscilloscopeWidget::setRenderInterval(int ms)
{
    m_renderTimer.setInterval(qBound(30, ms, 1000));
}

void OscilloscopeWidget::setSampleRate(float samplesPerSecond)
{
    m_sampleRate = qMax(1.0f, samplesPerSecond);
}

void OscilloscopeWidget::setTimeBase(float secPerDiv)
{
    m_secondsPerDiv = qMax(0.000001f, secPerDiv);
    m_xRange = m_secondsPerDiv * HORZ_DIVS;
    rebuildGridCache();
}

// ==================== 通道配置 ====================

void OscilloscopeWidget::setChannelCount(int count)
{
    count = qBound(1, count, MAX_CHANNELS);
    if (count == m_channelCount) return;

    // 释放旧缓冲区
    for (auto *b : m_buffers) delete b;
    m_buffers.clear();
    m_channels.clear();

    m_channelCount = count;

    // 默认颜色
    static const QColor defaults[] = {
        QColor(255, 200, 0), QColor(0, 200, 255),
        QColor(0, 255, 100), QColor(255, 80, 120)
    };

    for (int i = 0; i < count; ++i) {
        m_buffers.append(new RingBuffer<float>(BUFFER_CAP));
        Channel ch;
        ch.name  = QString("CH%1").arg(i + 1);
        ch.color = defaults[i];
        m_channels.append(ch);
    }

    rebuildGridCache();
}

void OscilloscopeWidget::setChannelVisible(int ch, bool v)
{ if (ch >= 0 && ch < m_channelCount) m_channels[ch].visible = v; }

bool OscilloscopeWidget::isChannelVisible(int ch) const
{ return ch >= 0 && ch < m_channelCount ? m_channels[ch].visible : false; }

void OscilloscopeWidget::setChannelColor(int ch, const QColor &c)
{ if (ch >= 0 && ch < m_channelCount) m_channels[ch].color = c; }

void OscilloscopeWidget::setChannelName(int ch, const QString &name)
{ if (ch >= 0 && ch < m_channelCount) m_channels[ch].name = name; }

// ==================== 控制 ====================

void OscilloscopeWidget::start()
{
    if (m_running) return;
    m_running = true;
    m_firstFrame = true;
    // 重置增量读取的追踪位置
    for (int c = 0; c < m_channelCount; ++c)
        m_lastWritePos[c] = m_buffers[c]->writePosition();
    m_renderTimer.start(RENDER_MS);
}

void OscilloscopeWidget::stop()
{
    m_running = false;
    m_renderTimer.stop();
}

void OscilloscopeWidget::clear()
{
    for (auto *b : m_buffers) b->clear();
    m_firstFrame = true;
    m_buffer.fill(BG_COLOR);
    QPainter p(&m_buffer);
    p.drawPixmap(0, 0, m_gridCache);
    p.end();
    update();
}

int OscilloscopeWidget::bufferSize(int ch) const
{ return (ch >= 0 && ch < m_channelCount) ? static_cast<int>(m_buffers[ch]->size()) : 0; }

int OscilloscopeWidget::bufferCapacity() const { return static_cast<int>(BUFFER_CAP); }

// ==================== 渲染定时器回调 ====================

void OscilloscopeWidget::onRenderTick()
{
    if (!m_running || m_gridWidth <= 0) return;

    // ===== 1. 计算各通道新数据量 =====
    size_t maxNewCount = 0;
    size_t newCounts[MAX_CHANNELS] = {};

    for (int c = 0; c < m_channelCount; ++c) {
        if (!m_channels[c].visible) continue;
        size_t curPos = m_buffers[c]->writePosition();
        if (m_firstFrame) {
            // 首帧：显示缓冲区中已有的全部数据（但有上限）
            newCounts[c] = qMin(m_buffers[c]->size(), MAX_NEW_PER_FRAME);
            m_lastWritePos[c] = curPos;
        } else if (curPos > m_lastWritePos[c]) {
            newCounts[c] = curPos - m_lastWritePos[c];
            m_lastWritePos[c] = curPos;
        }
        maxNewCount = qMax(maxNewCount, newCounts[c]);
    }

    if (maxNewCount < 1) return;

    // ===== 2. 按时间比例计算新数据占用的像素宽度 =====
    float pointsPerWindow = m_sampleRate * m_xRange;
    if (pointsPerWindow < 1.0f) pointsPerWindow = 1.0f;

    int newPixels = static_cast<int>(m_gridWidth * maxNewCount / pointsPerWindow);
    newPixels = qBound(1, newPixels, m_gridWidth);

    // ===== 3. 读取新数据并降采样/点对点绘制 =====
    QVector<float> newData;
    QVector<QVector<QPointF>> sampledLines(m_channelCount);

    for (int c = 0; c < m_channelCount; ++c) {
        if (newCounts[c] < 1) continue;
        newData.resize(static_cast<int>(newCounts[c]));
        m_buffers[c]->readLatest(newData.data(), newCounts[c]);

        QVector<QPointF> &out = sampledLines[c];
        int total = newData.size();
        const Channel &ch = m_channels[c];
        float valRange = ch.yMax - ch.yMin;
        if (qFuzzyIsNull(valRange)) valRange = 1.0f;

        // 数据点多于像素 → Min-Max降采样；否则 → 逐点绘制
        if (total > newPixels) {
            // Min-Max 降采样
            int step = qMax(1, total / newPixels);
            out.reserve(newPixels * 2);
            for (int px = 0; px < newPixels; ++px) {
                int start = px * step, end = qMin(start + step, total);
                if (start >= total) break;
                float curMin = newData[start], curMax = newData[start];
                for (int i = start + 1; i < end; ++i) {
                    float v = newData[i];
                    if (v < curMin) curMin = v;
                    if (v > curMax) curMax = v;
                }
                float yTop    = m_gridBottom - (curMax - ch.yMin) / valRange * m_gridHeight;
                float yBottom = m_gridBottom - (curMin - ch.yMin) / valRange * m_gridHeight;
                yTop    = qBound(float(m_gridTop), yTop, float(m_gridBottom));
                yBottom = qBound(float(m_gridTop), yBottom, float(m_gridBottom));
                float fx = float(m_gridLeft + m_gridWidth - newPixels + px);
                out.append(QPointF(fx, yTop));
                out.append(QPointF(fx, yBottom));
            }
        } else {
            // 点少 → 逐点映射
            out.reserve(total * 2);
            for (int i = 0; i < total; ++i) {
                float frac = float(i) / qMax(1, total - 1);
                float fx = float(m_gridLeft + m_gridWidth - newPixels) + frac * (newPixels - 1);
                float y  = m_gridBottom - (newData[i] - ch.yMin) / valRange * m_gridHeight;
                y = qBound(float(m_gridTop), y, float(m_gridBottom));
                out.append(QPointF(fx, y));  // 存为单个点
            }
        }
    }

    if (newPixels <= 0) return;

    // ===== 4. 滚动 + 局部绘制 =====
    m_buffer.scroll(-newPixels, 0, m_gridLeft, m_gridTop, m_gridWidth, m_gridHeight);

    QRect dirtyRect(m_gridRight - newPixels, m_gridTop, newPixels, m_gridHeight);

    QPainter painter(&m_buffer);
    painter.setClipRect(dirtyRect);
    painter.setRenderHint(QPainter::Antialiasing, false);

    painter.fillRect(dirtyRect, BG_COLOR);
    painter.drawPixmap(dirtyRect, m_gridCache, dirtyRect);

    for (int c = 0; c < m_channelCount; ++c) {
        if (sampledLines[c].isEmpty()) continue;
        painter.setPen(QPen(m_channels[c].color, 1));
        // 检测模式：连续两点x相同 → Min-Max垂直线段；否则 → 逐点绘制
        bool isMinMax = (sampledLines[c].size() >= 2 &&
            qFuzzyCompare(sampledLines[c][0].x(), sampledLines[c][1].x()));
        if (isMinMax) {
            for (int i = 0; i < sampledLines[c].size(); i += 2)
                painter.drawLine(sampledLines[c][i], sampledLines[c][i + 1]);
        } else {
            // 慢速信号：绘制点+连线
            painter.drawPolyline(sampledLines[c].data(), sampledLines[c].size());
        }
    }
    painter.end();

    update(dirtyRect);
    m_firstFrame = false;
}

// ==================== Qt 事件 ====================

void OscilloscopeWidget::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.drawPixmap(event->rect(), m_buffer, event->rect());
}

void OscilloscopeWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateLayout();
    m_buffer = QPixmap(event->size());
    m_buffer.fill(BG_COLOR);
    rebuildGridCache();
    QPainter p(&m_buffer);
    p.drawPixmap(0, 0, m_gridCache);
    p.end();
    m_firstFrame = true;
    update();
}

// ==================== 内部 ====================

void OscilloscopeWidget::updateLayout()
{
    m_gridLeft   = MARGIN_L;
    m_gridRight  = width() - MARGIN_R;
    m_gridTop    = MARGIN_T;
    m_gridBottom = height() - MARGIN_B;
    m_gridWidth  = m_gridRight - m_gridLeft;
    m_gridHeight = m_gridBottom - m_gridTop;
}

void OscilloscopeWidget::rebuildGridCache()
{
    m_gridCache = QPixmap(size());
    m_gridCache.fill(BG_COLOR);
    if (m_gridWidth <= 0) return;

    QPainter p(&m_gridCache);
    p.setRenderHint(QPainter::Antialiasing, false);

    // 垂直网格（时间）
    float pxH = static_cast<float>(m_gridWidth) / HORZ_DIVS;
    for (int i = 0; i <= HORZ_DIVS; ++i) {
        int x = m_gridLeft + static_cast<int>(i * pxH);
        p.setPen(QPen(i % (HORZ_DIVS / 5) == 0 ? GRID_MAJOR : GRID_COLOR, 1));
        p.drawLine(x, m_gridTop, x, m_gridBottom);
    }

    // 水平网格（数值）
    float pxV = static_cast<float>(m_gridHeight) / VERT_DIVS;
    for (int i = 0; i <= VERT_DIVS; ++i) {
        int y = m_gridTop + static_cast<int>(i * pxV);
        p.setPen(QPen(i % (VERT_DIVS / 4) == 0 ? GRID_MAJOR : GRID_COLOR, 1));
        p.drawLine(m_gridLeft, y, m_gridRight, y);
    }

    // 标签
    p.setRenderHint(QPainter::Antialiasing, true);
    QFont f("Consolas", 9); p.setFont(f);
    p.setPen(TEXT_COLOR);

    // Y 轴标签（使用第一通道量程）
    if (m_channelCount > 0) {
        float totalV = m_channels[0].yMax - m_channels[0].yMin;
        totalV = qFuzzyIsNull(totalV) ? 1.0f : totalV;
        for (int i = 0; i <= VERT_DIVS; ++i) {
            if (i % (VERT_DIVS / 4) != 0) continue;
            int y = m_gridTop + static_cast<int>(i * pxV);
            float val = m_channels[0].yMax - static_cast<float>(i) / VERT_DIVS * totalV;
            QString label;
            if (qFuzzyIsNull(val)) label = "0";
            else label = QString::number(val, 'f', 1) + m_channels[0].unit;
            p.drawText(QRect(0, y - 8, m_gridLeft - 6, 16),
                       Qt::AlignRight | Qt::AlignVCenter, label);
        }
    }

    // X 轴标签（时间）
    float totalT = m_secondsPerDiv * HORZ_DIVS;
    for (int i = 0; i <= HORZ_DIVS; ++i) {
        if (i % (HORZ_DIVS / 5) != 0) continue;
        int x = m_gridLeft + static_cast<int>(i * pxH);
        float t = static_cast<float>(i) / HORZ_DIVS * totalT;
        QString label;
        if (t < 0.001f)       label = QString::number(t * 1e6f, 'f', 0) + "us";
        else if (t < 1.0f)    label = QString::number(t * 1e3f, 'f', 1) + "ms";
        else                  label = QString::number(t, 'f', 2) + m_xUnit;
        p.drawText(QRect(x - 30, m_gridBottom + 4, 60, 16), Qt::AlignCenter, label);
    }
    p.end();
}
