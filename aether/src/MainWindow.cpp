#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include "MainWindow.h"

#include "MathUtil.h"
#include "Text.h"
#include "Viewport.h"

#include <QApplication>
#include <QBrush>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QImage>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMargins>
#include <QMessageBox>
#include <QPainter>
#include <QPen>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#include <algorithm>
#include <cmath>
#include <functional>
#include <random>

#include <windows.h>
#include <dwmapi.h>

QT_CHARTS_USE_NAMESPACE

namespace aether {
namespace {

struct PresetEntry {
    Preset id;
    const char* name;
    const char* blurb;
};

const PresetEntry kPresets[] = {
    { Preset::Galaxy, u8"旋涡星系",
      u8"对数双臂加上一颗中心重星。星数超过阈值后，引力改由 Barnes-Hut 树计算。" },
    { Preset::FigureEight, u8"八字舞",
      u8"Chenciner-Montgomery 周期解。三颗等质量的星沿同一条 8 字形轨道互相追逐，总能量应几乎不变。" },
    { Preset::Solar, u8"微型太阳系",
      u8"一颗重星、七颗近圆行星，和一颗从近日点切入的彗星。动量已经配平。" },
    { Preset::Binary, u8"双星吸积",
      u8"两颗主星互相环绕，尘埃在外盘上公转。并合打开时，尘埃会慢慢掉进去。" },
    { Preset::Cluster, u8"球状星团",
      u8"高斯分布摆放，再用维里定理给一个稍冷的速度。它会塌缩、反弹，然后混成一团。" },
    { Preset::Lagrange, u8"拉格朗日三角",
      u8"三颗等质量星组成等边三角形，绕共同质心旋转。边长应当一直保持下去。" }
};

QString blurbFor(Preset preset)
{
    for (const PresetEntry& entry : kPresets) {
        if (entry.id == preset)
            return zh(entry.blurb);
    }
    return QString();
}

double brushMassFromSlider(int value)
{
    double t = clampValue(value / 100.0, 0.0, 1.0);
    return std::exp(std::log(0.05) + t * (std::log(25.0) - std::log(0.05)));
}

QString compactNumber(double value)
{
    if (!isFinite(value))
        return QStringLiteral("--");
    return QString::number(value, 'g', 5);
}

QFrame* rule(QWidget* parent)
{
    QFrame* line = new QFrame(parent);
    line->setFixedHeight(1);
    line->setStyleSheet("background: #243044; border: none;");
    return line;
}

QLabel* sectionLabel(const QString& text, QWidget* parent)
{
    QLabel* label = new QLabel(text, parent);
    label->setObjectName("section");
    return label;
}

QPushButton* toolButton(const QString& text, const QString& tip, QWidget* parent)
{
    QPushButton* button = new QPushButton(text, parent);
    button->setToolTip(tip);
    button->setFocusPolicy(Qt::NoFocus);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

struct SliderLine {
    QSlider* slider;
    QLabel* value;
};

SliderLine makeSlider(QGridLayout* grid, int row, QWidget* parent,
                      const QString& name, const QString& tip,
                      int minValue, int maxValue, int value)
{
    QLabel* label = new QLabel(name, parent);
    label->setObjectName("statKey");
    label->setToolTip(tip);
    QSlider* slider = new QSlider(Qt::Horizontal, parent);
    slider->setRange(minValue, maxValue);
    slider->setValue(value);
    slider->setToolTip(tip);
    slider->setFocusPolicy(Qt::ClickFocus);
    QLabel* readout = new QLabel(parent);
    readout->setObjectName("statVal");
    readout->setMinimumWidth(58);
    readout->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont mono("Consolas");
    mono.setPointSize(10);
    readout->setFont(mono);
    grid->addWidget(label, row, 0);
    grid->addWidget(slider, row, 1);
    grid->addWidget(readout, row, 2);
    return { slider, readout };
}

QLabel* makeStat(QGridLayout* grid, int row, QWidget* parent, const QString& name)
{
    QLabel* key = new QLabel(name, parent);
    key->setObjectName("statKey");
    QLabel* value = new QLabel(QStringLiteral("--"), parent);
    value->setObjectName("statVal");
    value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont mono("Consolas");
    mono.setPointSize(10);
    value->setFont(mono);
    grid->addWidget(key, row, 0);
    grid->addWidget(value, row, 1);
    return value;
}

}

MainWindow::MainWindow(const TestReport& tests, bool smoke, QWidget* parent)
    : QMainWindow(parent), m_tests(tests), m_smoke(smoke)
{
    setWindowTitle(zh(u8"Aether — 天体工坊"));
    resize(1360, 860);
    setMinimumSize(1100, 700);
    buildUi();
    connectUi();
    reloadPreset(Preset::Galaxy);
    m_clock.start();
    if (!m_smoke)
        m_timer->start(16);
}

void MainWindow::buildUi()
{
    QWidget* central = new QWidget(this);
    central->setObjectName("central");
    QVBoxLayout* outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    QFrame* accent = new QFrame(central);
    accent->setObjectName("accent");
    accent->setFixedHeight(3);
    outer->addWidget(accent);

    m_view = new Viewport(&m_sim, central);

    QWidget* side = new QWidget(central);
    side->setObjectName("side");
    side->setMinimumWidth(332);
    side->setMaximumWidth(360);
    QVBoxLayout* sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(14, 10, 14, 8);
    sideLayout->setSpacing(5);

    QLabel* kicker = new QLabel("A E T H E R", side);
    kicker->setObjectName("kicker");
    QLabel* title = new QLabel(zh(u8"天体工坊"), side);
    title->setObjectName("title");
    QLabel* subtitle = new QLabel(zh(u8"实时二维引力实验台"), side);
    subtitle->setObjectName("subtitle");
    sideLayout->addWidget(kicker);
    sideLayout->addWidget(title);
    sideLayout->addWidget(subtitle);

    m_blurb = new QLabel(side);
    m_blurb->setObjectName("blurb");
    m_blurb->setWordWrap(true);
    sideLayout->addWidget(m_blurb);

    m_preset = new QComboBox(side);
    for (const PresetEntry& entry : kPresets)
        m_preset->addItem(zh(entry.name), int(entry.id));
    sideLayout->addWidget(m_preset);

    QGridLayout* buttons = new QGridLayout;
    buttons->setHorizontalSpacing(6);
    buttons->setVerticalSpacing(6);
    m_pause = toolButton(zh(u8"暂停"), zh(u8"空格"), side);
    m_pause->setCheckable(true);
    QPushButton* reset = toolButton(zh(u8"重置"), "R", side);
    QPushButton* reroll = toolButton(zh(u8"重掷"), zh(u8"换一个随机种子并重建当前场景"), side);
    QPushButton* fit = toolButton(zh(u8"适应"), "F", side);
    QPushButton* clearButton = toolButton(zh(u8"清空"), "C", side);
    buttons->addWidget(m_pause, 0, 0);
    buttons->addWidget(reset, 0, 1);
    buttons->addWidget(reroll, 0, 2);
    buttons->addWidget(fit, 1, 0);
    buttons->addWidget(clearButton, 1, 1);
    sideLayout->addLayout(buttons);
    sideLayout->addWidget(rule(side));

    sideLayout->addWidget(sectionLabel(zh(u8"物理"), side));
    QGridLayout* physics = new QGridLayout;
    physics->setColumnStretch(1, 1);
    physics->setHorizontalSpacing(8);
    physics->setVerticalSpacing(2);
    SliderLine gravity = makeSlider(physics, 0, side, zh(u8"引力"),
        zh(u8"牛顿引力强度。加大后轨道更快、系统更紧。"), 10, 300, 100);
    SliderLine soft = makeSlider(physics, 1, side, zh(u8"软化"),
        zh(u8"近距平滑长度。为零时是纯牛顿力，太小会让紧交会变得很硬。"), 0, 300, 50);
    SliderLine theta = makeSlider(physics, 2, side, zh(u8"开角"),
        zh(u8"Barnes-Hut 的 θ。越小越接近直接求和，越大越快，能量漂移也更明显。"), 15, 130, 72);
    SliderLine time = makeSlider(physics, 3, side, zh(u8"快进"),
        zh(u8"相对真实时间的仿真倍率。方括号键可以微调。"), 5, 400, 100);
    m_gravity = gravity.slider;
    m_gravValue = gravity.value;
    m_soft = soft.slider;
    m_softValue = soft.value;
    m_theta = theta.slider;
    m_thetaValue = theta.value;
    m_time = time.slider;
    m_timeValue = time.value;
    sideLayout->addLayout(physics);

    sideLayout->addWidget(sectionLabel(zh(u8"交互"), side));
    QGridLayout* tools = new QGridLayout;
    tools->setColumnStretch(1, 1);
    tools->setHorizontalSpacing(8);
    tools->setVerticalSpacing(2);
    SliderLine brush = makeSlider(tools, 0, side, zh(u8"画笔"),
        zh(u8"左键拖出的新星质量。拖拽的是速度，不是一段位移。"), 0, 100, 30);
    SliderLine trail = makeSlider(tools, 1, side, zh(u8"轨迹"),
        zh(u8"保留的历史点数。星体很多时只会给一部分星画较短的轨迹。"), 8, 400, 320);
    m_brush = brush.slider;
    m_brushValue = brush.value;
    m_trail = trail.slider;
    m_trailValue = trail.value;
    sideLayout->addLayout(tools);

    m_collision = new QComboBox(side);
    m_collision->addItem(zh(u8"碰撞：关闭"));
    m_collision->addItem(zh(u8"碰撞：并合"));
    m_collision->addItem(zh(u8"碰撞：弹性"));
    m_collision->setToolTip(zh(u8"并合守恒动量。弹性碰撞的恢复系数是 0.9。"));
    sideLayout->addWidget(m_collision);

    m_trailBox = new QCheckBox(zh(u8"轨迹"), side);
    m_trailBox->setChecked(true);
    m_speedBox = new QCheckBox(zh(u8"按速度着色"), side);
    m_speedBox->setToolTip(zh(u8"慢的偏蓝，快的偏金。"));
    m_directBox = new QCheckBox(zh(u8"精确直接求和"), side);
    m_directBox->setToolTip(zh(u8"关闭树近似，所有星对两两计算。星体很多时会变慢。"));
    sideLayout->addWidget(m_trailBox);
    sideLayout->addWidget(m_speedBox);
    sideLayout->addWidget(m_directBox);
    sideLayout->addWidget(rule(side));

    sideLayout->addWidget(sectionLabel(zh(u8"诊断"), side));
    QGridLayout* stats = new QGridLayout;
    stats->setColumnStretch(1, 1);
    stats->setHorizontalSpacing(8);
    stats->setVerticalSpacing(2);
    m_bodies = makeStat(stats, 0, side, zh(u8"星体"));
    m_timeLabel = makeStat(stats, 1, side, zh(u8"时间"));
    m_method = makeStat(stats, 2, side, zh(u8"方法"));
    m_ke = makeStat(stats, 3, side, zh(u8"动能"));
    m_pe = makeStat(stats, 4, side, zh(u8"势能"));
    m_etot = makeStat(stats, 5, side, zh(u8"总能量"));
    sideLayout->addLayout(stats);
    m_etot->setToolTip(zh(u8"少体轨道应接近水平。Barnes-Hut 会有缓慢漂移，帧率显示在星图左上角。"));

    m_series = new QLineSeries;
    QPen seriesPen(QColor(143, 211, 255));
    seriesPen.setWidthF(1.7);
    m_series->setPen(seriesPen);
    m_chart = new QChart;
    m_chart->addSeries(m_series);
    m_chart->legend()->hide();
    m_chart->setAnimationOptions(QChart::NoAnimation);
    m_chart->setDropShadowEnabled(false);
    m_chart->setBackgroundVisible(true);
    m_chart->setBackgroundBrush(QBrush(QColor(18, 24, 38)));
    m_chart->setBackgroundRoundness(0);
    m_chart->setPlotAreaBackgroundVisible(true);
    m_chart->setPlotAreaBackgroundBrush(QBrush(QColor(18, 24, 38)));
    m_chart->setMargins(QMargins(4, 4, 4, 4));
    m_axisX = new QValueAxis;
    m_axisY = new QValueAxis;
    m_axisX->setLabelFormat("%g");
    m_axisY->setLabelFormat("%g");
    m_axisX->setTickCount(4);
    m_axisY->setTickCount(4);
    m_axisX->setTitleVisible(false);
    m_axisY->setTitleVisible(false);
    m_axisX->setLabelsVisible(true);
    m_axisY->setLabelsVisible(true);
    m_axisX->setLabelsColor(QColor(142, 160, 184));
    m_axisY->setLabelsColor(QColor(142, 160, 184));
    m_axisX->setGridLineColor(QColor(255, 255, 255, 22));
    m_axisY->setGridLineColor(QColor(255, 255, 255, 22));
    m_axisX->setLinePen(QPen(QColor(255, 255, 255, 40)));
    m_axisY->setLinePen(QPen(QColor(255, 255, 255, 40)));
    QFont axisFont("Consolas", 8);
    m_axisX->setLabelsFont(axisFont);
    m_axisY->setLabelsFont(axisFont);
    m_axisX->setRange(0, 1);
    m_axisY->setRange(-1, 1);
    m_chart->addAxis(m_axisX, Qt::AlignBottom);
    m_chart->addAxis(m_axisY, Qt::AlignLeft);
    m_series->attachAxis(m_axisX);
    m_series->attachAxis(m_axisY);
    m_chartView = new QChartView(m_chart, side);
    m_chartView->setRenderHint(QPainter::Antialiasing, true);
    m_chartView->setFrameShape(QFrame::NoFrame);
    m_chartView->setFixedHeight(112);
    m_chartView->setBackgroundBrush(QBrush(QColor(18, 24, 38)));
    sideLayout->addWidget(m_chartView);

    sideLayout->addWidget(sectionLabel(zh(u8"选中"), side));
    QGridLayout* selected = new QGridLayout;
    selected->setColumnStretch(1, 1);
    selected->setHorizontalSpacing(8);
    selected->setVerticalSpacing(2);
    m_selId = makeStat(selected, 0, side, zh(u8"编号"));
    m_selMass = makeStat(selected, 1, side, zh(u8"质量"));
    m_selSpeed = makeStat(selected, 2, side, zh(u8"速率"));
    m_selPos = makeStat(selected, 3, side, zh(u8"位置"));
    sideLayout->addLayout(selected);

    sideLayout->addStretch(1);

    QScrollArea* scroll = new QScrollArea(central);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(side);
    scroll->setMinimumWidth(332);
    scroll->setMaximumWidth(360);
    QPalette scrollPal = scroll->viewport()->palette();
    scrollPal.setColor(QPalette::Window, QColor(18, 24, 38));
    scrollPal.setColor(QPalette::Base, QColor(18, 24, 38));
    scroll->viewport()->setPalette(scrollPal);
    scroll->viewport()->setAutoFillBackground(true);

    QHBoxLayout* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    row->addWidget(m_view, 1);
    row->addWidget(scroll);
    outer->addLayout(row, 1);
    setCentralWidget(central);

    statusBar()->setSizeGripEnabled(true);
    statusBar()->showMessage(zh(u8"左键拖拽抛射  ·  拖星改速度  ·  右键平移  ·  滚轮缩放  ·  双击跟踪  ·  Shift 删除  ·  空格暂停  ·  F 适应  ·  R 重置  ·  1-6 场景"));
    QLabel* badge = new QLabel(m_tests.ok()
        ? zh(u8"自检通过 %1").arg(m_tests.passed)
        : zh(u8"自检失败 %1").arg(m_tests.failed), this);
    badge->setObjectName(m_tests.ok() ? "badgeOk" : "badgeBad");
    statusBar()->addPermanentWidget(badge);

    m_timer = new QTimer(this);
    m_timer->setTimerType(Qt::PreciseTimer);

    connect(reset, &QPushButton::clicked, this, [this]() { reloadPreset(m_sim.preset()); });
    connect(reroll, &QPushButton::clicked, this, [this]() {
        std::random_device device;
        m_seed = device();
        reloadPreset(m_sim.preset());
    });
    connect(fit, &QPushButton::clicked, this, [this]() { m_view->frameAll(); });
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        m_sim.clearBodies();
        m_view->clearTrails();
        m_view->clearSelection();
        clearEnergy();
        updateReadouts();
    });
}

