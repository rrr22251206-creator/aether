#pragma once

#include <cstdint>

namespace aether {

struct Body {
    int id = 0;
    double x = 0;
    double y = 0;
    double vx = 0;
    double vy = 0;
    double ax = 0;
    double ay = 0;
    double mass = 0;
    double radius = 0;
    uint32_t color = 0xffffffffu;
    bool alive = true;
};

}
