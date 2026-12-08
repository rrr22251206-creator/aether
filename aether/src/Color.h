#pragma once

#include "MathUtil.h"

#include <cmath>
#include <cstdint>

namespace aether {

inline uint32_t packRgba(int r, int g, int b, int a = 255)
{
    auto channel = [](int v) {
        if (v < 0) return 0;
        if (v > 255) return 255;
        return v;
    };
    return (uint32_t(channel(a)) << 24)
         | (uint32_t(channel(r)) << 16)
         | (uint32_t(channel(g)) << 8)
         | uint32_t(channel(b));
}

inline uint32_t blendColor(uint32_t a, uint32_t b, double weightOfB)
{
    double w = clampValue(weightOfB, 0.0, 1.0);
    auto channel = [&](int shift) {
        int ca = int((a >> shift) & 255u);
        int cb = int((b >> shift) & 255u);
        int c = int(std::lround(ca * (1.0 - w) + cb * w));
        if (c < 0) c = 0;
        if (c > 255) c = 255;
        return c;
    };
    return (uint32_t(channel(24)) << 24)
         | (uint32_t(channel(16)) << 16)
         | (uint32_t(channel(8)) << 8)
         | uint32_t(channel(0));
}

inline uint32_t hsvColor(double hDeg, double s, double v, int alpha = 255)
{
    s = clampValue(s, 0.0, 1.0);
    v = clampValue(v, 0.0, 1.0);
    double h = std::fmod(hDeg, 360.0);
    if (h < 0.0) h += 360.0;
    double c = v * s;
    double hp = h / 60.0;
    double x = c * (1.0 - std::fabs(std::fmod(hp, 2.0) - 1.0));
    double m = v - c;
    double r = 0.0, g = 0.0, b = 0.0;
    if (hp < 1.0)      { r = c; g = x; }
    else if (hp < 2.0) { r = x; g = c; }
    else if (hp < 3.0) { g = c; b = x; }
    else if (hp < 4.0) { g = x; b = c; }
    else if (hp < 5.0) { r = x; b = c; }
    else               { r = c; b = x; }
    auto channel = [&](double q) {
        int i = int(std::lround((q + m) * 255.0));
        if (i < 0) i = 0;
        if (i > 255) i = 255;
        return i;
    };
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;
    return (uint32_t(alpha) << 24)
         | (uint32_t(channel(r)) << 16)
         | (uint32_t(channel(g)) << 8)
         | uint32_t(channel(b));
}

inline uint32_t colorFromId(int id)
{
    double hue = std::fmod(id * 137.507764, 360.0);
    if (hue < 0.0) hue += 360.0;
    return hsvColor(hue, 0.58, 0.98);
}

}
