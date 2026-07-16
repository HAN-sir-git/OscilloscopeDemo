#include "mainwindow.h"
#include <QToolBar>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QDockWidget>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("温度采集显示器");
    resize(900, 500);

    // ---- 控件配置 ----
    m_widget = new OscilloscopeWidget(this);
    m_widget->setChannelCount(1);
    m_widget->setChannelName(0, "温度");
    m_widget->setChannelColor(0, QColor(255, 120, 50));   // 橙色
    m_widget->setSampleRate(10.0f);                        // 10Hz
    m_widget->setXAxis(60.0f, "s");                        // 60秒窗口
    m_widget->setYAxis(0, 15.0f, 35.0f, "°C");            // 15~35°C
    m_widget->start();

    m_sim = new TempSimulator(m_widget, this);

    setupUI();
    onStartStop();
}

MainWindow::~MainWindow()
{
    m_sim->stop();
    m_sim->wait(2000);
}

void MainWindow::setupUI()
{
    setCentralWidget(m_widget);

    // ===== 顶部工具栏 =====
    QToolBar *tb = addToolBar("控制");
    tb->setMovable(false);

    m_btnStartStop = new QPushButton("■ 停止", this);
    m_btnStartStop->setFixedWidth(80);
    tb->addWidget(m_btnStartStop);
    tb->addSeparator();

    tb->addWidget(new QLabel(" 时间窗口: ", this));
    m_comboTimeWindow = new QComboBox(this);
    m_comboTimeWindow->addItems({"30 秒", "1 分钟", "2 分钟", "5 分钟", "10 分钟"});
    m_comboTimeWindow->setCurrentIndex(1); // 1分钟
    tb->addWidget(m_comboTimeWindow);
    tb->addSeparator();

    tb->addWidget(new QLabel(" 采样间隔: ", this));
    m_comboInterval = new QComboBox(this);
    m_comboInterval->addItems({"100 ms","200 ms","500 ms","1 秒","2 秒"});
    m_comboInterval->setCurrentIndex(0); // 100ms
    tb->addWidget(m_comboInterval);

    // ===== 右侧面板 =====
    QDockWidget *dock = new QDockWidget("温度设置", this);
    dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    dock->setFixedWidth(220);

    QWidget *cw = new QWidget(dock);
    QVBoxLayout *lo = new QVBoxLayout(cw);
    lo->setContentsMargins(8, 8, 8, 8);

    QGroupBox *grp = new QGroupBox("参数", cw);
    QFormLayout *f = new QFormLayout(grp);

    m_spinBaseTemp = new QDoubleSpinBox(grp);
    m_spinBaseTemp->setRange(0, 200); m_spinBaseTemp->setValue(25.0);
    m_spinBaseTemp->setSuffix(" °C"); m_spinBaseTemp->setSingleStep(1.0);
    f->addRow("基准温度:", m_spinBaseTemp);
    connect(m_spinBaseTemp, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &MainWindow::onBaseTempChanged);

    m_spinTempMin = new QDoubleSpinBox(grp);
    m_spinTempMin->setRange(-50, 200); m_spinTempMin->setValue(15.0);
    m_spinTempMin->setSuffix(" °C");
    f->addRow("Y轴下限:", m_spinTempMin);
    connect(m_spinTempMin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &MainWindow::onTempRangeChanged);

    m_spinTempMax = new QDoubleSpinBox(grp);
    m_spinTempMax->setRange(-50, 200); m_spinTempMax->setValue(35.0);
    m_spinTempMax->setSuffix(" °C");
    f->addRow("Y轴上限:", m_spinTempMax);
    connect(m_spinTempMax, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &MainWindow::onTempRangeChanged);

    lo->addWidget(grp);
    lo->addStretch();
    dock->setWidget(cw);
    addDockWidget(Qt::RightDockWidgetArea, dock);

    // ===== 状态栏 =====
    m_labelCurrentTemp = new QLabel("当前温度: -- °C", this);
    m_labelCurrentTemp->setStyleSheet("font-size:14px; font-weight:bold; color:#ff7832;");
    statusBar()->addWidget(m_labelCurrentTemp);

    // ===== 信号 =====
    connect(m_btnStartStop, &QPushButton::clicked, this, &MainWindow::onStartStop);
    connect(m_comboTimeWindow, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onTimeWindowChanged);
    connect(m_comboInterval, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onIntervalChanged);
}

// ===== 槽 =====

void MainWindow::onStartStop()
{
    if (!m_running) {
        m_sim->start();
        m_btnStartStop->setText("■ 停止");
        m_running = true;
    } else {
        m_sim->stop();
        m_btnStartStop->setText("▶ 启动");
        m_running = false;
    }
}

void MainWindow::onTimeWindowChanged(int idx)
{
    static const float times[] = {30, 60, 120, 300, 600};
    if (idx >= 0 && idx < 5)
        m_widget->setXAxis(times[idx], "s");
}

void MainWindow::onTempRangeChanged()
{
    float lo = static_cast<float>(m_spinTempMin->value());
    float hi = static_cast<float>(m_spinTempMax->value());
    if (hi <= lo) hi = lo + 1.0f;
    m_widget->setYAxis(0, lo, hi, "°C");
}

void MainWindow::onBaseTempChanged(double v)
{
    m_sim->setBaseTemperature(static_cast<float>(v));
}

void MainWindow::onIntervalChanged(int idx)
{
    static const int intervals[] = {100, 200, 500, 1000, 2000};
    if (idx >= 0 && idx < 5)
        m_sim->setIntervalMs(intervals[idx]);
}
