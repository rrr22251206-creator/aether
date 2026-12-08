#pragma once

#include "Simulation.h"

#include <QImage>
#include <QPoint>
#include <QPointF>
#include <QPolygonF>
#include <QWidget>

#include <unordered_map>
#include <vector>

class QEvent;
class QMouseEvent;
class QPainter;
class QPaintEvent;
class QResizeEvent;
class QShowEvent;
class QWheelEvent;

namespace aether {

class Viewport : public QWidget {
    Q_OBJECT
public:
    explicit Viewport(Simulation* simulation, QWidget* parent = nullptr);

    void afterPhysics(bool moved);
    void setOverlay(double fps, bool running, double dt);
    void frameAll();
    void requestFrame();
    void clearTrails();
    void clearSelection();
    void deleteSelected();
    void unfollow();
    void setBrushMass(double mass);
    void setTrailsEnabled(bool enabled);
    void setTrailLength(int length);
    void setColorBySpeed(bool enabled);
    int selectedId() const { return m_selected; }

signals:
    void selectionChanged(int id);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    enum class DragMode { None, Pan, Spawn, Sling };

    struct Star {
        double x = 0;
        double y = 0;
        double depth = 1;
        int r = 220;
        int g = 228;
        int b = 245;
        int a = 120;
        int size = 1;
    };

    struct Trail {
        QPolygonF pts;
        uint32_t color = 0xffffffffu;
    };

    void buildStars();
    void applyFrame();
    void recordTrails();
    void updateSpeedRef();
    int pick(const QPoint& screen) const;
    QPointF screenToWorld(const QPointF& screen) const;
    QPointF worldToScreen(double x, double y) const;
    bool inView(const QPointF& screen, double margin) const;
    uint32_t packedColor(const Body& body) const;

    void paintBackdrop(QPainter& painter);
    void paintTrails(QPainter& painter);
    void paintBodies(QPainter& painter);
    void paintPreview(QPainter& painter);
    void paintVignette(QPainter& painter);
    void paintHud(QPainter& painter);

    Simulation* m_sim = nullptr;
    std::vector<Star> m_stars;
    std::unordered_map<int, Trail> m_trails;
    QImage m_vignette;

    double m_camX = 0;
    double m_camY = 0;
    double m_zoom = 40;
    double m_brushMass = 0.4;
    double m_fling = 1.2;
    double m_anim = 0;
    double m_fps = 0;
    double m_speedRef = 1;
    int m_selected = -1;
    int m_hover = -1;
    int m_followId = -1;
    int m_trailLength = 320;
    int m_trailTick = 0;
    bool m_trailsOn = true;
    bool m_colorBySpeed = false;
    bool m_running = true;
    bool m_needFrame = true;
    DragMode m_drag = DragMode::None;
    QPointF m_anchorWorld;
    QPoint m_pressScreen;
    QPoint m_dragCurrent;
    QPoint m_lastPan;
};

}
