#include "CivilWar.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t add(uint64_t left, uint64_t right) {
    if (right > UINT64_MAX - left) throw std::overflow_error("Power or partition total overflow");
    return left + right;
}

uint64_t multiply(uint64_t left, uint64_t right) {
    if (left && right > UINT64_MAX / left) throw std::overflow_error("Power or partition product overflow");
    return left * right;
}

} // namespace
uint64_t civilWarDistance(const Rules& rules, int x, int y, int otherX, int otherY) {
    auto dx = uint64_t(std::abs(int64_t(x) - otherX));
    const auto dy = uint64_t(std::abs(int64_t(y) - otherY));
    if (rules.wrapX) dx = std::min(dx, uint64_t(rules.width) - dx);
    return std::max(dx, dy) + std::min(dx, dy) / 2;
}

namespace {
uint64_t distance(const Rules& rules, const CivilWarCity& from, const CivilWarCity& to) {
    return civilWarDistance(rules, from.x, from.y, to.x, to.y);
}
// Candidates arrive in native city-slot order. A tie keeps the first candidate.
uint64_t selectPalace(const Rules& rules, const std::vector<const CivilWarCity*>& candidates) {
    uint64_t palace = 0, minimum = UINT64_MAX;
    for (const auto* candidate : candidates) {
        uint64_t total = 0;
        for (const auto* other : candidates) total = add(total, distance(rules, *candidate, *other));
        if (!palace || total < minimum) {
            palace = candidate->id;
            minimum = total;
        }
    }
    return palace;
}
} // namespace

uint64_t fallbackPalace(const Rules& rules, std::vector<CivilWarCity> cities) {
    std::sort(cities.begin(), cities.end(), [](const auto& a, const auto& b) { return a.slot < b.slot; });
    std::vector<const CivilWarCity*> candidates;
    for (const auto& city : cities) candidates.push_back(&city);
    return selectPalace(rules, candidates);
}

std::optional<PowerStandings> calculatePowerStandings(const Rules& rules, const std::vector<PowerCensus>& census,
                                                      const std::vector<int>& previousRanks) {
    const auto& policy = rules.powerStandings;
    if (!policy.moneyDivisor || !policy.unitCostDivisor || census.empty())
        throw std::invalid_argument("Invalid power census");

    PowerStandings result;
    result.scores.resize(census.size());
    result.ranks.resize(census.size());
    if (previousRanks.size()==census.size()) result.ranks=previousRanks;
    std::vector<size_t> order;
    try {
        for (size_t slot = 0; slot < census.size(); ++slot) {
            const auto& player = census[slot];
            if (player.units.size() != rules.units.size()) throw std::invalid_argument("Invalid unit census");
            if (!player.active) {order.push_back(slot);continue;}
            uint64_t score = player.money / policy.moneyDivisor;
            score = add(score, multiply(player.population, policy.populationWeight));
            score = add(score, multiply(player.advances, policy.advanceWeight));
            uint64_t debt=0;
            for (size_t type = 0; type < player.units.size(); ++type) {
                const auto nativeCost = rules.units[type].cost / policy.unitCostDivisor;
                const auto units=player.units[type];
                if (units<0) debt=add(debt,multiply(uint64_t(-(units+1))+1,nativeCost));
                else score=add(score,multiply(uint64_t(units),nativeCost));
            }
            if (score>=debt) {result.scores[slot]=score-debt;order.push_back(slot);}
        }
    } catch (const std::overflow_error&) {
        return std::nullopt;
    }

    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return result.scores[a] > result.scores[b]; });
    for (size_t i=0;i<order.size();++i) result.ranks[order[i]]=int(census.size()-i);
    // DOS leaves negative scores below its -1 search sentinel. Further passes
    // keep writing to the last selected slot until it receives rank one.
    if (!order.empty() && order.size()<census.size()) result.ranks[order.back()]=1;
    return result;
}

bool civilWarCaptureEligible(const CivilWarPlanningRules& policy, bool humanVictim, bool palace,
                             uint64_t cityCount, int humanRank, int victimRank, bool specialCapture) {
    return !humanVictim && palace && !specialCapture &&
           cityCount >= uint64_t(policy.minimumCities) && humanRank < victimRank;
}

