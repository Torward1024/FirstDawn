#pragma once
#include "data/Rules.h"
#include <functional>

namespace firstdawn {
struct LandRouteCell {
    bool valid=false, land=false, city=false, road=false;
    int movement=1;
    int64_t defense=0;
};
// The callback receives wrapped world coordinates. Defense is the native
// local defender estimate, not a terrain percentage or an attack probability.
// Returns a zero-based JSON direction, or -1 when the local search fails.
int localLandRoute(const LandNavigationRules& rules,
                   const std::vector<std::pair<int,int>>& directions,
                   int width,int height,bool wrapX,int x,int y,int targetX,int targetY,
                   bool singleMove,const std::function<LandRouteCell(int,int)>& cell);
}
