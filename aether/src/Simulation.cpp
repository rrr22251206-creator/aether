#include "Simulation.h"

#include "Color.h"
#include "MathUtil.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace aether {
namespace {

unsigned long long hashCell(int x, int y)
{
    unsigned int ux = (unsigned int)x;
    unsigned int uy = (unsigned int)y;
    return (unsigned long long)ux << 32 | uy;
}

}

void Simulation::clearBodies()
{
    m_bodies.clear();
    m_time = 0.0;
    m_haveAccel = false;
    m_treeNodes = 0;
    m_treeActive = false;
    m_removed = false;
}

int Simulation::addBody(double x, double y, double vx, double vy,
                        double mass, uint32_t color, double radius)
{
    if (!(mass > 0.0) || !(radius > 0.0))
        return -1;
    if (int(m_bodies.size()) >= kMaxBodies)
        return -1;
    Body body;
    body.id = m_nextId++;
    body.x = x;
    body.y = y;
    body.vx = vx;
    body.vy = vy;
    body.mass = mass;
    body.radius = radius;
    body.color = color;
    body.alive = true;
    m_bodies.push_back(body);
    m_haveAccel = false;
    return body.id;
}

bool Simulation::removeBody(int id)
{
    for (size_t i = 0; i < m_bodies.size(); ++i) {
        if (m_bodies[i].id == id) {
            m_bodies.erase(m_bodies.begin() + std::vector<Body>::difference_type(i));
            m_haveAccel = false;
            return true;
        }
    }
    return false;
}

bool Simulation::setVelocity(int id, double vx, double vy)
{
    for (Body& body : m_bodies) {
        if (body.id == id) {
            body.vx = vx;
            body.vy = vy;
            return true;
        }
    }
    return false;
}

const Body* Simulation::find(int id) const
{
    for (const Body& body : m_bodies) {
        if (body.id == id)
            return &body;
    }
    return nullptr;
}

void Simulation::setGravity(double g)
{
    if (g < 0.0) g = 0.0;
    m_G = g;
    m_haveAccel = false;
}

void Simulation::setSoftening(double softening)
{
    if (softening < 0.0) softening = 0.0;
    m_soft = softening;
    m_haveAccel = false;
}

void Simulation::setTheta(double theta)
{
    m_theta = clampValue(theta, 0.05, 2.0);
    m_haveAccel = false;
}

void Simulation::setCollisionMode(CollisionMode mode)
{
    m_collision = mode;
}

void Simulation::setSolver(SolverMode mode)
{
    m_solver = mode;
    m_haveAccel = false;
}

void Simulation::setEscapeRadius(double radius)
{
    m_escape = radius > 0.0 ? radius : 0.0;
}

bool Simulation::willUseTree() const
{
    if (m_bodies.size() < 2)
        return false;
    if (m_solver == SolverMode::Direct)
        return false;
    if (m_solver == SolverMode::Tree)
        return true;
    return int(m_bodies.size()) > kTreeThreshold;
}

double Simulation::kinetic() const
{
    double k = 0.0;
    for (const Body& body : m_bodies)
        k += 0.5 * body.mass * (body.vx * body.vx + body.vy * body.vy);
    return k;
}

double Simulation::potential() const
{
    double pe = 0.0;
    const double eps2 = m_soft * m_soft;
    const int n = int(m_bodies.size());
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            double dx = m_bodies[j].x - m_bodies[i].x;
            double dy = m_bodies[j].y - m_bodies[i].y;
            double r = std::sqrt(dx * dx + dy * dy + eps2);
            if (r < 1.0e-12)
                continue;
            pe -= m_G * m_bodies[i].mass * m_bodies[j].mass / r;
        }
    }
    return pe;
}

void Simulation::momentum(double& px, double& py) const
{
    px = 0.0;
    py = 0.0;
    for (const Body& body : m_bodies) {
        px += body.mass * body.vx;
        py += body.mass * body.vy;
    }
}