std::optional<CivilWarPlan> planCivilWar(const Rules& rules, std::vector<CivilWarCity> cities, int startX) {
    const auto& policy = rules.civilWarPlanning;
    if (policy.regionBalanceMultiplier < 1 || policy.transferNumerator < 1 || policy.denominatorBase < 1 ||
        policy.populationAdjustment < 0 || int64_t(policy.denominatorBase) + policy.populationAdjustment > policy.transferNumerator ||
        policy.minimumDistance < 0) throw std::invalid_argument("Invalid civil war planning policy");

    std::sort(cities.begin(), cities.end(), [](const auto& a, const auto& b) { return a.slot < b.slot; });
    std::set<uint64_t> ids;
    std::map<size_t, uint64_t> population;
    const CivilWarCity* anchor = nullptr;
    uint64_t total = 0;
    for (size_t i = 0; i < cities.size(); ++i) {
        const auto& city = cities[i];
        if (!city.id || !city.population || city.x < 0 || city.x >= rules.width || city.y < 0 || city.y >= rules.height ||
            !ids.insert(city.id).second || (i && city.slot == cities[i - 1].slot))
            throw std::invalid_argument("Invalid civil war city");
        auto& regionTotal = population[city.region];
        regionTotal = add(regionTotal, city.population);
        total = add(total, city.population);
        if (city.palace && (!anchor || city.x == startX)) anchor = &city;
    }
    if (!anchor) return std::nullopt;

    CivilWarPlan result;
    result.anchor = anchor->id;
    uint64_t loyal = population.at(anchor->region), rebels = 0;
    std::set<size_t> rebelRegions;
    for (const auto& [region, count] : population) {
        if (region == anchor->region) continue;
        if (rebels <= loyal) {
            rebels += count;
            rebelRegions.insert(region);
        } else {
            loyal += count;
        }
    }

    result.wholeRegions = rebels > loyal / uint64_t(policy.regionBalanceMultiplier) && rebels <= loyal;
    if (result.wholeRegions) {
        for (const auto& city : cities) {
            if (rebelRegions.count(city.region)) result.rebelCities.push_back(city.id);
        }
        result.movedPopulation = rebels;
    } else {
        // Ceiling of total * denominator / numerator, without multiplying a wide total.
        const auto numerator = uint64_t(policy.transferNumerator);
        const auto denominator = uint64_t(policy.denominatorBase) + uint64_t(policy.populationAdjustment);
        const uint64_t target = (total / numerator) * denominator +
                                ((total % numerator) * denominator + numerator - 1) / numerator;
        std::vector<std::pair<uint64_t, const CivilWarCity*>> candidates;
        for (const auto& city : cities) {
            const auto d = distance(rules, city, *anchor);
            if (d > uint64_t(policy.minimumDistance)) candidates.emplace_back(d, &city);
        }
        if (candidates.empty()) return std::nullopt;
        // Repeated DOS farthest-city scans visit this order, including ties.
        std::stable_sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        for (const auto& candidate : candidates) {
            result.rebelCities.push_back(candidate.second->id);
            result.movedPopulation += candidate.second->population;
            if (result.movedPopulation >= target) break;
        }
        if (result.movedPopulation < target) {
            // DOS keeps counting the last selected city once all eligible cities have moved.
            const auto last = candidates.back().second->population;
            const auto left = target - result.movedPopulation;
            result.movedPopulation = add(result.movedPopulation, multiply((left - 1) / last + 1, last));
        }
    }

    const std::set<uint64_t> moved(result.rebelCities.begin(), result.rebelCities.end());
    std::vector<const CivilWarCity*> rebelCities, loyalCities;
    for (const auto& city : cities) {
        if (moved.count(city.id)) rebelCities.push_back(&city);
        else if (city.id != result.anchor) loyalCities.push_back(&city);
    }
    result.rebelPalace = selectPalace(rules, rebelCities);
    result.loyalPalace = selectPalace(rules, loyalCities);
    return result;
}
} // namespace firstdawn
