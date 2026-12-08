#include "Simulation.h"

#include "Color.h"
#include "MathUtil.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace aether {

void Simulation::shiftToCenter()
{
    double mx = 0.0, my = 0.0, mass = 0.0;
    for (const Body& body : m_bodies) {
        mx += body.mass * body.x;
        my += body.mass * body.y;
        mass += body.mass;
    }
    if (!(mass > 0.0))
        return;
    mx /= mass;
    my /= mass;
    for (Body& body : m_bodies) {
        body.x -= mx;
        body.y -= my;
    }
}

void Simulation::cancelMomentum()
{
    double px = 0.0, py = 0.0, mass = 0.0;
    for (const Body& body : m_bodies) {
        px += body.mass * body.vx;
        py += body.mass * body.vy;
        mass += body.mass;
    }
    if (!(mass > 0.0))
        return;
    px /= mass;
    py /= mass;
    for (Body& body : m_bodies) {
        body.vx -= px;
        body.vy -= py;
    }
}

void Simulation::loadPreset(Preset preset, unsigned seed)
{
    m_bodies.clear();
    m_time = 0.0;
    m_haveAccel = false;
    m_treeNodes = 0;
    m_treeActive = false;
    m_removed = false;
    m_preset = preset;
    m_seed = seed;
    m_G = 1.0;
    m_theta = 0.72;
    m_soft = 0.05;
    m_escape = 0.0;
    m_step = 0.002;
    m_collision = CollisionMode::None;

    switch (preset) {
    case Preset::FigureEight: loadFigureEight(); break;
    case Preset::Binary:      loadBinary(seed); break;
    case Preset::Solar:       loadSolar(); break;
    case Preset::Cluster:     loadCluster(seed); break;
    case Preset::Galaxy:      loadGalaxy(seed); break;
    case Preset::Lagrange:    loadLagrange(); break;
    }
    m_haveAccel = false;
}

void Simulation::loadFigureEight()
{
    // Chenciner & Montgomery figure-eight, G = 1, equal masses.
    // Outer bodies share one velocity; the middle body cancels their momentum.
    m_soft = 0.0;
    m_step = 0.0003;
    m_escape = 0.0;
    m_collision = CollisionMode::None;

    const double x = 0.97000436;
    const double y = -0.24308753;
    const double vx = 0.466203685;
    const double vy = 0.43236573;
    const double radius = 0.055;
    addBody( x,  y, vx,  vy, 1.0, packRgba(255, 122, 96), radius);
    addBody(-x, -y, vx,  vy, 1.0, packRgba(255, 206, 120), radius);
    addBody(0.0, 0.0, -2.0 * vx, -2.0 * vy, 1.0, packRgba(110, 214, 255), radius);
}

void Simulation::loadBinary(unsigned seed)
{
    m_soft = 0.035;
    m_step = 0.0011;
    m_escape = 24.0;
    m_collision = CollisionMode::Merge;

    const double m1 = 16.0;
    const double m2 = 10.0;
    const double separation = 2.4;
    const double r1 = separation * m2 / (m1 + m2);
    const double r2 = separation * m1 / (m1 + m2);
    const double omega = std::sqrt(m_G * (m1 + m2) / (separation * separation * separation));
    addBody(-r1, 0.0, 0.0, -omega * r1, m1, packRgba(255, 186, 120), radiusFromMass(m1));
    addBody( r2, 0.0, 0.0,  omega * r2, m2, packRgba(186, 220, 255), radiusFromMass(m2));

    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    const int dustCount = 150;
    for (int i = 0; i < dustCount; ++i) {
        double u = unit(rng);
        double radius = separation * (1.55 + 2.15 * std::sqrt(u));
        double angle = unit(rng) * 2.0 * kPi;
        double speed = std::sqrt(m_G * (m1 + m2) / radius) * (0.95 + 0.08 * unit(rng));
        double x = std::cos(angle) * radius;
        double y = std::sin(angle) * radius;
        addBody(x, y, -std::sin(angle) * speed, std::cos(angle) * speed,
                0.04, packRgba(206, 196, 255), 0.028);
    }
    cancelMomentum();
    shiftToCenter();
}

void Simulation::loadSolar()
{
    m_soft = 0.02;
    m_step = 0.0008;
    m_escape = 40.0;
    m_collision = CollisionMode::None;

    const double sun = 180.0;
    addBody(0.0, 0.0, 0.0, 0.0, sun, packRgba(255, 220, 150), radiusFromMass(sun));

    struct Planet {
        double distance;
        double mass;
        double angle;
        int r, g, b;
        double radius;
    };
    const Planet planets[] = {
        {1.10, 0.04, 0.40, 186, 164, 148, 0.050},
        {1.70, 0.09, 1.25, 232, 170, 104, 0.056},
        {2.35, 0.10, 2.20, 112, 168, 255, 0.058},
        {3.25, 0.08, 3.35, 214, 96, 78, 0.050},
        {5.00, 1.10, 4.30, 222, 176, 122, 0.130},
        {6.90, 0.70, 5.35, 230, 204, 146, 0.110},
        {8.70, 0.16, 0.95, 168, 214, 232, 0.055}
    };
    for (const Planet& planet : planets) {
        double speed = std::sqrt(m_G * sun / planet.distance);
        double x = std::cos(planet.angle) * planet.distance;
        double y = std::sin(planet.angle) * planet.distance;
        addBody(x, y, -std::sin(planet.angle) * speed, std::cos(planet.angle) * speed,
                planet.mass, packRgba(planet.r, planet.g, planet.b), planet.radius);
    }

    // Comet at periapsis. v = sqrt(GM (1+e) / r).
    const double peri = 1.35;
    const double eccentricity = 0.78;
    const double cometSpeed = std::sqrt(m_G * sun / peri * (1.0 + eccentricity));
    addBody(peri, 0.0, 0.0, cometSpeed, 0.02, packRgba(176, 255, 214), 0.036);

    cancelMomentum();
    shiftToCenter();
}