bool Simulation::bounds(double& minX, double& minY, double& maxX, double& maxY) const
{
    if (m_bodies.empty())
        return false;
    minX = maxX = m_bodies[0].x;
    minY = maxY = m_bodies[0].y;
    for (const Body& body : m_bodies) {
        double r = body.radius;
        if (body.x - r < minX) minX = body.x - r;
        if (body.x + r > maxX) maxX = body.x + r;
        if (body.y - r < minY) minY = body.y - r;
        if (body.y + r > maxY) maxY = body.y + r;
    }
    return true;
}

void Simulation::recomputeForces()
{
    computeAccelerations();
    m_haveAccel = true;
}

void Simulation::computeAccelerations()
{
    for (Body& body : m_bodies) {
        body.ax = 0.0;
        body.ay = 0.0;
    }
    m_treeNodes = 0;
    m_treeActive = false;
    if (m_bodies.size() < 2)
        return;

    if (!willUseTree()) {
        accumulateDirect();
        return;
    }

    m_tree.build(m_bodies);
    m_treeNodes = m_tree.nodeCount();
    m_treeActive = true;
    const double eps2 = m_soft * m_soft;
    const double theta2 = m_theta * m_theta;
    for (int i = 0; i < int(m_bodies.size()); ++i) {
        double ax = 0.0, ay = 0.0;
        m_tree.accelerate(m_bodies, i, m_G, eps2, theta2, ax, ay);
        m_bodies[i].ax = ax;
        m_bodies[i].ay = ay;
    }
}

void Simulation::accumulateDirect()
{
    const int n = int(m_bodies.size());
    const double eps2 = m_soft * m_soft;
    const double gravity = m_G;
    for (int i = 0; i < n; ++i) {
        Body& a = m_bodies[i];
        for (int j = i + 1; j < n; ++j) {
            Body& b = m_bodies[j];
            double dx = b.x - a.x;
            double dy = b.y - a.y;
            double dist2 = dx * dx + dy * dy;
            if (dist2 < 1.0e-14 && eps2 <= 0.0)
                continue;
            double dist2e = dist2 + eps2;
            double inv = gravity / (dist2e * std::sqrt(dist2e));
            double onA = inv * b.mass;
            double onB = inv * a.mass;
            a.ax += dx * onA;
            a.ay += dy * onA;
            b.ax -= dx * onB;
            b.ay -= dy * onB;
        }
    }
}

void Simulation::step(double dt)
{
    if (!(dt > 0.0) || m_bodies.empty())
        return;
    if (!m_haveAccel)
        computeAccelerations();

    const double half = dt * 0.5;
    for (Body& body : m_bodies) {
        body.vx += body.ax * half;
        body.vy += body.ay * half;
        body.x += body.vx * dt;
        body.y += body.vy * dt;
    }

    if (m_collision != CollisionMode::None)
        collide();
    cullEscaped();
    compact();
    computeAccelerations();

    for (Body& body : m_bodies) {
        body.vx += body.ax * half;
        body.vy += body.ay * half;
    }
    m_time += dt;
    m_haveAccel = true;
}

