#pragma once
#include "data/Rules.h"
#include <cstdint>
#include <vector>

namespace firstdawn {
struct GeneratedWorld {
    std::vector<int> terrain;
    uint32_t randomState=0;
};
// Civ terrain stages; later native region classification and start placement are separate.
GeneratedWorld generateWorld(const Rules& rules, uint32_t seed, const WorldSettings& settings);
}