void Simulation::loadCluster(unsigned seed)
{
    m_soft = 0.10;
    m_step = 0.0016;
    m_escape = 14.0;
    m_collision = CollisionMode::None;

    std::mt19937 rng(seed);
    std::normal_distribution<double> gauss(0.0, 1.0);
    const int count = 180;
    const double massEach = 0.14;
    const double sigma = 1.15;
    const double limit2 = sigma * sigma * 16.0;

    for (int i = 0; i < count; ++i) {
        double x = 0.0, y = 0.0;
        for (int attempt = 0; attempt < 8; ++attempt) {
            x = gauss(rng) * sigma;
            y = gauss(rng) * sigma;
            if (x * x + y * y <= limit2)
                break;
        }
        addBody(x, y, 0.0, 0.0, massEach, packRgba(255, 220, 180), radiusFromMass(massEach));
    }

    shiftToCenter();
    const double pe = potential();
    const double totalMass = massEach * count;
    double sigV = 0.0;
    if (pe < 0.0 && totalMass > 0.0)
        sigV = std::sqrt(-pe / (2.0 * totalMass)) * 0.62;

    for (Body& body : m_bodies) {
        body.vx = gauss(rng) * sigV;
        body.vy = gauss(rng) * sigV;
        double radius = vecLen(body.x, body.y);
        double t = clampValue(radius / (2.6 * sigma), 0.0, 1.0);
        body.color = blendColor(packRgba(255, 214, 164), packRgba(132, 168, 255), t);
    }
    cancelMomentum();
}

void Simulation::loadGalaxy(unsigned seed)
{
    m_soft = 0.045;
    m_step = 0.0018;
    m_escape = 22.0;
    m_collision = CollisionMode::None;

    const double coreMass = 150.0;
    addBody(0.0, 0.0, 0.0, 0.0, coreMass, packRgba(255, 236, 206), radiusFromMass(coreMass));

    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    std::normal_distribution<double> gauss(0.0, 1.0);

    const int bulgeCount = 40;
    for (int i = 0; i < bulgeCount; ++i) {
        double radius = 0.72 + std::fabs(gauss(rng)) * 0.42;
        double angle = unit(rng) * 2.0 * kPi;
        double speed = std::sqrt(m_G * coreMass / radius) * (0.82 + 0.08 * unit(rng));
        addBody(std::cos(angle) * radius, std::sin(angle) * radius,
                -std::sin(angle) * speed, std::cos(angle) * speed,
                0.16, packRgba(255, 196, 140), 0.03);
    }

    const int diskCount = 420;
    const double rInner = 1.25;
    const double rOuter = 8.6;
    const double pitch = 3.15;
    const double diskParticle = 0.028;
    for (int i = 0; i < diskCount; ++i) {
        double u = unit(rng);
        double radius = rInner + (rOuter - rInner) * std::pow(u, 1.35);
        radius *= 1.0 + (unit(rng) - 0.5) * 0.07;
        bool secondArm = (i & 1) != 0;
        double angle = (secondArm ? kPi : 0.0) + pitch * std::log(std::max(radius / rInner, 1.0e-3));
        angle += (unit(rng) - 0.5) * 0.20;
        bool knot = (i % 18) == 0;
        double mass = knot ? 0.62 : diskParticle;
        double t = clampValue((radius - rInner) / (rOuter - rInner), 0.0, 1.0);
        uint32_t color = knot
            ? packRgba(255, 248, 236)
            : blendColor(packRgba(255, 206, 140), packRgba(126, 176, 255), t);
        double diskFrac = 1.0 - std::exp(-(radius / rOuter) * 2.3);
        double enclosed = coreMass + diskCount * diskParticle * diskFrac;
        double speed = std::sqrt(m_G * enclosed / std::max(radius, 0.2)) * (0.94 + 0.05 * unit(rng));
        addBody(std::cos(angle) * radius, std::sin(angle) * radius,
                -std::sin(angle) * speed, std::cos(angle) * speed,
                mass, color, knot ? radiusFromMass(mass) : 0.022);
    }
    cancelMomentum();
    shiftToCenter();
}

void Simulation::loadLagrange()
{
    // Equilateral triangle about the centroid.
    // Distance from centroid R, side L = R * sqrt(3).
    // Net acceleration toward the centroid is G m / (sqrt(3) R^2),
    // so omega^2 = G m / (sqrt(3) R^3). Velocity is omega cross r.
    m_soft = 0.0;
    m_step = 0.00045;
    m_escape = 0.0;
    m_collision = CollisionMode::None;

    const double mass = 5.0;
    const double R = 1.8;
    const double omega = std::sqrt(m_G * mass / (std::sqrt(3.0) * R * R * R));
    const double x1 = R, y1 = 0.0;
    const double x2 = -0.5 * R, y2 = 0.5 * R * std::sqrt(3.0);
    const double x3 = -0.5 * R, y3 = -0.5 * R * std::sqrt(3.0);
    const double radius = 0.12;
    auto place = [&](double x, double y, uint32_t color) {
        double vx = -omega * y;
        double vy = omega * x;
        addBody(x, y, vx, vy, mass, color, radius);
    };
    place(x1, y1, packRgba(255, 154, 122));
    place(x2, y2, packRgba(255, 214, 140));
    place(x3, y3, packRgba(140, 210, 255));
}

}
