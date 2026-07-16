#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLabel>
#include <QComboBox>
#include <QSpinBox>
#include <QPushButton>
#include "oscilloscopewidget.h"
#include "tempsimulator.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onStartStop();
    void onTimeWindowChanged(int idx);
    void onTempRangeChanged();
    void onBaseTempChanged(double v);
    void onIntervalChanged(int idx);

private:
    void setupUI();

    OscilloscopeWidget *m_widget;
    TempSimulator      *m_sim;
    QLabel             *m_labelCurrentTemp;

    QPushButton *m_btnStartStop;
    QComboBox   *m_comboTimeWindow;   // 时间窗口
    QComboBox   *m_comboInterval;     // 采样间隔
    QDoubleSpinBox *m_spinBaseTemp;
    QDoubleSpinBox *m_spinTempMin;
    QDoubleSpinBox *m_spinTempMax;

    bool m_running = false;
};

#endif
