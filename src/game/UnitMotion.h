#pragma once
#include "scrp/Vec2.h"
#include <algorithm>
#include <cstdint>

namespace firstdawn {
// Only presentation is interpolated; the command already updated the game tile.
struct UnitMotion {
    uint64_t unit = 0, started = 0;
    unsigned duration = 0;
    int dx = 0, dy = 0;
    bool active(uint64_t now) const { return unit && duration && now - started < duration; }
    scrp::Vec2 offset(uint64_t now, int tileSize) const {
        const float progress = duration ? std::min(1.f, float(now - started) / duration) : 1.f;
        return scrp::lerp({-float(dx) * tileSize, -float(dy) * tileSize}, {}, progress);
    }
};
} // namespace firstdawn
