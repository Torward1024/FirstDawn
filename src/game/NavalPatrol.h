#pragma once
#include "Settlement.h"
#include <functional>
#include <optional>

namespace firstdawn {
class Game;
struct Unit;
bool adjacentNavalContact(const Game& game,const Unit& ship);
std::optional<std::pair<int,int>> sampleNavalFrontier(const Rules& rules,int x,int y,
    const std::function<int(int)>& draw,const std::function<bool(int,int)>& uncolonizedLand);
int64_t navalPatrolScore(const RivalLandRules& rules,const SettlementRoam& vicinity,bool seaOrObserved,
    bool friendly,int terrainDefense,int roll,int direction,int heading);
}
