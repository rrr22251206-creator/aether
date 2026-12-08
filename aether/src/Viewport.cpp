#include "Viewport.h"

#include "Color.h"
#include "MathUtil.h"
#include "Text.h"

#include <QEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <QRadialGradient>
#include <QStringList>
#include <QResizeEvent>
#include <QShowEvent>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <random>
#include <unordered_set>

namespace aether {
namespace {

void drawArrow(QPainter& painter, const QPointF& from, const QPointF& to, const QColor& color)
{
    QPen pen(color);
    pen.setCosmetic(true);
    pen.setWidthF(1.4);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawLine(from, to);
    QPointF delta = to - from;
    double len = std::sqrt(delta.x() * delta.x() + delta.y() * delta.y());
    if (len < 8.0)
        return;
    QPointF u = delta / len;
    QPointF n(-u.y(), u.x());
    QPointF left = to - u * 9.0 + n * 3.6;
    QPointF right = to - u * 9.0 - n * 3.6;
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    QPolygonF head;
    head << to << left << right;
    painter.drawPolygon(head);
}

QColor qcolor(uint32_t packed)
{
    return QColor::fromRgba(packed);
}

}

Viewport::Viewport(Simulation* simulation, QWidget* parent)
    : QWidget(parent), m_sim(simulation)
{
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAutoFillBackground(false);
    setMouseTracking(true);
    setFocusPolicy(Qt::WheelFocus);
    setCursor(Qt::CrossCursor);
    setMinimumSize(480, 360);
    buildStars();
}

void Viewport::buildStars()
{
    std::mt19937 rng(20260328u);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    m_stars.resize(190);
    for (int i = 0; i < int(m_stars.size()); ++i) {
        Star& star = m_stars[i];
        star.x = unit(rng);
        star.y = unit(rng);
        star.depth = 0.15 + 0.85 * unit(rng);
        star.a = 48 + int(unit(rng) * 150.0);
        star.size = unit(rng) > 0.9 ? 2 : 1;
        if (unit(rng) > 0.84) {
            star.r = 255;
            star.g = 226;
            star.b = 196;
        } else {
            star.r = 206;
            star.g = 220;
            star.b = 246;
        }
    }
}

void Viewport::setBrushMass(double mass) { m_brushMass = std::max(0.02, mass); }
void Viewport::setTrailsEnabled(bool enabled)
{
    m_trailsOn = enabled;
    if (!enabled)
        m_trails.clear();
    update();
}
void Viewport::setTrailLength(int length)
{
    m_trailLength = std::max(0, length);
    update();
}
void Viewport::setColorBySpeed(bool enabled)
{
    m_colorBySpeed = enabled;
    update();
}

void Viewport::requestFrame() { m_needFrame = true; }

void Viewport::frameAll()
{
    m_followId = -1;
    m_needFrame = true;
    applyFrame();
}

void Viewport::applyFrame()
{
    if (!m_needFrame || !isVisible() || width() < 40 || height() < 40)
        return;
    double minX = 0, minY = 0, maxX = 0, maxY = 0;
    if (!m_sim->bounds(minX, minY, maxX, maxY)) {
        m_needFrame = false;
        return;
    }
    m_camX = 0.5 * (minX + maxX);
    m_camY = 0.5 * (minY + maxY);
    double spanX = std::max(0.25, maxX - minX);
    double spanY = std::max(0.25, maxY - minY);
    double zx = width() * 0.78 / spanX;
    double zy = height() * 0.78 / spanY;
    m_zoom = clampValue(std::min(zx, zy), 0.02, 500.0);
    m_needFrame = false;
    update();
}

void Viewport::clearTrails()
{
    m_trails.clear();
    update();
}

void Viewport::clearSelection()
{
    if (m_selected < 0)
        return;
    m_selected = -1;
    emit selectionChanged(-1);
    update();
}

void Viewport::deleteSelected()
{
    if (m_selected < 0)
        return;
    int id = m_selected;
    m_sim->removeBody(id);
    m_trails.erase(id);
    m_selected = -1;
    if (m_followId == id)
        m_followId = -1;
    emit selectionChanged(-1);
    update();
}

void Viewport::unfollow()
{
    m_followId = -1;
    update();
}

void Viewport::setOverlay(double fps, bool running, double dt)
{
    m_fps = fps;
    m_running = running;
    m_anim += dt;
}

void Viewport::updateSpeedRef()
{
    double sum = 0.0;
    int count = 0;
    for (const Body& body : m_sim->bodies()) {
        sum += body.vx * body.vx + body.vy * body.vy;
        ++count;
    }
    if (count > 0)
        m_speedRef = std::sqrt(sum / double(count)) * 1.7;
    if (m_speedRef < 0.2)
        m_speedRef = 0.2;
}

void Viewport::afterPhysics(bool moved)
{
    if (m_selected >= 0 && m_sim->find(m_selected) == nullptr) {
        m_selected = -1;
        emit selectionChanged(-1);
    }
    if (m_followId >= 0) {
        if (const Body* body = m_sim->find(m_followId)) {
            m_camX = body->x;
            m_camY = body->y;
        } else {
            m_followId = -1;
        }
    }
    updateSpeedRef();
    if (moved)
        recordTrails();
    update();
}

void Viewport::recordTrails()
{
    const std::vector<Body>& bodies = m_sim->bodies();
    if (!m_trailsOn || m_trailLength < 2) {
        m_trails.clear();
        return;
    }
    ++m_trailTick;
    const int count = int(bodies.size());
    const bool appendNow = count <= 40 || (m_trailTick % 2) == 0;
    int cap = m_trailLength;
    if (count > 40)
        cap = std::min(cap, 22);
    int stride = 1;
    if (count > 240) stride = 3;
    else if (count > 90) stride = 2;

    std::unordered_set<int> live;
    live.reserve(bodies.size());
    for (const Body& body : bodies)
        live.insert(body.id);

    if (appendNow && cap >= 2) {
        for (const Body& body : bodies) {
            bool keep = body.mass >= 0.5 || (stride <= 1) || (body.id % stride) == 0;
            if (!keep)
                continue;
            Trail& trail = m_trails[body.id];
            trail.color = packedColor(body);
            trail.pts.append(QPointF(body.x, body.y));
            if (trail.pts.size() > cap)
                trail.pts.remove(0, trail.pts.size() - cap);
        }
    }

    for (std::unordered_map<int, Trail>::iterator it = m_trails.begin(); it != m_trails.end(); ) {
        if (live.find(it->first) == live.end())
            it = m_trails.erase(it);
        else
            ++it;
    }
}

uint32_t Viewport::packedColor(const Body& body) const
{
    if (!m_colorBySpeed)
        return body.color;
    double speed = vecLen(body.vx, body.vy);
    double t = clampValue(speed / std::max(0.25, m_speedRef), 0.0, 1.0);
    return hsvColor(210.0 - 200.0 * t, 0.70 - 0.22 * t, 0.92);
}

int Viewport::pick(const QPoint& screen) const
{
    const std::vector<Body>& bodies = m_sim->bodies();
    int best = -1;
    double bestD = 1.0e9;
    for (int i = int(bodies.size()) - 1; i >= 0; --i) {
        const Body& body = bodies[i];
        QPointF at = worldToScreen(body.x, body.y);
        double dx = at.x() - screen.x();
        double dy = at.y() - screen.y();
        double dist = std::sqrt(dx * dx + dy * dy);
        double rad = std::max(12.0, body.radius * m_zoom + 4.0);
        if (dist <= rad && dist < bestD) {
            bestD = dist;
            best = body.id;
        }
    }
    return best;
}

QPointF Viewport::screenToWorld(const QPointF& screen) const
{
    return QPointF((screen.x() - width() * 0.5) / m_zoom + m_camX,
                   (screen.y() - height() * 0.5) / m_zoom + m_camY);
}

QPointF Viewport::worldToScreen(double x, double y) const
{
    return QPointF((x - m_camX) * m_zoom + width() * 0.5,
                   (y - m_camY) * m_zoom + height() * 0.5);
}

bool Viewport::inView(const QPointF& screen, double margin) const
{
    return screen.x() >= -margin && screen.y() >= -margin
        && screen.x() <= width() + margin && screen.y() <= height() + margin;
}

void Viewport::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    paintBackdrop(painter);
    paintTrails(painter);
    paintBodies(painter);
    paintPreview(painter);
    paintVignette(painter);
    paintHud(painter);
}