void MainWindow::connectUi()
{
    connect(m_timer, &QTimer::timeout, this, [this]() { onTick(); });
    connect(m_preset, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (m_reloading || index < 0)
            return;
        reloadPreset(Preset(m_preset->itemData(index).toInt()));
    });
    connect(m_pause, &QPushButton::toggled, this, [this](bool paused) {
        m_paused = paused;
        m_pause->setText(paused ? zh(u8"继续") : zh(u8"暂停"));
    });
    connect(m_gravity, &QSlider::valueChanged, this, [this](int value) {
        m_sim.setGravity(value / 100.0);
        m_gravValue->setText(QString::number(value / 100.0, 'f', 2));
    });
    connect(m_soft, &QSlider::valueChanged, this, [this](int value) {
        m_sim.setSoftening(value / 1000.0);
        m_softValue->setText(QString::number(value / 1000.0, 'f', 3));
    });
    connect(m_theta, &QSlider::valueChanged, this, [this](int value) {
        m_sim.setTheta(value / 100.0);
        m_thetaValue->setText(QString::number(value / 100.0, 'f', 2));
    });
    connect(m_time, &QSlider::valueChanged, this, [this](int value) {
        m_timeScale = value / 100.0;
        m_timeValue->setText(QString::number(m_timeScale, 'f', 2));
    });
    connect(m_brush, &QSlider::valueChanged, this, [this](int value) {
        double mass = brushMassFromSlider(value);
        m_view->setBrushMass(mass);
        m_brushValue->setText(QString::number(mass, 'f', 2));
    });
    connect(m_trail, &QSlider::valueChanged, this, [this](int value) {
        m_view->setTrailLength(value);
        m_trailValue->setText(QString::number(value));
    });
    connect(m_collision, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (m_reloading)
            return;
        CollisionMode mode = CollisionMode::None;
        if (index == 1) mode = CollisionMode::Merge;
        else if (index == 2) mode = CollisionMode::Bounce;
        m_sim.setCollisionMode(mode);
    });
    connect(m_trailBox, &QCheckBox::toggled, m_view, &Viewport::setTrailsEnabled);
    connect(m_speedBox, &QCheckBox::toggled, m_view, &Viewport::setColorBySpeed);
    connect(m_directBox, &QCheckBox::toggled, this, [this](bool direct) {
        m_sim.setSolver(direct ? SolverMode::Direct : SolverMode::Auto);
    });
    connect(m_view, &Viewport::selectionChanged, this, [this](int) { updateReadouts(); });

    auto bind = [this](const QKeySequence& key, const std::function<void()>& fn) {
        QShortcut* shortcut = new QShortcut(key, this);
        shortcut->setContext(Qt::WindowShortcut);
        connect(shortcut, &QShortcut::activated, this, fn);
    };
    bind(QKeySequence(Qt::Key_Space), [this]() { m_pause->click(); });
    bind(QKeySequence(Qt::Key_F), [this]() { m_view->frameAll(); });
    bind(QKeySequence(Qt::Key_R), [this]() { reloadPreset(m_sim.preset()); });
    bind(QKeySequence(Qt::Key_C), [this]() {
        m_sim.clearBodies();
        m_view->clearTrails();
        m_view->clearSelection();
        clearEnergy();
        updateReadouts();
    });
    bind(QKeySequence(Qt::Key_Delete), [this]() { m_view->deleteSelected(); });
    bind(QKeySequence(Qt::Key_Backspace), [this]() { m_view->deleteSelected(); });
    bind(QKeySequence(Qt::Key_Escape), [this]() {
        m_view->clearSelection();
        m_view->unfollow();
    });
    bind(QKeySequence(Qt::Key_F11), [this]() {
        if (isFullScreen()) showNormal();
        else showFullScreen();
    });
    bind(QKeySequence(Qt::Key_BracketLeft), [this]() { m_time->setValue(m_time->value() - 10); });
    bind(QKeySequence(Qt::Key_BracketRight), [this]() { m_time->setValue(m_time->value() + 10); });
    for (int i = 0; i < m_preset->count(); ++i) {
        bind(QKeySequence(Qt::Key_1 + i), [this, i]() { m_preset->setCurrentIndex(i); });
    }

    m_view->setBrushMass(brushMassFromSlider(m_brush->value()));
    m_view->setTrailLength(m_trail->value());
    m_view->setTrailsEnabled(m_trailBox->isChecked());
    m_view->setColorBySpeed(m_speedBox->isChecked());
    updateSliderLabels();
}

