#pragma once
#include "scrp/Json.h"
#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <array>

namespace firstdawn {
enum class Work { None, Road, Irrigation, Mine, Pollution };
enum class Specialist { Entertainer, Taxman, Scientist };
const char* specialistName(Specialist specialist);
int specialistKind(const std::string& name);
struct SpecialistRule {
    uint64_t minimumPopulation = 0;
    std::array<uint64_t,3> yield{}; // luxuries, taxes, science
};
const char* workName(Work work);
Work workKind(const std::string& name);
struct WorkRule {
    uint64_t turns = 0, bonus = 0;
    int result = -1; // -1 keeps the terrain; zero turns disables this work.
};
struct TerrainRule {
    std::string id, name;
    int movement = 1;
    bool land = true;
    int color[3]{};
    uint64_t yield[3]{}; // food, shields, trade
    std::array<WorkRule,3> work{}; // road, irrigation, mine
};
struct UnitRule {
    std::string id, name;
    int movement = 3, sight = 1;
    bool foundCity = false;
    uint64_t cost = 1, populationCost = 0, foodSupport = 0;
    uint64_t workPerTurn = 0;
};
struct ImprovementRules {
    WorkRule pollutionCleanup;
    uint64_t pollutionYieldDivisor = 2;
    int roadMovement = 1;
    bool cityRoad = true, citiesSupplyWater = false;
    std::vector<int> cityIrrigation, waterTerrains, selfWaterTerrains;
    std::vector<std::pair<int,int>> waterOffsets;
};
struct CityEconomy {
    std::array<SpecialistRule,3> specialists;
    std::array<Specialist,3> specialistCycle{};
    uint64_t populationPerStep = 0;
    uint64_t foodPerCitizen = 2, foodBoxBase = 10, foodBoxPerCitizen = 10;
    uint64_t centerMinimum[3]{2,1,1};
    uint64_t despotismThreshold = 3;
    int priority[3]{100,10,1};
    std::vector<std::pair<int,int>> radius;
    std::string defaultProduction;
};
struct Rules {
    scrp::JsonValue source;
    std::string id;
    int width = 80, height = 50, startX = 16, startY = 25, citySight = 2;
    bool wrapX = true, allowFirstStep = true;
    std::vector<TerrainRule> terrains;
    std::vector<UnitRule> units;
    std::vector<std::string> cityNames;
    CityEconomy economy;
    ImprovementRules improvements;
    int terrain(const std::string& id) const;
    int unit(const std::string& id) const;
    bool parse(const scrp::JsonValue& root, std::string& error);
    bool load(std::string& error);
};
} // namespace firstdawn
