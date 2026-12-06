#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace firstdawn;
namespace {
using J = scrp::JsonValue;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

J parse(const std::string& text) {
    J value;
    std::string error;
    if (!scrp::Json::parse(text, value, &error)) throw std::runtime_error("Invalid test JSON: " + error);
    return value;
}

J& field(J& object, const char* key) {
    for (auto& entry : object.object) if (entry.first == key) return entry.second;
    throw std::runtime_error(std::string("Missing test field: ") + key);
}

uint64_t counter(const J& value) {
    uint64_t result;
    require(scrp::Json::readUInt64(value, result), "Invalid counter in numeric fixture");
    return result;
}

void checkStandings(const Rules& rules, const J& cases) {
    require(cases.size() == 40, "Missing power standings cases");
    for (size_t index = 0; index < cases.size(); ++index) {
        const auto& row = cases.at(index);
        std::vector<PowerCensus> census;
        for (const auto& player : row["players"].array) {
            PowerCensus nation;
            nation.active = player["active"].boolean;
            nation.money = counter(player["money"]);
            nation.population = counter(player["population"]);
            nation.advances = counter(player["advances"]);
            nation.units.resize(rules.units.size());
            for (const auto& pair : player["units"].array)
                nation.units.at(size_t(pair.at(0).asInt())) = counter(pair.at(1));
            census.push_back(std::move(nation));
        }
        const auto result = calculatePowerStandings(rules, census);
        const auto& expected = row["expected"];
        require(result && result->scores.size() == expected["scores"].size() &&
                result->ranks.size() == expected["ranks"].size(), "Invalid standing sizes");
        for (size_t i = 0; i < census.size(); ++i) {
            const auto context = " in standings case " + std::to_string(index) + ", slot " + std::to_string(i + 1);
            require(result->scores[i] == counter(expected["scores"].at(i)), "Score mismatch" + context);
            require(result->ranks[i] == expected["ranks"].at(i).asInt(), "Rank mismatch" + context);
        }
    }
    std::vector<PowerCensus> wide(3);
    std::vector<PowerCensus> signedCensus(3);
    for (auto& player : signedCensus) {
        player.active = true;
        player.units.resize(rules.units.size());
    }
    signedCensus[0].units.at(size_t(rules.unit("settlers"))) = -1;
    signedCensus[1].money = rules.powerStandings.moneyDivisor;
    const auto signedResult = calculatePowerStandings(rules, signedCensus, {1, 2, 3});
    require(signedResult && signedResult->ranks == std::vector<int>{1, 3, 1} && signedResult->scores[0] == 0,
            "Native negative field tally must retain the previous rank");
    for (auto& player : wide) player.units.resize(rules.units.size());
    wide[0].active = wide[1].active = true;
    wide[0].advances = 9007199254740992ULL;
    wide[1].advances = wide[0].advances + 1;
    wide[0].money = wide[1].money = UINT64_MAX;
    wide[2].population = UINT64_MAX;
    const auto result = calculatePowerStandings(rules, wide);
    require(result && result->ranks == std::vector<int>{2, 3, 1}, "Inexact wide standings");
    require(result->scores[1] == UINT64_MAX / 32 + wide[1].advances && result->scores[2] == 0,
            "Incorrect wide or inactive power score");
    wide[2].active = true;
    require(!calculatePowerStandings(rules, wide), "Overflowing power score must be unknown");
}

void checkCaptureGate(const Rules& rules, const J& cases) {
    require(cases.size() == 96, "Missing capture gates");
    for (size_t i = 0; i < cases.size(); ++i) {
        const auto& row = cases.at(i);
        const bool requested = civilWarCaptureEligible(rules.civilWarPlanning, row["human_victim"].boolean,
            row["palace"].boolean, counter(row["cities"]), row["human_rank"].asInt(),
            row["victim_rank"].asInt(), row["special"].boolean);
        require(requested == row["expected"]["requested"].boolean, "Capture gate mismatch in case " + std::to_string(i));
        // The fixture records the native fallback even though the game only exposes a plan.
        require(row["expected"]["fallback"].boolean == (requested && !row["initializer_success"].boolean),
                "Unexpected native fallback in case " + std::to_string(i));
    }
}

// The oracle records DOS slot numbers. Game ID zero denotes a missing palace.
uint64_t cityId(const J& slot) {
    const auto index = counter(slot);
    return index == 65535 ? 0 : index + 1;
}

void checkPartitions(Rules rules, const J& cases) {
    require(cases.size() == 40, "Missing partition cases");
    for (size_t i = 0; i < cases.size(); ++i) {
        const auto& row = cases.at(i);
        const auto& expected = row["expected"];
        rules.civilWarPlanning.populationAdjustment = row["adjustment"].asInt();
        std::vector<CivilWarCity> cities;
        for (const auto& city : row["cities"].array) {
            cities.push_back({cityId(city["slot"]), counter(city["slot"]), counter(city["population"]),
                city["x"].asInt(), city["y"].asInt(), size_t(counter(city["region"])), city["palace"].boolean});
        }
        std::reverse(cities.begin(), cities.end());
        const auto plan = planCivilWar(rules, cities, row["start_x"].asInt());
        const auto context = " in partition case " + std::to_string(i);
        require(plan.has_value(), "Missing plan" + context);
        std::vector<uint64_t> transfers;
        for (const auto& slot : expected["transfers"].array) transfers.push_back(cityId(slot));
        require(plan->anchor == cityId(expected["anchor"]), "Anchor mismatch" + context);
        require(plan->wholeRegions == expected["whole_regions"].boolean, "Region choice mismatch" + context);
        require(plan->rebelCities == transfers, "Transfer order mismatch" + context);
        require(plan->movedPopulation == counter(expected["moved_population"]), "Population counter mismatch" + context);
        require(plan->rebelPalace == cityId(expected["rebel_palace"]), "Rebel palace mismatch" + context);
        require(plan->loyalPalace == cityId(expected["loyal_palace"]), "Loyal palace mismatch" + context);
    }
}

void checkFood(const Rules& rules, const Limits& limits, const J& cases) {
    require(cases.size() == 90, "Missing food box cases");
    auto script = parse(R"({"commands":[],"setup":{"year":1,"power_rankings":[0,0,0,0,0,0,0],
        "default_terrain":"grassland","units":[],"cities":[
        {"id":10,"x":10,"y":10,"name":"Home"},{"id":20,"x":20,"y":20,"owner":2,"name":"Rival"}]}})");
    auto& setup = field(script, "setup");
    auto& ranks = field(setup, "power_rankings").array;
    for (int difficulty = 0; difficulty < 5; ++difficulty) {
        Game game(rules, limits);
        game.newGame(1, "romans", difficulty);
        for (const int year : {-1, 0, 1800}) for (const int rank : {0, 6, 7}) {
            // The native comparison includes zero. The playable calendar advances from 1 BC to AD 1.
            field(setup, "year").number = year == 0 ? 1 : year;
            for (size_t i = 0; i < ranks.size(); ++i) ranks[i].number = rank ? int(i + 1) : 0;
            if (rank) std::swap(ranks.front(), ranks.at(size_t(rank - 1)));
            std::string error;
            if (!game.scenario(script, error)) throw std::runtime_error("Food scenario: " + error);
            require(game.powerRanking() == rank, "Incorrect saved human rank in food scenario");
            for (const bool human : {false, true}) {
                const auto& rows = cases.array;
                const auto match = std::find_if(rows.begin(), rows.end(), [&](const J& row) {
                    return row["difficulty"].asInt() == difficulty && row["year"].asInt() == year &&
                           row["rank"].asInt() == rank && row["human"].boolean == human;
                });
                require(match != rows.end(), "Missing food box combination");
                require(game.cityOutput(human ? 10 : 20).foodBox == 2 * counter((*match)["factor"]),
                    "Food box mismatch at difficulty " + std::to_string(difficulty) + ", year " +
                    std::to_string(year) + ", rank " + std::to_string(rank) + (human ? ", human" : ", rival"));
            }
        }
    }
}
}

int main() {
    try {
        require(scrp::Vfs::mountDir("assets"), "Cannot mount test assets");
        Rules rules;
        Limits limits;
        std::string error;
        if (!rules.load(error) || !limits.load(error)) throw std::runtime_error(error);
        std::ifstream stream("tests/fixtures/power_civil_war.json");
        require(bool(stream), "Cannot open numeric fixture");
        const auto fixture = parse(std::string(std::istreambuf_iterator<char>(stream), {}));
        checkStandings(rules, fixture["power"]);
        checkCaptureGate(rules, fixture["gates"]);
        checkPartitions(rules, fixture["plans"]);
        checkFood(rules, limits, fixture["food"]);
        std::cout << "Power and civil war: 266 native cases passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