void Viewport::paintBackdrop(QPainter& painter)
{
    QLinearGradient bg(0, 0, 0, height());
    bg.setColorAt(0.0, QColor(6, 9, 16));
    bg.setColorAt(0.55, QColor(10, 16, 28));
    bg.setColorAt(1.0, QColor(7, 11, 20));
    painter.setPen(Qt::NoPen);
    painter.setBrush(bg);
    painter.fillRect(rect(), bg);

    const double w = width();
    const double h = height();
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    for (const Star& star : m_stars) {
        double x = std::fmod(star.x * w * 1.5 - m_camX * star.depth * 8.0, w);
        double y = std::fmod(star.y * h * 1.5 - m_camY * star.depth * 8.0, h);
        if (x < 0.0) x += w;
        if (y < 0.0) y += h;
        painter.setBrush(QColor(star.r, star.g, star.b, star.a));
        painter.drawEllipse(QPointF(x, y), star.size, star.size);
    }

    painter.setCompositionMode(QPainter::CompositionMode_Plus);
    QRadialGradient cool(w * 0.30 - m_camX * 1.4, h * 0.38 - m_camY * 1.4, std::max(w, h) * 0.5);
    cool.setColorAt(0.0, QColor(48, 78, 150, 20));
    cool.setColorAt(1.0, QColor(0, 0, 0, 0));
    painter.setBrush(cool);
    painter.drawRect(rect());
    QRadialGradient warm(w * 0.78 - m_camX * 1.1, h * 0.72 - m_camY * 1.1, std::max(w, h) * 0.42);
    warm.setColorAt(0.0, QColor(120, 64, 32, 16));
    warm.setColorAt(1.0, QColor(0, 0, 0, 0));
    painter.setBrush(warm);
    painter.drawRect(rect());
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
}

