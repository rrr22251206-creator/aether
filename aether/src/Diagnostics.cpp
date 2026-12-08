#include "Diagnostics.h"

#include "BarnesHut.h"
#include "Color.h"
#include "MathUtil.h"
#include "Simulation.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>

namespace aether {
namespace {

std::string num(double v)
{
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(5);
    out << v;
    return out.str();
}

bool closeTo(double a, double b, double tol)
{
    return std::fabs(a - b) <= tol;
}

struct Runner {
    TestReport report;

    void check(bool ok, const std::string& name, const std::string& detail)
    {
        if (ok) {
            ++report.passed;
            report.text += "[PASS] " + name + "\n";
        } else {
            ++report.failed;
            report.text += "[FAIL] " + name + "\n       " + detail + "\n";
        }
    }

    void finish()
    {
        std::ostringstream out;
        out << report.passed << " passed, " << report.failed << " failed\n";
        report.text += out.str();
    }
};

const uint32_t kInk = 0xffffffffu;

void testNewtonPair(Runner& runner)
{
    Simulation sim;
    sim.setGravity(1.0);
    sim.setSoftening(0.0);
    sim.setSolver(SolverMode::Direct);
    sim.addBody(0.0, 0.0, 0.0, 0.0, 1.0, kInk, 0.02);
    sim.addBody(1.0, 0.0, 0.0, 0.0, 1.0, kInk, 0.02);
    sim.recomputeForces();
    const Body& a = sim.bodies()[0];
    const Body& b = sim.bodies()[1];
    bool ok = closeTo(a.ax, 1.0, 1.0e-9) && closeTo(a.ay, 0.0, 1.0e-9)
           && closeTo(b.ax, -1.0, 1.0e-9) && closeTo(b.ay, 0.0, 1.0e-9);
    runner.check(ok, "newton pair",
                 "a=(" + num(a.ax) + "," + num(a.ay) + ") b=(" + num(b.ax) + "," + num(b.ay) + ")");
}

void testSoftenedPair(Runner& runner)
{
    Simulation sim;
    sim.setGravity(1.0);
    sim.setSoftening(0.1);
    sim.setSolver(SolverMode::Direct);
    sim.addBody(0.0, 0.0, 0.0, 0.0, 1.0, kInk, 0.02);
    sim.addBody(1.0, 0.0, 0.0, 0.0, 1.0, kInk, 0.02);
    sim.recomputeForces();
    const double dist2e = 1.0 + 0.01;
    const double expected = 1.0 / (dist2e * std::sqrt(dist2e));
    const Body& a = sim.bodies()[0];
    runner.check(closeTo(a.ax, expected, 1.0e-9) && closeTo(a.ay, 0.0, 1.0e-9),
                 "softened pair",
                 "ax=" + num(a.ax) + " expected=" + num(expected));
}

void testClosedOrbit(Runner& runner)
{
    const double period = 2.0 * kPi * std::sqrt(0.5);
    const int steps = 16000;
    const double dt = period / steps;
    Simulation sim;
    sim.setGravity(1.0);
    sim.setSoftening(0.0);
    sim.setCollisionMode(CollisionMode::None);
    sim.setEscapeRadius(0.0);
    sim.setSolver(SolverMode::Direct);
    const double speed = std::sqrt(0.5);
    int id = sim.addBody(-0.5, 0.0, 0.0, speed, 1.0, kInk, 0.02);
    sim.addBody(0.5, 0.0, 0.0, -speed, 1.0, kInk, 0.02);
    const double e0 = sim.kinetic() + sim.potential();
    for (int i = 0; i < steps; ++i)
        sim.step(dt);
    const Body* body = sim.find(id);
    double px = 0.0, py = 0.0;
    sim.momentum(px, py);
    bool back = body && closeTo(body->x, -0.5, 2.0e-3) && closeTo(body->y, 0.0, 2.0e-3);
    runner.check(back, "two-body returns",
                 body ? ("x=" + num(body->x) + " y=" + num(body->y)) : "missing");
    const double e1 = sim.kinetic() + sim.potential();
    const double rel = std::fabs(e1 - e0) / std::max(1.0e-9, std::fabs(e0));
    runner.check(rel < 1.0e-4 && closeTo(px, 0.0, 1.0e-6) && closeTo(py, 0.0, 1.0e-6),
                 "two-body energy and momentum",
                 "rel=" + num(rel) + " P=(" + num(px) + "," + num(py) + ")");
}

void testFigureEight(Runner& runner)
{
    Simulation sim;
    sim.loadPreset(Preset::FigureEight, 1);
    sim.setSolver(SolverMode::Direct);
    const double e0 = sim.kinetic() + sim.potential();
    const double step = sim.recommendedStep();
    int guard = 0;
    while (sim.time() < 1.6 && guard < 20000) {
        sim.step(step);
        ++guard;
    }
    const double e1 = sim.kinetic() + sim.potential();
    const double rel = std::fabs(e1 - e0) / std::max(1.0e-9, std::fabs(e0));
    runner.check(rel < 5.0e-3 && sim.bodyCount() == 3,
                 "figure-eight energy",
                 "rel=" + num(rel) + " e0=" + num(e0) + " e1=" + num(e1) + " n=" + num(sim.bodyCount()));

    bool bounded = sim.bodyCount() == 3;
    bool moved = false;
    for (const Body& body : sim.bodies()) {
        if (vecLen(body.x, body.y) > 3.0)
            bounded = false;
        if (vecLen(body.x, body.y) > 0.2)
            moved = true;
    }
    runner.check(bounded && moved, "figure-eight stays on the orbit",
                 std::string("bounded=") + (bounded ? "yes" : "no") + " moved=" + (moved ? "yes" : "no"));
}

void testLagrange(Runner& runner)
{
    Simulation sim;
    sim.loadPreset(Preset::Lagrange, 1);
    sim.setSolver(SolverMode::Direct);
    double r0[3];
    double d01 = 0.0;
    if (sim.bodyCount() != 3) {
        runner.check(false, "lagrange radii", "expected 3 bodies");
        return;
    }
    for (int i = 0; i < 3; ++i)
        r0[i] = vecLen(sim.bodies()[i].x, sim.bodies()[i].y);
    d01 = vecLen(sim.bodies()[0].x - sim.bodies()[1].x, sim.bodies()[0].y - sim.bodies()[1].y);
    const double step = sim.recommendedStep();
    int guard = 0;
    while (sim.time() < 4.0 && guard < 20000) {
        sim.step(step);
        ++guard;
    }
    bool ok = sim.bodyCount() == 3;
    std::string detail;
    if (ok) {
        for (int i = 0; i < 3; ++i) {
            double r = vecLen(sim.bodies()[i].x, sim.bodies()[i].y);
            double rel = std::fabs(r - r0[i]) / std::max(1.0e-9, r0[i]);
            if (rel > 0.03) {
                ok = false;
                detail += " r" + num(i) + " rel=" + num(rel);
            }
        }
        double d = vecLen(sim.bodies()[0].x - sim.bodies()[1].x, sim.bodies()[0].y - sim.bodies()[1].y);
        double relD = std::fabs(d - d01) / std::max(1.0e-9, d01);
        if (relD > 0.03) {
            ok = false;
            detail += " side rel=" + num(relD);
        }
    } else {
        detail = "lost a body";
    }
    runner.check(ok, "lagrange radii", detail.empty() ? "held" : detail);
}

void testClusterMomentum(Runner& runner)
{
    Simulation sim;
    sim.loadPreset(Preset::Cluster, 12345);
    sim.setSolver(SolverMode::Direct);
    sim.setEscapeRadius(0.0);
    double px0 = 0.0, py0 = 0.0;
    sim.momentum(px0, py0);
    const double step = sim.recommendedStep();
    for (int i = 0; i < 40; ++i)
        sim.step(step);
    double px1 = 0.0, py1 = 0.0;
    sim.momentum(px1, py1);
    double drift = vecLen(px1 - px0, py1 - py0);
    runner.check(drift < 1.0e-6, "direct summation conserves momentum",
                 "drift=" + num(drift));
}

void testMerge(Runner& runner)
{
    Simulation sim;
    sim.setGravity(0.0);
    sim.setSoftening(0.0);
    sim.setCollisionMode(CollisionMode::Merge);
    sim.setSolver(SolverMode::Direct);
    sim.addBody(0.0, 0.0, 1.0, 0.0, 2.0, packRgba(255, 0, 0), 0.6);
    sim.addBody(0.2, 0.0, -0.5, 0.0, 1.0, packRgba(0, 0, 255), 0.6);
    sim.step(0.01);
    bool ok = sim.bodyCount() == 1;
    std::string detail = "count=" + num(sim.bodyCount());
    if (ok) {
        const Body& body = sim.bodies()[0];
        double px = 0.0, py = 0.0;
        sim.momentum(px, py);
        ok = closeTo(body.mass, 3.0, 1.0e-9) && closeTo(body.vx, 0.5, 1.0e-8) && closeTo(px, 1.5, 1.0e-8);
        detail = "m=" + num(body.mass) + " vx=" + num(body.vx) + " px=" + num(px);
    }
    runner.check(ok, "merge conserves momentum", detail);
}

void testBounce(Runner& runner)
{
    Simulation sim;
    sim.setGravity(0.0);
    sim.setCollisionMode(CollisionMode::Bounce);
    sim.setSolver(SolverMode::Direct);
    sim.addBody(-0.2, 0.0, 0.4, 0.0, 1.0, kInk, 0.3);
    sim.addBody(0.2, 0.0, -0.4, 0.0, 1.0, kInk, 0.3);
    sim.step(0.01);
    double px = 0.0, py = 0.0;
    sim.momentum(px, py);
    bool ok = sim.bodyCount() == 2 && sim.bodies()[0].vx < 0.0 && sim.bodies()[1].vx > 0.0
           && closeTo(px, 0.0, 1.0e-8) && closeTo(py, 0.0, 1.0e-8);
    std::string detail = "count=" + num(sim.bodyCount()) + " px=" + num(px);
    if (sim.bodyCount() == 2)
        detail = "v=(" + num(sim.bodies()[0].vx) + "," + num(sim.bodies()[1].vx) + ") px=" + num(px);
    runner.check(ok, "elastic bounce reverses approach", detail);
}

void testTreeMass(Runner& runner)
{
    std::vector<Body> bodies(5);
    const double xs[5] = {-2.0, 4.0, 0.0, 3.5, -1.0};
    const double ys[5] = {-3.0, 1.0, 0.0, -0.2, 2.0};
    const double ms[5] = {1.0, 2.0, 0.5, 1.5, 0.7};
    double sum = 0.0;
    for (int i = 0; i < 5; ++i) {
        bodies[i].x = xs[i];
        bodies[i].y = ys[i];
        bodies[i].mass = ms[i];
        sum += ms[i];
    }
    BarnesHut tree;
    tree.build(bodies);
    runner.check(closeTo(tree.totalMass(), sum, 1.0e-8) && tree.nodeCount() >= 5,
                 "barnes-hut mass",
                 "tree=" + num(tree.totalMass()) + " sum=" + num(sum) + " nodes=" + num(tree.nodeCount()));
}

void testTreeTwoBody(Runner& runner)
{
    Simulation sim;
    sim.setGravity(1.0);
    sim.setSoftening(0.0);
    sim.setTheta(0.7);
    sim.setSolver(SolverMode::Tree);
    sim.addBody(0.0, 0.0, 0.0, 0.0, 1.0, kInk, 0.02);
    sim.addBody(1.0, 0.0, 0.0, 0.0, 1.0, kInk, 0.02);
    sim.recomputeForces();
    const Body& a = sim.bodies()[0];
    runner.check(closeTo(a.ax, 1.0, 1.0e-8) && closeTo(a.ay, 0.0, 1.0e-8),
                 "barnes-hut two-body force",
                 "a=(" + num(a.ax) + "," + num(a.ay) + ")");
}

void testTreeAccuracy(Runner& runner)
{
    Simulation sim;
    sim.setGravity(1.0);
    sim.setSoftening(0.08);
    sim.setTheta(0.4);
    unsigned state = 99u;
    for (int i = 0; i < 36; ++i) {
        state = state * 1664525u + 1013904223u;
        double ux = (state & 65535) / 65535.0;
        state = state * 1664525u + 1013904223u;
        double uy = (state & 65535) / 65535.0;
        state = state * 1664525u + 1013904223u;
        double um = (state & 65535) / 65535.0;
        double x = -4.0 + 8.0 * ux;
        double y = -4.0 + 8.0 * uy;
        double mass = 0.4 + 1.2 * um;
        sim.addBody(x, y, 0.0, 0.0, mass, kInk, 0.05);
    }
    sim.setSolver(SolverMode::Direct);
    sim.recomputeForces();
    std::vector<double> ax(36), ay(36);
    for (int i = 0; i < 36; ++i) {
        ax[i] = sim.bodies()[i].ax;
        ay[i] = sim.bodies()[i].ay;
    }
    sim.setSolver(SolverMode::Tree);
    sim.recomputeForces();
    double maxRel = 0.0;
    for (int i = 0; i < 36; ++i) {
        double err = vecLen(sim.bodies()[i].ax - ax[i], sim.bodies()[i].ay - ay[i]);
        double scale = std::max(1.0e-6, vecLen(ax[i], ay[i]));
        maxRel = std::max(maxRel, err / scale);
    }
    runner.check(maxRel < 0.12, "barnes-hut tracks direct forces", "maxRel=" + num(maxRel));
}

}

TestReport runAll()
{
    Runner runner;
    runner.report.text = "Aether physics self-test\n";
    testNewtonPair(runner);
    testSoftenedPair(runner);
    testClosedOrbit(runner);
    testFigureEight(runner);
    testLagrange(runner);
    testClusterMomentum(runner);
    testMerge(runner);
    testBounce(runner);
    testTreeMass(runner);
    testTreeTwoBody(runner);
    testTreeAccuracy(runner);
    runner.finish();
    return runner.report;
}

}
