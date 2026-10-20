#pragma once
#include "data/Rules.h"
#include <cstdint>
#include <vector>

namespace firstdawn {
struct GeneratedWorld {
    std::vector<int> terrain;
    uint32_t randomState=0;
    int startX=-1, startY=-1;
};
struct WorldSites {
    std::vector<int> quality;
    std::vector<size_t> region;
    std::vector<size_t> siteCounts;
};
// Terrain stages and subsequent first-player setup are independently verifiable.
GeneratedWorld generateWorld(const Rules& rules, uint32_t seed, const WorldSettings& settings);
WorldSites evaluateWorldSites(const Rules& rules, uint32_t seed, const std::vector<int>& terrain);
GeneratedWorld prepareWorldStart(const Rules& rules, uint32_t seed, GeneratedWorld world);
}
