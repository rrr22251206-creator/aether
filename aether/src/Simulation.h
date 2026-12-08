#pragma once

#include "BarnesHut.h"
#include "Body.h"

#include <vector>

namespace aether {

enum class Preset {
    FigureEight = 0,
    Binary,
    Solar,
    Cluster,
    Galaxy,
    Lagrange
};

enum class CollisionMode {
    None = 0,
    Merge,
    Bounce
};

enum class SolverMode {
    Auto = 0,
    Direct,
    Tree
};

// Symplectic kick-drift-kick leapfrog with Plummer softening.
// Automatic mode uses pairwise forces for small N and Barnes-Hut after that.
class Simulation {
public:
    static const int kTreeThreshold = 64;
    static const int kMaxBodies = 2500;

    Simulation() = default;

    void loadPreset(Preset preset, unsigned seed);
    void clearBodies();
    void step(double dt);
    void recomputeForces();

    int addBody(double x, double y, double vx, double vy,
                double mass, uint32_t color, double radius);
    bool removeBody(int id);
    bool setVelocity(int id, double vx, double vy);
    const Body* find(int id) const;

    void setGravity(double g);
    void setSoftening(double softening);
    void setTheta(double theta);
    void setCollisionMode(CollisionMode mode);
    void setSolver(SolverMode mode);
    void setEscapeRadius(double radius);

    double gravity() const { return m_G; }
    double softening() const { return m_soft; }
    double theta() const { return m_theta; }
    double time() const { return m_time; }
    double recommendedStep() const { return m_step; }
    double escapeRadius() const { return m_escape; }
    Preset preset() const { return m_preset; }
    unsigned seed() const { return m_seed; }
    CollisionMode collisionMode() const { return m_collision; }
    SolverMode solver() const { return m_solver; }
    int nodeCount() const { return m_treeNodes; }
    int bodyCount() const { return int(m_bodies.size()); }
    int peekNextId() const { return m_nextId; }
    bool willUseTree() const;
    const std::vector<Body>& bodies() const { return m_bodies; }

    double kinetic() const;
    double potential() const;
    void momentum(double& px, double& py) const;
    bool bounds(double& minX, double& minY, double& maxX, double& maxY) const;

private:
    void loadFigureEight();
    void loadBinary(unsigned seed);
    void loadSolar();
    void loadCluster(unsigned seed);
    void loadGalaxy(unsigned seed);
    void loadLagrange();
    void shiftToCenter();
    void cancelMomentum();

    void computeAccelerations();
    void accumulateDirect();
    void collide();
    void resolvePair(int i, int j);
    void cullEscaped();
    void compact();

    std::vector<Body> m_bodies;
    BarnesHut m_tree;
    double m_G = 1.0;
    double m_soft = 0.05;
    double m_theta = 0.72;
    double m_step = 0.002;
    double m_escape = 0.0;
    double m_time = 0.0;
    Preset m_preset = Preset::Galaxy;
    unsigned m_seed = 1;
    CollisionMode m_collision = CollisionMode::None;
    SolverMode m_solver = SolverMode::Auto;
    int m_nextId = 1;
    int m_treeNodes = 0;
    bool m_haveAccel = false;
    bool m_treeActive = false;
    bool m_removed = false;
};

}
