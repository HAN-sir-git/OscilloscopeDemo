#include "mainwindow.h"
#include <QToolBar>
#include <QDockWidget>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QStatusBar>

static const float TB_OPTS[] = {
    0.00001f, 0.00005f, 0.0001f, 0.0005f,
    0.001f, 0.005f, 0.01f, 0.05f, 0.1f
};

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Oscilloscope Demo — 双通道工业级实时曲线");
    resize(1100, 620);

    // ---- 核心：创建控件 + 配置 ----
    m_widget = new OscilloscopeWidget(this);
    m_widget->setChannelCount(2);
    m_widget->setSampleRate(100000.0f);                // 必须与 DemoGenerator 一致
    m_widget->setXAxis(0.01f, "s");                   // 10ms 窗口
    m_widget->setYAxis(0, -2.5f, 2.5f, "V");         // CH1 ±2.5V
    m_widget->setYAxis(1, -2.5f, 2.5f, "V");         // CH2 ±2.5V
    m_widget->setChannelColor(0, QColor(255, 200, 0));    // 黄
    m_widget->setChannelColor(1, QColor(0, 200, 255));    // 青
    m_widget->start();

    m_gen = new DemoGenerator(m_widget, this);

    setupUI();

    // FPS 反馈
    connect(m_widget, &OscilloscopeWidget::fpsUpdated,
            this, &MainWindow::onFpsUpdated);

    // 默认启动
    onStartStop();
}

MainWindow::~MainWindow()
{
    m_gen->stopGen();
    m_gen->wait(2000);
}

// ==================== UI ====================

void MainWindow::setupUI()
{
    setCentralWidget(m_widget);

    // 工具栏
    QToolBar *tb = addToolBar("控制");
    tb->setMovable(false);
    m_btnStartStop = new QPushButton("■ 停止", this);
    m_btnStartStop->setFixedWidth(80);
    tb->addWidget(m_btnStartStop);
    tb->addSeparator();
    tb->addWidget(new QLabel(" 时基: ", this));
    m_comboTimeBase = new QComboBox(this);
    for (const char *s : {"10us/div","50us/div","100us/div","500us/div",
                          "1ms/div","5ms/div","10ms/div","50ms/div","100ms/div"})
        m_comboTimeBase->addItem(s);
    m_comboTimeBase->setCurrentIndex(4); // 1ms/div
    tb->addWidget(m_comboTimeBase);
    tb->addSeparator();

    tb->addWidget(new QLabel(" 刷新: ", this));
    m_comboRenderInterval = new QComboBox(this);
    m_comboRenderInterval->addItems({"30ms","50ms","100ms","200ms","500ms","1s"});
    m_comboRenderInterval->setCurrentIndex(0);
    tb->addWidget(m_comboRenderInterval);

    // 右侧面板
    QDockWidget *dock = new QDockWidget("通道控制", this);
    dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    dock->setFixedWidth(240);
    QWidget *cw = new QWidget(dock);
    QVBoxLayout *lo = new QVBoxLayout(cw);
    lo->setContentsMargins(8, 8, 8, 8);

    // CH1
    QGroupBox *g1 = new QGroupBox("CH1 黄色", cw);
    QFormLayout *f1 = new QFormLayout(g1);
    m_comboWaveCH1 = new QComboBox(g1);
    m_comboWaveCH1->addItems({"正弦波","方波","三角波","锯齿波"});
    f1->addRow("波形:", m_comboWaveCH1);
    m_spinFreqCH1 = new QDoubleSpinBox(g1);
    m_spinFreqCH1->setRange(1, 50000); m_spinFreqCH1->setValue(1000);
    m_spinFreqCH1->setSuffix(" Hz"); m_spinFreqCH1->setDecimals(0);
    f1->addRow("频率:", m_spinFreqCH1);
    m_spinAmpCH1 = new QDoubleSpinBox(g1);
    m_spinAmpCH1->setRange(0.1, 20); m_spinAmpCH1->setValue(2.0);
    m_spinAmpCH1->setSuffix(" V"); m_spinAmpCH1->setSingleStep(0.1);
    f1->addRow("幅度:", m_spinAmpCH1);
    m_spinYRangeCH1 = new QDoubleSpinBox(g1);
    m_spinYRangeCH1->setRange(0.1, 100); m_spinYRangeCH1->setValue(2.5);
    m_spinYRangeCH1->setSuffix(" V"); m_spinYRangeCH1->setSingleStep(0.5);
    f1->addRow("Y范围 ±:", m_spinYRangeCH1);
    m_checkCH1 = new QCheckBox("启用", g1);
    m_checkCH1->setChecked(true);
    f1->addRow(m_checkCH1);
    lo->addWidget(g1);

    // CH2
    QGroupBox *g2 = new QGroupBox("CH2 青色", cw);
    QFormLayout *f2 = new QFormLayout(g2);
    m_comboWaveCH2 = new QComboBox(g2);
    m_comboWaveCH2->addItems({"正弦波","方波","三角波","锯齿波"});
    m_comboWaveCH2->setCurrentIndex(1);
    f2->addRow("波形:", m_comboWaveCH2);
    m_spinFreqCH2 = new QDoubleSpinBox(g2);
    m_spinFreqCH2->setRange(1, 50000); m_spinFreqCH2->setValue(500);
    m_spinFreqCH2->setSuffix(" Hz"); m_spinFreqCH2->setDecimals(0);
    f2->addRow("频率:", m_spinFreqCH2);
    m_spinAmpCH2 = new QDoubleSpinBox(g2);
    m_spinAmpCH2->setRange(0.1, 20); m_spinAmpCH2->setValue(1.5);
    m_spinAmpCH2->setSuffix(" V"); m_spinAmpCH2->setSingleStep(0.1);
    f2->addRow("幅度:", m_spinAmpCH2);
    m_spinYRangeCH2 = new QDoubleSpinBox(g2);
    m_spinYRangeCH2->setRange(0.1, 100); m_spinYRangeCH2->setValue(2.5);
    m_spinYRangeCH2->setSuffix(" V"); m_spinYRangeCH2->setSingleStep(0.5);
    f2->addRow("Y范围 ±:", m_spinYRangeCH2);
    m_checkCH2 = new QCheckBox("启用", g2);
    m_checkCH2->setChecked(true);
    f2->addRow(m_checkCH2);
    lo->addWidget(g2);
    lo->addStretch();

    dock->setWidget(cw);
    addDockWidget(Qt::RightDockWidgetArea, dock);

    // 状态栏
    m_labelFPS = new QLabel("FPS: --", this);
    statusBar()->addPermanentWidget(m_labelFPS);

    // 信号连接
    connect(m_btnStartStop, &QPushButton::clicked, this, &MainWindow::onStartStop);
    connect(m_comboTimeBase, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onTimeBaseChanged);
    connect(m_comboRenderInterval, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onRenderIntervalChanged);
    connect(m_comboWaveCH1, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onWaveTypeCH1);
    connect(m_comboWaveCH2, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onWaveTypeCH2);
    connect(m_spinFreqCH1, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::onFreqCH1);
    connect(m_spinFreqCH2, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::onFreqCH2);
    connect(m_spinAmpCH1,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::onAmpCH1);
    connect(m_spinAmpCH2,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::onAmpCH2);
    connect(m_spinYRangeCH1, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::onYRangeCH1);
    connect(m_spinYRangeCH2, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::onYRangeCH2);
    connect(m_checkCH1, &QCheckBox::toggled, m_widget, [this](bool v) { m_widget->setChannelVisible(0, v); });
    connect(m_checkCH2, &QCheckBox::toggled, m_widget, [this](bool v) { m_widget->setChannelVisible(1, v); });
}