void Viewport::paintTrails(QPainter& painter)
{
    painter.setCompositionMode(QPainter::CompositionMode_Plus);
    painter.setBrush(Qt::NoBrush);
    for (std::unordered_map<int, Trail>::const_iterator it = m_trails.begin(); it != m_trails.end(); ++it) {
        const QPolygonF& poly = it->second.pts;
        if (poly.size() < 2)
            continue;
        QColor color = qcolor(it->second.color);
        QPolygonF screen;
        screen.reserve(poly.size());
        for (int i = 0; i < poly.size(); ++i)
            screen.append(worldToScreen(poly[i].x(), poly[i].y()));
        QPen pen(QColor(color.red(), color.green(), color.blue(), 78));
        pen.setCosmetic(true);
        pen.setWidthF(1.25);
        painter.setPen(pen);
        painter.drawPolyline(screen);
        if (screen.size() > 6) {
            QPolygonF head;
            for (int i = screen.size() - 6; i < screen.size(); ++i)
                head.append(screen[i]);
            QPen hot(QColor(color.red(), color.green(), color.blue(), 150));
            hot.setCosmetic(true);
            hot.setWidthF(1.6);
            painter.setPen(hot);
            painter.drawPolyline(head);
        }
    }
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
}

void Viewport::paintBodies(QPainter& painter)
{
    const std::vector<Body>& bodies = m_sim->bodies();
    painter.setCompositionMode(QPainter::CompositionMode_Plus);
    painter.setPen(Qt::NoPen);
    for (const Body& body : bodies) {
        QPointF at = worldToScreen(body.x, body.y);
        if (!inView(at, 80))
            continue;
        double sr = body.radius * m_zoom;
        if (sr < 2.3 && body.mass < 0.5)
            continue;
        double glowR = std::max(sr * 5.2, 9.0);
        QColor color = qcolor(packedColor(body));
        QColor core = color;
        core.setAlpha(175);
        QColor mid = color;
        mid.setAlpha(70);
        QColor edge(color.red(), color.green(), color.blue(), 0);
        QRadialGradient glow(at, glowR);
        glow.setColorAt(0.0, core);
        glow.setColorAt(0.32, mid);
        glow.setColorAt(1.0, edge);
        painter.setBrush(glow);
        painter.drawEllipse(at, glowR, glowR);
    }

    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    for (const Body& body : bodies) {
        QPointF at = worldToScreen(body.x, body.y);
        if (!inView(at, 16))
            continue;
        double sr = std::max(body.radius * m_zoom, 1.25);
        QColor color = qcolor(packedColor(body));
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(at, sr, sr);
        if (sr > 2.4) {
            painter.setBrush(QColor(255, 255, 255, 210));
            painter.drawEllipse(at, sr * 0.38, sr * 0.38);
        }
    }

    QPointF origin = worldToScreen(0.0, 0.0);
    if (inView(origin, 0)) {
        painter.setPen(QColor(255, 255, 255, 36));
        painter.drawLine(QPointF(origin.x() - 7, origin.y()), QPointF(origin.x() + 7, origin.y()));
        painter.drawLine(QPointF(origin.x(), origin.y() - 7), QPointF(origin.x(), origin.y() + 7));
    }

    auto ring = [&](int id, const QColor& color, double extra, double width) {
        const Body* body = m_sim->find(id);
        if (!body)
            return;
        QPointF at = worldToScreen(body->x, body->y);
        double sr = std::max(body->radius * m_zoom, 1.25) + extra;
        QPen pen(color);
        pen.setCosmetic(true);
        pen.setWidthF(width);
        QVector<qreal> dash;
        dash << 3 << 3;
        pen.setDashPattern(dash);
        pen.setDashOffset(m_anim * 12.0);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(at, sr, sr);
    };
    if (m_hover >= 0 && m_hover != m_selected && m_drag == DragMode::None)
        ring(m_hover, QColor(255, 255, 255, 90), 4.0, 1.0);
    if (m_selected >= 0)
        ring(m_selected, QColor(90, 208, 255, 220), 6.0, 1.45);

    if (m_selected >= 0 && m_drag != DragMode::Sling) {
        if (const Body* body = m_sim->find(m_selected)) {
            QPointF at = worldToScreen(body->x, body->y);
            QPointF tip = worldToScreen(body->x + body->vx * 0.28, body->y + body->vy * 0.28);
            if (vecLen(tip.x() - at.x(), tip.y() - at.y()) > 6.0)
                drawArrow(painter, at, tip, QColor(154, 215, 255, 200));
        }
    }
}

