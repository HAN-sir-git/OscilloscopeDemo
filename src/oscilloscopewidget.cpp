#include "oscilloscopewidget.h"
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QtMath>
#include <algorithm>
#include <limits>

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

    // ===== 1. 检查各通道是否有新数据 =====
    bool hasNewData = false;
    for (int c = 0; c < m_channelCount; ++c) {
        if (!m_channels[c].visible) continue;
        size_t curPos = m_buffers[c]->writePosition();
        if (m_firstFrame || curPos > m_lastWritePos[c]) {
            hasNewData = true;
            m_lastWritePos[c] = curPos;
        }
    }
    if (!hasNewData) return;

    // ===== 2. 读取 X 轴窗口内对应的数据 =====
    size_t windowPoints = static_cast<size_t>(m_sampleRate * m_xRange);
    if (windowPoints < 2) windowPoints = 2;
    QVector<float> rawData;
    QVector<QVector<QPointF>> allLines(m_channelCount);

    for (int c = 0; c < m_channelCount; ++c) {
        if (!m_channels[c].visible) continue;
        size_t avail = m_buffers[c]->size();
        size_t count = qMin(windowPoints, avail);
        if (count < 2) continue;
        rawData.resize(static_cast<int>(count));
        m_buffers[c]->readLatest(rawData.data(), count);

        const Channel &ch = m_channels[c];
        float valRange = ch.yMax - ch.yMin;
        if (qFuzzyIsNull(valRange)) valRange = 1.0f;
        int total = rawData.size();

        // ===== 每像素列的 Min/Max 初始化 =====
        const float FMAX = std::numeric_limits<float>::max();
        QVector<float> pxMin(m_gridWidth,  FMAX);
        QVector<float> pxMax(m_gridWidth, -FMAX);

        // ===== 每个数据点映射到像素列，更新该列的 min/max =====
        for (int i = 0; i < total; ++i) {
            float tAgo = float(total - 1 - i) / m_sampleRate; // 该点距现在多少秒
            int px = m_gridWidth - 1 - int(tAgo * m_gridWidth / m_xRange);
            if (px < 0) break;          // 超出窗口的旧数据，后续更旧，全跳过
            if (px >= m_gridWidth) continue;  // 安全兜底
            float v = rawData[i];
            if (v < pxMin[px]) pxMin[px] = v;
            if (v > pxMax[px]) pxMax[px] = v;
        }

        // ===== 生成绘制点对 =====
        QVector<QPointF> &out = allLines[c];
        out.reserve(m_gridWidth * 2);
        for (int px = 0; px < m_gridWidth; ++px) {
            if (pxMin[px] == FMAX) continue; // 该像素无数据
            float yTop    = m_gridBottom - (pxMax[px] - ch.yMin) / valRange * m_gridHeight;
            float yBottom = m_gridBottom - (pxMin[px] - ch.yMin) / valRange * m_gridHeight;
            yTop    = qBound(float(m_gridTop), yTop, float(m_gridBottom));
            yBottom = qBound(float(m_gridTop), yBottom, float(m_gridBottom));
            float fx = float(m_gridLeft + px);
            out.append(QPointF(fx, yTop));
            out.append(QPointF(fx, yBottom));
        }
    }

    // ===== 3. 绘制到离屏缓冲 =====
    QPainter painter(&m_buffer);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.fillRect(m_gridLeft, m_gridTop, m_gridWidth, m_gridHeight, BG_COLOR);
    painter.drawPixmap(0, 0, m_gridCache);

    for (int c = 0; c < m_channelCount; ++c) {
        if (allLines[c].isEmpty()) continue;
        painter.setPen(QPen(m_channels[c].color, 1));
        for (int i = 0; i < allLines[c].size(); i += 2)
            painter.drawLine(allLines[c][i], allLines[c][i + 1]);
    }
    painter.end();

    update();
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
    // 立即重绘（不等定时器），避免新尺寸下短暂显示空白
    onRenderTick();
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

    // X 轴标签（时间）- 右侧=现在, 左侧=xRange秒前
    float totalT = m_secondsPerDiv * HORZ_DIVS;
    for (int i = 0; i <= HORZ_DIVS; ++i) {
        if (i % (HORZ_DIVS / 5) != 0) continue;
        int x = m_gridLeft + static_cast<int>(i * pxH);
        float t = totalT - static_cast<float>(i) / HORZ_DIVS * totalT;  // 右=0, 左=totalT
        QString label;
        if (t < 0.001f)       label = QString::number(t * 1e6f, 'f', 0) + "us";
        else if (t < 1.0f)    label = QString::number(t * 1e3f, 'f', 1) + "ms";
        else                  label = QString::number(t, 'f', 2) + m_xUnit;
        p.drawText(QRect(x - 30, m_gridBottom + 4, 60, 16), Qt::AlignCenter, label);
    }
    p.end();
}