// ==================== 槽 ====================

void MainWindow::onStartStop()
{
    if (!m_running) {
        m_gen->startGen();
        m_btnStartStop->setText("■ 停止");
        m_running = true;
    } else {
        m_gen->stopGen();
        m_btnStartStop->setText("▶ 启动");
        m_running = false;
    }
}

void MainWindow::onTimeBaseChanged(int i)
{
    if (i >= 0 && i < static_cast<int>(sizeof(TB_OPTS) / sizeof(float)))
        m_widget->setTimeBase(TB_OPTS[i]);
}

void MainWindow::onRenderIntervalChanged(int idx)
{
    static const int intervals[] = {30, 50, 100, 200, 500, 1000};
    if (idx >= 0 && idx < 6)
        m_widget->setRenderInterval(intervals[idx]);
}

void MainWindow::onWaveTypeCH1(int) { applyGenConfig(0); }
void MainWindow::onWaveTypeCH2(int) { applyGenConfig(1); }
void MainWindow::onFreqCH1(double)  { applyGenConfig(0); }
void MainWindow::onFreqCH2(double)  { applyGenConfig(1); }
void MainWindow::onAmpCH1(double)   { applyGenConfig(0); }
void MainWindow::onAmpCH2(double)   { applyGenConfig(1); }

void MainWindow::onYRangeCH1(double v)
{
    float r = static_cast<float>(v);
    m_widget->setYAxis(0, -r, r, "V");
}
void MainWindow::onYRangeCH2(double v)
{
    float r = static_cast<float>(v);
    m_widget->setYAxis(1, -r, r, "V");
}

void MainWindow::onFpsUpdated(float fps)
{
    m_labelFPS->setText(QString("FPS: %1").arg(fps, 0, 'f', 1));
}

void MainWindow::applyGenConfig(int ch)
{
    DemoGenerator::Config cfg;
    if (ch == 0) {
        cfg.type       = static_cast<WaveformType>(m_comboWaveCH1->currentIndex());
        cfg.frequency  = static_cast<float>(m_spinFreqCH1->value());
        cfg.amplitude  = static_cast<float>(m_spinAmpCH1->value());
        cfg.noiseLevel = 0.05f;
    } else {
        cfg.type       = static_cast<WaveformType>(m_comboWaveCH2->currentIndex());
        cfg.frequency  = static_cast<float>(m_spinFreqCH2->value());
        cfg.amplitude  = static_cast<float>(m_spinAmpCH2->value());
        cfg.noiseLevel = 0.02f;
    }
    m_gen->setChannelConfig(ch, cfg);
}