void Simulation::collide()
{
    const int n = int(m_bodies.size());
    if (n < 2)
        return;

    double maxR = 0.0;
    for (int i = 0; i < n; ++i) {
        if (m_bodies[i].alive && m_bodies[i].radius > maxR)
            maxR = m_bodies[i].radius;
    }
    if (!(maxR > 0.0))
        return;

    const double cell = std::max(maxR * 2.0, 1.0e-4);
    std::unordered_map<unsigned long long, std::vector<int>> grid;
    grid.reserve(size_t(n) * 2);
    for (int i = 0; i < n; ++i) {
        if (!m_bodies[i].alive)
            continue;
        int ix = int(std::floor(m_bodies[i].x / cell));
        int iy = int(std::floor(m_bodies[i].y / cell));
        grid[hashCell(ix, iy)].push_back(i);
    }

    for (int i = 0; i < n; ++i) {
        if (!m_bodies[i].alive)
            continue;
        int ix = int(std::floor(m_bodies[i].x / cell));
        int iy = int(std::floor(m_bodies[i].y / cell));
        for (int oy = -1; oy <= 1; ++oy) {
            for (int ox = -1; ox <= 1; ++ox) {
                std::unordered_map<unsigned long long, std::vector<int>>::const_iterator it =
                    grid.find(hashCell(ix + ox, iy + oy));
                if (it == grid.end())
                    continue;
                const std::vector<int>& bucket = it->second;
                for (size_t k = 0; k < bucket.size(); ++k) {
                    int j = bucket[k];
                    if (j <= i || !m_bodies[j].alive)
                        continue;
                    resolvePair(i, j);
                }
            }
        }
    }
}

void Simulation::resolvePair(int i, int j)
{
    Body& a = m_bodies[i];
    Body& b = m_bodies[j];
    if (!a.alive || !b.alive || !(a.mass > 0.0) || !(b.mass > 0.0))
        return;

    double dx = b.x - a.x;
    double dy = b.y - a.y;
    double dist2 = dx * dx + dy * dy;
    double minDist = a.radius + b.radius;
    if (dist2 >= minDist * minDist || !(minDist > 0.0))
        return;

    if (m_collision == CollisionMode::Merge) {
        double mass = a.mass + b.mass;
        a.vx = (a.vx * a.mass + b.vx * b.mass) / mass;
        a.vy = (a.vy * a.mass + b.vy * b.mass) / mass;
        a.x = (a.x * a.mass + b.x * b.mass) / mass;
        a.y = (a.y * a.mass + b.y * b.mass) / mass;
        a.color = blendColor(a.color, b.color, b.mass / mass);
        a.mass = mass;
        a.radius = radiusFromMass(mass);
        b.alive = false;
        m_removed = true;
        return;
    }

    double dist = std::sqrt(dist2);
    double nx, ny;
    if (dist < 1.0e-8) {
        nx = 1.0;
        ny = 0.0;
        dist = 1.0e-8;
    } else {
        nx = dx / dist;
        ny = dy / dist;
    }

    double rvx = b.vx - a.vx;
    double rvy = b.vy - a.vy;
    double velN = rvx * nx + rvy * ny;
    if (velN < 0.0) {
        const double restitution = 0.9;
        double invMass = 1.0 / a.mass + 1.0 / b.mass;
        double impulse = -(1.0 + restitution) * velN / invMass;
        a.vx -= impulse * nx / a.mass;
        a.vy -= impulse * ny / a.mass;
        b.vx += impulse * nx / b.mass;
        b.vy += impulse * ny / b.mass;
    }

    double pen = minDist - dist;
    if (pen > 0.0) {
        double invMass = 1.0 / a.mass + 1.0 / b.mass;
        double corr = pen / invMass * 0.8;
        a.x -= nx * corr / a.mass;
        a.y -= ny * corr / a.mass;
        b.x += nx * corr / b.mass;
        b.y += ny * corr / b.mass;
    }
}

void Simulation::cullEscaped()
{
    if (!(m_escape > 0.0))
        return;
    double limit2 = m_escape * m_escape;
    for (Body& body : m_bodies) {
        if (!body.alive)
            continue;
        if (body.x * body.x + body.y * body.y > limit2) {
            body.alive = false;
            m_removed = true;
        }
    }
}

void Simulation::compact()
{
    if (!m_removed)
        return;
    std::vector<Body> kept;
    kept.reserve(m_bodies.size());
    for (const Body& body : m_bodies) {
        if (body.alive)
            kept.push_back(body);
    }
    m_bodies.swap(kept);
    m_removed = false;
    m_haveAccel = false;
}

}