void Viewport::paintPreview(QPainter& painter)
{
    if (m_drag != DragMode::Spawn && m_drag != DragMode::Sling)
        return;
    QPointF anchor = worldToScreen(m_anchorWorld.x(), m_anchorWorld.y());
    QPointF current(m_dragCurrent);
    drawArrow(painter, anchor, current, QColor(255, 197, 109, 230));
    if (m_drag == DragMode::Spawn) {
        double sr = std::max(radiusFromMass(m_brushMass) * m_zoom, 2.0);
        painter.setPen(QPen(QColor(255, 255, 255, 180)));
        painter.setBrush(QColor(255, 255, 255, 36));
        painter.drawEllipse(anchor, sr, sr);
        painter.setPen(QColor(238, 244, 250));
        painter.drawText(anchor + QPointF(sr + 6.0, 4.0), QString::number(m_brushMass, 'f', 2));
    }
    QPointF worldNow = screenToWorld(current);
    double speed = vecLen(worldNow.x() - m_anchorWorld.x(), worldNow.y() - m_anchorWorld.y()) * m_fling;
    painter.setPen(QColor(255, 214, 150));
    painter.drawText(current + QPointF(10.0, -8.0), QString("v %1").arg(speed, 0, 'f', 2));
}

void Viewport::paintVignette(QPainter& painter)
{
    const int w = width();
    const int h = height();
    if (w < 2 || h < 2)
        return;
    if (m_vignette.size() != QSize(w, h)) {
        m_vignette = QImage(w, h, QImage::Format_ARGB32_Premultiplied);
        m_vignette.fill(Qt::transparent);
        QPainter vignettePainter(&m_vignette);
        QRadialGradient shade(w * 0.5, h * 0.5, std::max(w, h) * 0.68);
        shade.setColorAt(0.58, QColor(0, 0, 0, 0));
        shade.setColorAt(1.0, QColor(0, 0, 0, 145));
        vignettePainter.fillRect(m_vignette.rect(), shade);
    }
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.drawImage(0, 0, m_vignette);
}

