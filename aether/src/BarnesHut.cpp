#include "BarnesHut.h"

#include <algorithm>
#include <cmath>

namespace aether {

void BarnesHut::build(const std::vector<Body>& bodies)
{
    m_nodes.clear();
    m_root = -1;

    bool any = false;
    double minX = 0, maxX = 0, minY = 0, maxY = 0;
    for (int i = 0; i < int(bodies.size()); ++i) {
        if (!(bodies[i].mass > 0.0))
            continue;
        if (!any) {
            minX = maxX = bodies[i].x;
            minY = maxY = bodies[i].y;
            any = true;
        } else {
            if (bodies[i].x < minX) minX = bodies[i].x;
            if (bodies[i].x > maxX) maxX = bodies[i].x;
            if (bodies[i].y < minY) minY = bodies[i].y;
            if (bodies[i].y > maxY) maxY = bodies[i].y;
        }
    }
    if (!any)
        return;

    const double cx = 0.5 * (minX + maxX);
    const double cy = 0.5 * (minY + maxY);
    double span = std::max(maxX - minX, maxY - minY);
    double half = 0.5 * span + 1.0e-4;
    half *= 1.01;
    if (half < 1.0e-3)
        half = 1.0e-3;

    m_nodes.reserve(bodies.size() * 8 + 16);
    m_root = newNode(cx, cy, half);
    for (int i = 0; i < int(bodies.size()); ++i) {
        if (bodies[i].mass > 0.0)
            insert(m_root, i, bodies, 0);
    }
}

void BarnesHut::accelerate(const std::vector<Body>& bodies, int index,
                           double gravity, double softening2, double theta2,
                           double& ax, double& ay) const
{
    ax = 0.0;
    ay = 0.0;
    if (m_root < 0 || index < 0 || index >= int(bodies.size()))
        return;
    walk(m_root, index, bodies[index].x, bodies[index].y,
         gravity, softening2, theta2, ax, ay);
}

double BarnesHut::totalMass() const
{
    if (m_root < 0 || m_root >= int(m_nodes.size()))
        return 0.0;
    return m_nodes[m_root].mass;
}

int BarnesHut::newNode(double cx, double cy, double half)
{
    Node node;
    node.cx = cx;
    node.cy = cy;
    node.half = half;
    m_nodes.push_back(node);
    return int(m_nodes.size()) - 1;
}

void BarnesHut::subdivide(int nodeIndex)
{
    const double cx = m_nodes[nodeIndex].cx;
    const double cy = m_nodes[nodeIndex].cy;
    const double h = m_nodes[nodeIndex].half * 0.5;
    const double ox[4] = {-h, h, -h, h};
    const double oy[4] = {-h, -h, h, h};
    int children[4];
    for (int i = 0; i < 4; ++i)
        children[i] = newNode(cx + ox[i], cy + oy[i], h);
    for (int i = 0; i < 4; ++i)
        m_nodes[nodeIndex].child[i] = children[i];
    m_nodes[nodeIndex].subdivided = true;
    m_nodes[nodeIndex].body = -1;
}

int BarnesHut::quadrant(double cx, double cy, double x, double y)
{
    int q = 0;
    if (x >= cx) q |= 1;
    if (y >= cy) q |= 2;
    return q;
}

void BarnesHut::insert(int nodeIndex, int bodyIndex, const std::vector<Body>& bodies, int depth)
{
    const double x = bodies[bodyIndex].x;
    const double y = bodies[bodyIndex].y;
    const double mass = bodies[bodyIndex].mass;

    if (!m_nodes[nodeIndex].subdivided && m_nodes[nodeIndex].body < 0) {
        m_nodes[nodeIndex].body = bodyIndex;
        m_nodes[nodeIndex].mass = mass;
        m_nodes[nodeIndex].comX = x;
        m_nodes[nodeIndex].comY = y;
        return;
    }

    if (!m_nodes[nodeIndex].subdivided) {
        if (depth >= 48) {
            const double oldM = m_nodes[nodeIndex].mass;
            const double nm = oldM + mass;
            if (nm > 0.0) {
                m_nodes[nodeIndex].comX = (m_nodes[nodeIndex].comX * oldM + x * mass) / nm;
                m_nodes[nodeIndex].comY = (m_nodes[nodeIndex].comY * oldM + y * mass) / nm;
            }
            m_nodes[nodeIndex].mass = nm;
            return;
        }
        const int old = m_nodes[nodeIndex].body;
        subdivide(nodeIndex);
        m_nodes[nodeIndex].mass = 0.0;
        m_nodes[nodeIndex].comX = 0.0;
        m_nodes[nodeIndex].comY = 0.0;
        m_nodes[nodeIndex].body = -1;
        insert(nodeIndex, old, bodies, depth);
        insert(nodeIndex, bodyIndex, bodies, depth);
        return;
    }

    const double oldM = m_nodes[nodeIndex].mass;
    const double nm = oldM + mass;
    if (nm > 0.0) {
        m_nodes[nodeIndex].comX = (m_nodes[nodeIndex].comX * oldM + x * mass) / nm;
        m_nodes[nodeIndex].comY = (m_nodes[nodeIndex].comY * oldM + y * mass) / nm;
    }
    m_nodes[nodeIndex].mass = nm;
    const int q = quadrant(m_nodes[nodeIndex].cx, m_nodes[nodeIndex].cy, x, y);
    const int child = m_nodes[nodeIndex].child[q];
    insert(child, bodyIndex, bodies, depth + 1);
}

void BarnesHut::walk(int nodeIndex, int self, double px, double py,
                     double gravity, double softening2, double theta2,
                     double& ax, double& ay) const
{
    if (nodeIndex < 0 || nodeIndex >= int(m_nodes.size()))
        return;
    const Node n = m_nodes[nodeIndex];
    if (!(n.mass > 0.0))
        return;

    const bool leaf = !n.subdivided;
    if (leaf && (n.body < 0 || n.body == self))
        return;

    const double dx = n.comX - px;
    const double dy = n.comY - py;
    const double dist2 = dx * dx + dy * dy;
    const bool outside = std::fabs(px - n.cx) > n.half || std::fabs(py - n.cy) > n.half;
    const double width = n.half * 2.0;
    const bool approximate = outside && (width * width < theta2 * dist2);

    if (leaf || approximate) {
        if (dist2 < 1.0e-14 && softening2 <= 0.0)
            return;
        const double dist2e = dist2 + softening2;
        const double inv = gravity * n.mass / (dist2e * std::sqrt(dist2e));
        ax += dx * inv;
        ay += dy * inv;
        return;
    }

    for (int i = 0; i < 4; ++i)
        walk(n.child[i], self, px, py, gravity, softening2, theta2, ax, ay);
}

}
