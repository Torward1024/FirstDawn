#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace firstdawn {
struct LaborTile { int x,y; std::array<uint64_t,3> yield; };
std::vector<LaborTile> allocateCityLabor(std::vector<LaborTile> tiles,std::array<uint64_t,3> center,
    uint64_t population,uint64_t foodNeed,uint64_t support,const std::array<int,3>& weights,
    std::vector<LaborTile> retained = {},uint64_t specialists=0,bool civilDisorder=false);
}
