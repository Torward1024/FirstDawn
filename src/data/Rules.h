#pragma once
#include "scrp/Json.h"
#include <string>
#include <vector>
#include <cstdint>
#include <utility>

namespace firstdawn {
struct TerrainRule {
    std::string id, name;
    int movement = 1;
    bool land = true;
    int color[3]{};
    uint64_t yield[3]{}; // food, shields, trade
};
struct UnitRule {
    std::string id, name;
    int movement = 3, sight = 1;
    bool foundCity = false;
    uint64_t cost = 1, populationCost = 0, foodSupport = 0;
};
struct CityEconomy {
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
    int terrain(const std::string& id) const;
    int unit(const std::string& id) const;
    bool parse(const scrp::JsonValue& root, std::string& error);
    bool load(std::string& error);
};
} // namespace firstdawn