void MainWindow::reloadPreset(Preset preset)
{
    if (m_reloading)
        return;
    m_reloading = true;
    m_sim.loadPreset(preset, m_seed);
    m_view->clearTrails();
    m_view->clearSelection();
    clearEnergy();
    syncControls();
    if (m_shown)
        m_view->frameAll();
    else
        m_view->requestFrame();
    updateReadouts();
    m_reloading = false;
}

void MainWindow::syncControls()
{
    QSignalBlocker blockPreset(m_preset);
    QSignalBlocker blockGravity(m_gravity);
    QSignalBlocker blockSoft(m_soft);
    QSignalBlocker blockTheta(m_theta);
    QSignalBlocker blockCollision(m_collision);

    int index = m_preset->findData(int(m_sim.preset()));
    if (index >= 0)
        m_preset->setCurrentIndex(index);
    m_blurb->setText(blurbFor(m_sim.preset()));
    m_gravity->setValue(int(std::lround(m_sim.gravity() * 100.0)));
    m_soft->setValue(int(std::lround(m_sim.softening() * 1000.0)));
    m_theta->setValue(int(std::lround(m_sim.theta() * 100.0)));
    int collision = 0;
    if (m_sim.collisionMode() == CollisionMode::Merge) collision = 1;
    else if (m_sim.collisionMode() == CollisionMode::Bounce) collision = 2;
    m_collision->setCurrentIndex(collision);
    updateSliderLabels();
}

