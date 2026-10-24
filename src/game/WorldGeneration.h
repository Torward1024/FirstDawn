#pragma once
#include "data/Rules.h"
#include <cstdint>
#include <vector>

namespace firstdawn {
struct StartingCivilization {
    int owner=0, slot=0, x=0, y=0;
    std::string civilization;
};
struct GeneratedWorld {
    std::vector<int> terrain{};
    uint32_t randomState=0;
    int startX=-1, startY=-1;
    std::vector<StartingCivilization> civilizations{};
    std::vector<size_t> regions{}, regionSizes{}; // Pre-polar geography used by compensation.
};
struct StartingPackage {
    int owner=0, score=0, settlers=1;
    std::vector<std::string> technologies;
};
struct StartingBonuses {
    uint32_t randomState=0;
    std::vector<StartingPackage> packages;
};
struct WorldSites {
    std::vector<int> quality;
    std::vector<size_t> region;
    std::vector<size_t> siteCounts;
};
// Terrain stages and subsequent first-player setup are independently verifiable.
GeneratedWorld generateWorld(const Rules& rules, uint32_t seed, const WorldSettings& settings);
WorldSites evaluateWorldSites(const Rules& rules, uint32_t seed, const std::vector<int>& terrain);
std::vector<size_t> worldRegions(const Rules& rules,const std::vector<int>& terrain);
GeneratedWorld prepareWorldStart(const Rules& rules, uint32_t seed, GeneratedWorld world);
GeneratedWorld prepareCivilizations(const Rules& rules,uint32_t seed,GeneratedWorld world,
                                   const std::string& civilization,int count);
StartingBonuses evaluateStartingBonuses(const Rules& rules,const GeneratedWorld& world);
}
