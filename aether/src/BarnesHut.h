#pragma once

#include "Body.h"

#include <vector>

namespace aether {

// Planar Barnes-Hut tree. Far cells become a single mass at their center of mass
// when cellWidth / distance < theta. A cell that still contains the body being
// integrated is always opened, so a body never gravitates toward itself.
class BarnesHut {
public:
    struct Node {
        double cx = 0;
        double cy = 0;
        double half = 0;
        double comX = 0;
        double comY = 0;
        double mass = 0;
        int child[4] = {-1, -1, -1, -1};
        int body = -1;
        bool subdivided = false;
    };

    void build(const std::vector<Body>& bodies);
    void accelerate(const std::vector<Body>& bodies, int index,
                    double gravity, double softening2, double theta2,
                    double& ax, double& ay) const;
    double totalMass() const;
    int nodeCount() const { return m_root < 0 ? 0 : int(m_nodes.size()); }

private:
    std::vector<Node> m_nodes;
    int m_root = -1;

    int newNode(double cx, double cy, double half);
    void subdivide(int nodeIndex);
    void insert(int nodeIndex, int bodyIndex, const std::vector<Body>& bodies, int depth);
    static int quadrant(double cx, double cy, double x, double y);
    void walk(int nodeIndex, int self, double px, double py,
              double gravity, double softening2, double theta2,
              double& ax, double& ay) const;
};

}