void MainWindow::updateSliderLabels()
{
    m_gravValue->setText(QString::number(m_gravity->value() / 100.0, 'f', 2));
    m_softValue->setText(QString::number(m_soft->value() / 1000.0, 'f', 3));
    m_thetaValue->setText(QString::number(m_theta->value() / 100.0, 'f', 2));
    m_timeValue->setText(QString::number(m_time->value() / 100.0, 'f', 2));
    m_brushValue->setText(QString::number(brushMassFromSlider(m_brush->value()), 'f', 2));
    m_trailValue->setText(QString::number(m_trail->value()));
}

void MainWindow::updateReadouts()
{
    m_bodies->setText(QString::number(m_sim.bodyCount()));
    m_timeLabel->setText(QString::number(m_sim.time(), 'f', 2));
    if (m_sim.willUseTree())
        m_method->setText(QString("Barnes-Hut  %1").arg(m_sim.nodeCount()));
    else
        m_method->setText(QStringLiteral("Direct N^2"));
    static int energyGate = 0;
    static double cachedKe = 0.0;
    static double cachedPe = 0.0;
    if (m_paused || (energyGate++ % 3) == 0) {
        cachedKe = m_sim.kinetic();
        cachedPe = m_sim.potential();
    }
    m_ke->setText(compactNumber(cachedKe));
    m_pe->setText(compactNumber(cachedPe));
    m_etot->setText(compactNumber(cachedKe + cachedPe));
    m_etot->setToolTip(zh(u8"种子 %1").arg(m_seed));

    const Body* body = m_sim.find(m_view->selectedId());
    if (!body) {
        m_selId->setText(QStringLiteral("--"));
        m_selMass->setText(QStringLiteral("--"));
        m_selSpeed->setText(QStringLiteral("--"));
        m_selPos->setText(QStringLiteral("--"));
        return;
    }
    m_selId->setText(QString("#%1").arg(body->id));
    m_selMass->setText(QString::number(body->mass, 'f', 3));
    m_selSpeed->setText(QString::number(vecLen(body->vx, body->vy), 'f', 3));
    m_selPos->setText(QString("(%1, %2)").arg(body->x, 0, 'f', 2).arg(body->y, 0, 'f', 2));
}

