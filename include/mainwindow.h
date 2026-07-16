#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLabel>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QCheckBox>
#include "oscilloscopewidget.h"
#include "demogenerator.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onStartStop();
    void onTimeBaseChanged(int idx);
    void onRenderIntervalChanged(int idx);
    void onWaveTypeCH1(int); void onWaveTypeCH2(int);
    void onFreqCH1(double);  void onFreqCH2(double);
    void onAmpCH1(double);   void onAmpCH2(double);
    void onYRangeCH1(double); void onYRangeCH2(double);
    void onFpsUpdated(float fps);

private:
    void setupUI();
    void applyGenConfig(int ch);

    OscilloscopeWidget *m_widget;
    DemoGenerator      *m_gen;

    QPushButton   *m_btnStartStop;
    QComboBox     *m_comboTimeBase;
    QComboBox     *m_comboRenderInterval;
    QComboBox     *m_comboWaveCH1, *m_comboWaveCH2;
    QDoubleSpinBox *m_spinFreqCH1, *m_spinFreqCH2;
    QDoubleSpinBox *m_spinAmpCH1,  *m_spinAmpCH2;
    QDoubleSpinBox *m_spinYRangeCH1, *m_spinYRangeCH2;  // ±范围
    QCheckBox     *m_checkCH1, *m_checkCH2;
    QLabel        *m_labelFPS;

    bool m_running = false;
};

#endif
