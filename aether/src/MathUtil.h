#pragma once

#include <cmath>

namespace aether {

constexpr double kPi = 3.14159265358979323846;

template <typename T>
inline T clampValue(T v, T lo, T hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

inline double vecLen(double x, double y)
{
    return std::sqrt(x * x + y * y);
}

inline bool isFinite(double v)
{
    return (v == v) && (v < 1.0e300) && (v > -1.0e300);
}

inline double radiusFromMass(double mass)
{
    if (!(mass > 0.0))
        return 0.02;
    double r = std::pow(mass, 0.38) * 0.075;
    if (r < 0.02) r = 0.02;
    if (r > 1.35) r = 1.35;
    return r;
}

}
