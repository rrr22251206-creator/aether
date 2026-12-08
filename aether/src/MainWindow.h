#pragma once

#include "Diagnostics.h"
#include "Simulation.h"

#include <QElapsedTimer>
#include <QMainWindow>
#include <QPointF>
#include <QVector>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QShowEvent;
class QSlider;
class QTimer;

namespace QtCharts {
class QChart;
class QChartView;
class QLineSeries;
class QValueAxis;
}

namespace aether {

class Viewport;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(const TestReport& tests, bool smoke, QWidget* parent = nullptr);
    void runSmoke();

protected:
    void showEvent(QShowEvent* event) override;

private:
    void buildUi();
    void connectUi();
    void reloadPreset(Preset preset);
    void syncControls();
    void updateSliderLabels();
    void updateReadouts();
    void sampleEnergy();
    void clearEnergy();
    void onTick();
    void applyDarkTitleBar();
    int substepCap() const;

    TestReport m_tests;
    bool m_smoke = false;
    bool m_shown = false;
    bool m_reloading = false;
    bool m_paused = false;
    unsigned m_seed = 42;
    double m_timeScale = 1.0;
    double m_fps = 0;
    int m_sampleTick = 0;

    Simulation m_sim;
    Viewport* m_view = nullptr;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_clock;

    QComboBox* m_preset = nullptr;
    QLabel* m_blurb = nullptr;
    QPushButton* m_pause = nullptr;
    QSlider* m_gravity = nullptr;
    QSlider* m_soft = nullptr;
    QSlider* m_theta = nullptr;
    QSlider* m_time = nullptr;
    QSlider* m_brush = nullptr;
    QSlider* m_trail = nullptr;
    QLabel* m_gravValue = nullptr;
    QLabel* m_softValue = nullptr;
    QLabel* m_thetaValue = nullptr;
    QLabel* m_timeValue = nullptr;
    QLabel* m_brushValue = nullptr;
    QLabel* m_trailValue = nullptr;
    QComboBox* m_collision = nullptr;
    QCheckBox* m_trailBox = nullptr;
    QCheckBox* m_speedBox = nullptr;
    QCheckBox* m_directBox = nullptr;

    QLabel* m_bodies = nullptr;
    QLabel* m_timeLabel = nullptr;
    QLabel* m_method = nullptr;
    QLabel* m_ke = nullptr;
    QLabel* m_pe = nullptr;
    QLabel* m_etot = nullptr;
    QLabel* m_selId = nullptr;
    QLabel* m_selMass = nullptr;
    QLabel* m_selSpeed = nullptr;
    QLabel* m_selPos = nullptr;

    QVector<QPointF> m_energy;
    QtCharts::QChart* m_chart = nullptr;
    QtCharts::QChartView* m_chartView = nullptr;
    QtCharts::QLineSeries* m_series = nullptr;
    QtCharts::QValueAxis* m_axisX = nullptr;
    QtCharts::QValueAxis* m_axisY = nullptr;
};

}