void Viewport::paintHud(QPainter& painter)
{
    QStringList lines;
    lines << zh(u8"星体  %1").arg(m_sim->bodyCount());
    lines << zh(u8"时间  %1").arg(m_sim->time(), 0, 'f', 2);
    if (m_sim->willUseTree())
        lines << QString("Barnes-Hut  %1").arg(m_sim->nodeCount());
    else
        lines << QString("Direct N^2");
    lines << zh(u8"帧率  %1").arg(m_fps, 0, 'f', 0);
    if (m_followId >= 0)
        lines << zh(u8"跟踪  #%1").arg(m_followId);

    QFont font = painter.font();
    font.setPointSize(10);
    painter.setFont(font);
    QFontMetrics metrics(font);
    int textWidth = 0;
    for (int i = 0; i < lines.size(); ++i)
        textWidth = std::max(textWidth, metrics.width(lines[i]));
    int lineH = metrics.lineSpacing();
    QRect panel(14, 14, textWidth + 22, lineH * lines.size() + 12);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(8, 12, 20, 150));
    painter.drawRoundedRect(panel, 8, 8);
    painter.setPen(QColor(232, 238, 246));
    for (int i = 0; i < lines.size(); ++i) {
        painter.drawText(QRect(panel.left() + 11, panel.top() + 6 + i * lineH,
                               panel.width() - 16, lineH),
                         Qt::AlignLeft | Qt::AlignVCenter, lines[i]);
    }

    if (!m_running) {
        QRect badge(width() - 96, 16, 80, 28);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 186, 96, 36));
        painter.drawRoundedRect(badge, 6, 6);
        painter.setPen(QColor(255, 197, 109));
        painter.drawText(badge, Qt::AlignCenter, zh(u8"已暂停"));
    }

    double world = 90.0 / std::max(m_zoom, 1.0e-6);
    if (world > 0.0 && isFinite(world)) {
        double mag = std::pow(10.0, std::floor(std::log10(world)));
        double norm = world / mag;
        double nice = norm >= 5.0 ? 5.0 : (norm >= 2.0 ? 2.0 : 1.0);
        double length = nice * mag;
        double px = length * m_zoom;
        double x0 = 18.0;
        double y0 = height() - 22.0;
        painter.setPen(QColor(210, 220, 235, 180));
        painter.drawLine(QPointF(x0, y0), QPointF(x0 + px, y0));
        painter.drawLine(QPointF(x0, y0 - 4), QPointF(x0, y0 + 4));
        painter.drawLine(QPointF(x0 + px, y0 - 4), QPointF(x0 + px, y0 + 4));
        painter.drawText(QRectF(x0, y0 - 20.0, std::max(px, 36.0), 16.0),
                         Qt::AlignHCenter | Qt::AlignVCenter,
                         QString::number(length, 'g', 3));
    }
}