void MainWindow::sampleEnergy()
{
    double total = m_sim.kinetic() + m_sim.potential();
    if (!isFinite(total))
        return;
    m_energy.append(QPointF(m_sim.time(), total));
    if (m_energy.size() > 260)
        m_energy.remove(0, m_energy.size() - 260);
    m_series->replace(m_energy);
    if (m_energy.size() < 2)
        return;
    double minY = m_energy[0].y();
    double maxY = minY;
    for (int i = 1; i < m_energy.size(); ++i) {
        minY = std::min(minY, m_energy[i].y());
        maxY = std::max(maxY, m_energy[i].y());
    }
    double pad = std::max(1.0e-3, (maxY - minY) * 0.16);
    m_axisY->setRange(minY - pad, maxY + pad);
    m_axisX->setRange(m_energy.first().x(), m_energy.last().x());
}

void MainWindow::clearEnergy()
{
    m_energy.clear();
    if (m_series)
        m_series->clear();
    if (m_axisX) m_axisX->setRange(0, 1);
    if (m_axisY) m_axisY->setRange(-1, 1);
    m_sampleTick = 0;
}

int MainWindow::substepCap() const
{
    int count = m_sim.bodyCount();
    if (count > 700) return 4;
    if (count > 280) return 8;
    if (count > 80) return 14;
    return 48;
}

