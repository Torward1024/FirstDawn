#pragma once
#include "Game.h"
#include <algorithm>

namespace firstdawn {
struct UnitOrderEntry {
    std::optional<Order> order;
    const char* label;
    int terrain=-1;
    bool enabled=true;
};

// DOS builds this menu from the active unit, improvements and discoveries every time it opens.
inline std::vector<UnitOrderEntry> unitOrders(const Game& game,const Unit& unit) {
    const auto& rules=game.rules();
    const auto& type=rules.units.at(size_t(unit.type));
    const auto& cell=*game.tile(unit.x,unit.y);
    const auto* town=game.cityAt(unit.x,unit.y);
    std::vector<UnitOrderEntry> rows{{Order::Skip,"order.none"}};
    if (type.workPerTurn) {
        rows.push_back({Order::FoundCity,town ? "order.join" : "order.found"});
        if (!cell.road) rows.push_back({Order::Road,"order.road"});
        else if (!cell.railroad && game.knows(rules.improvements.railroadTechnology,unit.owner))
            rows.push_back({Order::Railroad,"order.railroad"});
        const auto& ground=rules.terrains.at(size_t(cell.terrain));
        for (const auto work:{Work::Irrigation,Work::Mine}) {
            const auto& target=ground.work[size_t(work)-1];
            const bool water=work==Work::Irrigation;
            if (!target.turns || (water ? cell.irrigation : cell.mine)) continue;
            rows.push_back({water ? Order::Irrigate : Order::Mine,
                target.result>=0 ? (water ? "order.change_irrigation" : "order.change_mine") : (water ? "order.irrigate" : "order.mine"),
                target.result,!water || target.result>=0 || game.irrigationWater(unit.x,unit.y)});
        }
        if (cell.pollution) rows.push_back({Order::CleanPollution,"order.clean"});
        rows.push_back({Order::Fortress,"order.fortress",-1,game.knows(rules.improvements.fortressTechnology,unit.owner)});
    } else if (type.domain==Domain::Land) rows.push_back({Order::Fortify,"order.fortify"});
    rows.push_back({Order::Wait,"order.wait"});
    rows.push_back({Order::Sentry,"order.sentry"});
    rows.push_back({Order::GoTo,"order.goto"});
    if ((cell.road || cell.irrigation || cell.mine || cell.railroad) && type.canPillage) rows.push_back({Order::Pillage,"order.pillage"});
    if (town) rows.push_back({Order::HomeCity,"order.home_key"});
    if ((type.capacity || type.carrier) && std::any_of(game.units().begin(),game.units().end(),[&](const Unit& other) {
        return other.id!=unit.id && other.owner==unit.owner && other.x==unit.x && other.y==unit.y;
    })) rows.push_back({Order::Unload,"order.unload_key"});
    rows.push_back({std::nullopt,"",-1,false});
    rows.push_back({Order::Disband,"order.disband_key"});
    return rows;
}
} // namespace firstdawn
