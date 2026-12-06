#include "Game.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
void recordPowerSample(PowerHistory& history,const PowerStandingRules& policy,uint64_t turn,const std::vector<uint64_t>& scores) {
    const uint64_t index=turn/policy.turnsPerSample;
    if (index>=uint64_t(policy.graphSamples)) return;
    auto& row=history[unsigned(index)];
    row.clear();
    for (auto score:scores) row.push_back(uint8_t(std::min<uint64_t>(255,score/policy.graphDivisor)));
}

int Game::powerRanking(int owner) const {
    const auto* player = participant(owner);
    if (!player || player->slot <= 0 || size_t(player->slot) > powerRankings_.size()) return 0;
    return powerRankings_[size_t(player->slot - 1)];
}

void Game::refreshPowerStandings() {
    if (!rules_.powerStandings.enabled || !rules_.generation.native || participants_.empty()) return;
    std::vector<PowerCensus> census(rules_.competition.slots.size());
    auto invalidate=[&]() {
        powerRankings_.assign(census.size(),0);
        const uint64_t index=turn_/rules_.powerStandings.turnsPerSample;
        if (index<uint64_t(rules_.powerStandings.graphSamples)) powerHistory_.erase(unsigned(index));
    };
    for (auto& entry : census) entry.units.resize(rules_.units.size());
    for (const auto& player : participants_) {
        if (eliminated(player.owner)) continue;
        auto& entry = census.at(size_t(player.slot - 1));
        entry.active = true;
        entry.money = money(player.owner);
        entry.advances = researchAdvanceCount(player.owner);
        for (const auto& city : cities_) {
            if (city.owner != player.owner) continue;
            if (city.population > UINT64_MAX - entry.population) {
                invalidate();
                return;
            }
            entry.population += city.population;
        }
        if (dosTribeFlags_) {
            entry.units=reportedActiveForces(player.owner);
            const auto known=populationCensus_.find(player.owner);
            if (known!=populationCensus_.end()) entry.population=known->second;
        } else for (const auto& unit:units_) {
            if (unit.owner==player.owner) ++entry.units.at(size_t(unit.type));
        }
    }
    auto standings = calculatePowerStandings(rules_,census,powerRankings_);
    if (!standings) {invalidate();return;}
    powerRankings_ = std::move(standings->ranks);
    recordPowerSample(powerHistory_,rules_.powerStandings,turn_,standings->scores);
    if (campaignCouncil() && turn_>200 && powerRanking()==7 &&
        std::count_if(cities_.begin(),cities_.end(),[](const City& c){return !c.owner;})>4 &&
        std::none_of(units_.begin(),units_.end(),[&](const Unit& u){return !u.owner && rules_.units[size_t(u.type)].ability=="nuclear";})) {
        for (const auto& player:participants_) if (player.owner && atPeace(0,player.owner) &&
            std::count_if(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==player.owner;})>1)
            surpriseAttacks_.try_emplace(player.owner,false);
    }
}

bool Game::capitalLossEligible(const City& capital) const {
    if (!rules_.powerStandings.enabled || !rules_.generation.native || !capital.owner ||
        !capital.buildings.count("palace") || !participant(capital.owner)) return false;
    const auto count = std::count_if(cities_.begin(), cities_.end(), [&](const auto& city) { return city.owner == capital.owner; });
    return civilWarCaptureEligible(rules_.civilWarPlanning, false, true, uint64_t(count), powerRanking(), powerRanking(capital.owner));
}

std::optional<CivilWarPlan> Game::civilWarPlan(EntityId id) const {
    const auto capital = std::find_if(cities_.begin(), cities_.end(), [&](const auto& city) { return city.id == id; });
    if (capital == cities_.end() || !capitalLossEligible(*capital)) return std::nullopt;
    const int owner = capital->owner;
    const auto* victim = participant(owner);

    // The native allocator checks city and ordinary-unit counts, including inactive slots.
    std::vector<bool> occupied(rules_.competition.slots.size(), false);
    for (const auto& city : cities_) {
        if (const auto* player = participant(city.owner)) occupied.at(size_t(player->slot - 1)) = true;
    }
    for (const auto& unit : units_) {
        const auto& type = rules_.units.at(size_t(unit.type));
        if (!type.foundCity && type.ability != "nuclear") {
            if (const auto* player = participant(unit.owner)) occupied.at(size_t(player->slot - 1)) = true;
        }
    }
    const auto free = std::find(occupied.begin(), occupied.end(), false);
    if (free == occupied.end()) return std::nullopt;
    const int slot = int(free - occupied.begin()) + 1;
    const auto* human = participant(0);
    if (turn_ && human && slot == human->slot) return std::nullopt;

    std::vector<size_t> fallback;
    if (replacementSites_.region.size() != tiles_.size()) {
        std::vector<int> terrain;
        terrain.reserve(tiles_.size());
        for (const auto& tile : tiles_) terrain.push_back(tile.terrain);
        fallback = worldRegions(rules_, terrain);
    }
    const auto& regions = fallback.empty() ? replacementSites_.region : fallback;
    std::vector<CivilWarCity> cities;
    for (const auto& city : cities_) {
        if (city.owner != owner) continue;
        const auto region = regions.at(size_t(city.y) * rules_.width + city.x);
        cities.push_back({city.id, city.planningSlot, city.population, city.x, city.y, region, city.buildings.count("palace") != 0});
    }
    try {
        auto plan = planCivilWar(rules_, std::move(cities), victim->x);
        if (plan) plan->rebelSlot = slot;
        return plan;
    } catch (const std::overflow_error&) {
        return std::nullopt;
    }
}
} // namespace firstdawn