void Viewport::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::RightButton || event->button() == Qt::MiddleButton) {
        m_drag = DragMode::Pan;
        m_lastPan = event->pos();
        m_followId = -1;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (event->button() != Qt::LeftButton)
        return;
    if (event->modifiers() & Qt::ShiftModifier) {
        int id = pick(event->pos());
        if (id >= 0) {
            m_sim->removeBody(id);
            m_trails.erase(id);
            if (m_selected == id) {
                m_selected = -1;
                emit selectionChanged(-1);
            }
            if (m_followId == id)
                m_followId = -1;
            update();
        }
        return;
    }

    m_pressScreen = event->pos();
    m_dragCurrent = event->pos();
    int id = pick(event->pos());
    if (id >= 0) {
        m_selected = id;
        emit selectionChanged(id);
        const Body* body = m_sim->find(id);
        m_anchorWorld = body ? QPointF(body->x, body->y) : screenToWorld(event->pos());
        m_drag = DragMode::Sling;
    } else {
        m_anchorWorld = screenToWorld(event->pos());
        m_drag = DragMode::Spawn;
    }
    update();
}

void Viewport::mouseMoveEvent(QMouseEvent* event)
{
    if (m_drag == DragMode::Pan) {
        QPoint delta = event->pos() - m_lastPan;
        m_camX -= delta.x() / m_zoom;
        m_camY -= delta.y() / m_zoom;
        m_lastPan = event->pos();
        m_followId = -1;
        update();
        return;
    }
    if (m_drag == DragMode::Spawn || m_drag == DragMode::Sling) {
        m_dragCurrent = event->pos();
        update();
        return;
    }
    int hover = pick(event->pos());
    if (hover != m_hover) {
        m_hover = hover;
        update();
    }
}

void Viewport::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_drag == DragMode::Pan) {
        m_drag = DragMode::None;
        setCursor(Qt::CrossCursor);
        return;
    }
    if (event->button() != Qt::LeftButton) {
        m_drag = DragMode::None;
        return;
    }
    DragMode drag = m_drag;
    m_drag = DragMode::None;
    if (drag != DragMode::Spawn && drag != DragMode::Sling) {
        update();
        return;
    }
    double pix = vecLen(event->pos().x() - m_pressScreen.x(), event->pos().y() - m_pressScreen.y());
    if (pix >= 6.0) {
        QPointF world = screenToWorld(event->pos());
        double vx = (world.x() - m_anchorWorld.x()) * m_fling;
        double vy = (world.y() - m_anchorWorld.y()) * m_fling;
        if (drag == DragMode::Spawn) {
            int id = m_sim->addBody(m_anchorWorld.x(), m_anchorWorld.y(), vx, vy,
                                    m_brushMass, colorFromId(m_sim->peekNextId()),
                                    radiusFromMass(m_brushMass));
            if (id >= 0) {
                m_selected = id;
                emit selectionChanged(id);
            }
        } else if (m_selected >= 0) {
            m_sim->setVelocity(m_selected, vx, vy);
        }
    }
    update();
}

void Viewport::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_drag = DragMode::None;
    int id = pick(event->pos());
    m_followId = id;
    if (id >= 0) {
        m_selected = id;
        emit selectionChanged(id);
    }
    update();
}

void Viewport::wheelEvent(QWheelEvent* event)
{
    QPoint delta = event->angleDelta();
    if (delta.isNull())
        delta = event->pixelDelta();
    if (delta.y() == 0)
        return;
    double steps = delta.y() / 120.0;
    double factor = std::pow(1.12, steps);
    QPointF before = screenToWorld(event->pos());
    m_zoom = clampValue(m_zoom * factor, 0.02, 500.0);
    QPointF after = screenToWorld(event->pos());
    m_camX += before.x() - after.x();
    m_camY += before.y() - after.y();
    update();
    event->accept();
}

void Viewport::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_vignette = QImage();
    applyFrame();
}

void Viewport::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    applyFrame();
}

void Viewport::leaveEvent(QEvent* event)
{
    QWidget::leaveEvent(event);
    if (m_hover != -1) {
        m_hover = -1;
        update();
    }
}

}
