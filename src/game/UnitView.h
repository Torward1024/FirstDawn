#pragma once
#include "Game.h"
#include <algorithm>

namespace firstdawn {
inline bool playerCanSelect(const Unit& unit) {
    return unit.owner == 0 && !unit.transport;
}
inline bool unitVisibleOnMap(const Unit& unit, const Tile* tile, bool reveal) {
    return !unit.transport && (unit.owner == 0 || reveal || (tile && tile->visible));
}
inline bool cityKnownOnMap(const City& city, const Tile* tile, bool reveal) {
    return city.owner == 0 || reveal || (tile && tile->explored);
}
inline EntityId nextPlayerUnit(const std::vector<Unit>& units, EntityId selected, bool cycle) {
    const auto current = std::find_if(units.begin(), units.end(), [&](const Unit& unit) { return unit.id == selected; });
    const auto start = current == units.end() ? size_t(0) : size_t(current - units.begin()) + (cycle ? 1 : 0);
    for (size_t n = 0; n < units.size(); ++n) {
        const auto& unit = units[(start + n) % units.size()];
        if (playerCanSelect(unit) && unit.moves > 0 && unit.activity == Activity::Active) return unit.id;
    }
    if (current != units.end() && playerCanSelect(*current)) return current->id;
    const auto fallback = std::find_if(units.begin(), units.end(), playerCanSelect);
    return fallback == units.end() ? 0 : fallback->id;
}
} // namespace firstdawn
