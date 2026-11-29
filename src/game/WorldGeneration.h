#pragma once
#include "data/Rules.h"
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace firstdawn {
struct StartingCivilization {
    int owner=0, slot=0, x=0, y=0;
    std::string civilization;
};
struct WorldSites {
    std::vector<int> quality;
    std::vector<size_t> region;
    std::vector<size_t> siteCounts;
    std::vector<size_t> regionAreas;
    std::vector<bool> northRankOne;
    std::vector<int> dosRanks; // Saved land and sea ranks share the values 0 through 15.
    void indexNorthRow(const Rules& rules);
};
bool worldSpecial(const Rules& rules,uint32_t seed,int x,int y);
bool worldHut(uint32_t seed,int x,int y,int height);
struct GeneratedWorld {
    std::vector<int> terrain{};
    uint32_t randomState=0;
    int startX=-1, startY=-1;
    std::vector<StartingCivilization> civilizations{};
    std::vector<size_t> regions{}, regionSizes{}; // Pre-polar geography used by compensation.
    WorldSites sites{};
    std::map<std::string,std::array<int,2>> historicalStarts{};
    uint64_t firstHistorianTurn=0;
    std::vector<bool> alternateRivers{};
};
struct StartingPackage {
    int owner=0, score=0, settlers=1;
    std::vector<std::string> technologies;
};
struct StartingBonuses {
    uint32_t randomState=0;
    std::vector<StartingPackage> packages;
};
struct ReplacementSite { int x=0,y=0;uint64_t attempts=0;bool found=false; };
ReplacementSite findReplacementSite(const Rules&,uint32_t seed,const std::vector<int>& terrain,
    const WorldSites&,const std::vector<std::array<int,2>>& cities,uint64_t turn,int64_t year,uint32_t& randomState);
// Terrain stages and subsequent first-player setup are independently verifiable.
GeneratedWorld generateWorld(const Rules& rules, uint32_t seed, const WorldSettings& settings);
WorldSites evaluateWorldSites(const Rules& rules, uint32_t seed, const std::vector<int>& terrain);
std::vector<size_t> worldRegions(const Rules& rules,const std::vector<int>& terrain);
GeneratedWorld prepareWorldStart(const Rules& rules, uint32_t seed, GeneratedWorld world);
GeneratedWorld prepareCivilizations(const Rules& rules,uint32_t seed,GeneratedWorld world,
                                   const std::string& civilization,int count,bool menu=false,bool customTribe=false);
std::string customTribeIdentity(const Rules& rules,uint32_t seed,const WorldSettings& settings,int count);
StartingBonuses evaluateStartingBonuses(const Rules& rules,const GeneratedWorld& world);
}