void MainWindow::onTick()
{
    double sec = m_clock.restart() / 1000.0;
    if (sec < 1.0e-4) sec = 1.0e-4;
    if (sec > 0.05) sec = 0.05;
    double instant = 1.0 / sec;
    if (m_fps <= 0.0) m_fps = instant;
    else m_fps += (instant - m_fps) * 0.12;

    if (!m_paused) {
        double step = m_sim.recommendedStep();
        if (!(step > 1.0e-8))
            step = 1.0e-3;
        int steps = int(std::floor(sec * m_timeScale / step));
        int cap = substepCap();
        if (steps < 1) steps = 1;
        if (steps > cap) steps = cap;
        for (int i = 0; i < steps; ++i)
            m_sim.step(step);
        ++m_sampleTick;
        if ((m_sampleTick % 4) == 0)
            sampleEnergy();
    }
    m_view->setOverlay(m_fps, !m_paused, sec);
    m_view->afterPhysics(!m_paused);
    updateReadouts();
}

void MainWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    if (!m_shown) {
        m_shown = true;
        applyDarkTitleBar();
        m_view->setFocus();
        if (!m_smoke && !m_tests.ok()) {
            QTimer::singleShot(0, this, [this]() {
                QMessageBox box(this);
                box.setIcon(QMessageBox::Warning);
                box.setWindowTitle(zh(u8"物理自检"));
                box.setText(zh(u8"有 %1 项物理自检没有通过。场景仍可运行。").arg(m_tests.failed));
                box.setDetailedText(QString::fromUtf8(m_tests.text.c_str()));
                box.exec();
            });
        }
    }
}

