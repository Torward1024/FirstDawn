#pragma once
#include "Game.h"
#include <algorithm>
#include <utility>

namespace firstdawn {
inline bool playerCanSelect(const Unit& unit) {
    return unit.owner==0 && (!unit.transport || unit.activity==Activity::Active);
}
inline bool unitVisibleOnMap(const Unit& unit, bool observed, bool reveal) {
    return !unit.transport && (unit.owner == 0 || reveal || observed);
}
inline bool cityKnownOnMap(const City& city, const Tile* tile, bool reveal) {
    return city.owner == 0 || reveal || (tile && tile->explored && city.lastSeenPopulation.value_or(city.population)>0);
}
inline EntityId nextPlayerUnit(const std::vector<Unit>& units, EntityId selected, bool cycle) {
    const auto current = std::find_if(units.begin(), units.end(), [&](const Unit& unit) { return unit.id == selected; });
    const Unit* first=nullptr;
    const Unit* next=nullptr;
    auto precedes=[](const Unit& a,const Unit& b) {
        return std::make_pair(a.rosterSlot,a.id)<std::make_pair(b.rosterSlot,b.id);
    };
    for (const auto& unit:units) {
        if (!playerCanSelect(unit) || unit.moves<=0 || unit.activity!=Activity::Active) continue;
        if (unit.id==selected && !cycle) return unit.id;
        if (!first || precedes(unit,*first)) first=&unit;
        if (current!=units.end() && playerCanSelect(*current) && precedes(*current,unit) && (!next || precedes(unit,*next))) next=&unit;
    }
    if (next) return next->id;
    if (first) return first->id;
    if (current != units.end() && playerCanSelect(*current)) return current->id;
    const auto fallback = std::find_if(units.begin(), units.end(), playerCanSelect);
    return fallback == units.end() ? 0 : fallback->id;
}
} // namespace firstdawn
