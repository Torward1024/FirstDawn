#pragma once
#include "data/Rules.h"
#include <cstdint>
#include <functional>
#include <optional>

namespace firstdawn {
struct LandRouteCell {
    bool valid=false, land=false, city=false, road=false;
    int movement=1;
    int64_t stackCount=0;
};
struct LandRouteGrid {
    const LandNavigationRules& rules;
    const std::vector<std::pair<int,int>>& directions;
    int width,height;
    bool wrapX;
    std::function<LandRouteCell(int,int)> cell;
};
struct LandRouteField {
    int x=-1,y=-1;
    std::vector<int8_t> costs;
};
struct LandRouteResult {
    int direction=-1,cost=-1;
};
using RoutePoint=std::pair<int,int>;
LandRouteResult localLandRoute(const LandRouteGrid& grid,RoutePoint start,RoutePoint target,
                               bool singleMove,LandRouteField& field,int budget=999);
class LandSectors {
public:
    explicit LandSectors(const LandRouteGrid& terrain);
    std::optional<RoutePoint> waypoint(const LandRouteGrid& grid,RoutePoint start,RoutePoint target,LandRouteField& field) const;
    uint8_t links(int x,int y) const {return links_[size_t(x)*rows_+y];}
private:
    int columns_,rows_;
    std::vector<uint8_t> links_;
};
}