void MainWindow::applyDarkTitleBar()
{
    if (m_smoke)
        return;
    HWND hwnd = reinterpret_cast<HWND>(winId());
    BOOL on = TRUE;
    const DWORD kDarkMode = 20;
    const DWORD kDarkModeOld = 19;
    if (FAILED(DwmSetWindowAttribute(hwnd, kDarkMode, &on, sizeof(on))))
        DwmSetWindowAttribute(hwnd, kDarkModeOld, &on, sizeof(on));
}

void MainWindow::runSmoke()
{
    QApplication::processEvents();
    resize(1360, 860);
    QApplication::processEvents();
    m_view->frameAll();
    QElapsedTimer clock;
    clock.start();
    for (int frame = 0; frame < 70; ++frame) {
        double step = m_sim.recommendedStep();
        for (int i = 0; i < 6; ++i)
            m_sim.step(step);
        if ((frame % 4) == 0)
            sampleEnergy();
        m_view->setOverlay(60.0, true, 1.0 / 60.0);
        m_view->afterPhysics(true);
        m_view->repaint();
    }
    updateReadouts();
    QApplication::processEvents();
    QImage image = grab().toImage();
    const QString path = QDir::current().filePath("smoke.png");
    const bool saved = !image.isNull() && image.save(path);
    QFile file(QDir::current().filePath("smoke.log"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QTextStream stream(&file);
        stream.setCodec("UTF-8");
        stream << "saved=" << (saved ? "yes" : "no") << "\n";
        stream << "path=" << path << "\n";
        stream << "w=" << image.width() << " h=" << image.height() << "\n";
        stream << "bytes=" << image.byteCount() << "\n";
        stream << "bodies=" << m_sim.bodyCount() << "\n";
        stream << "time=" << m_sim.time() << "\n";
        stream << "nodes=" << m_sim.nodeCount() << "\n";
        stream << "ms=" << clock.elapsed() << "\n";
    }
    const bool ok = saved && image.width() > 200 && m_sim.bodyCount() > 10;
    qApp->exit(ok ? 0 : 2);
}

}
