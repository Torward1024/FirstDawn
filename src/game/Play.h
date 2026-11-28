#pragma once
#include <cstdint>
#include <string>

namespace firstdawn {
struct PlayOptions {
    std::string base, resources, saveDirectory, script, capture, language, civilization;
    std::string leader, setupScreen, mapSize, saleBuilding, productionHelp, report, cityEvent;
    int cityTab = 0;
    int difficulty = -1;
    int competition = -1;
    uint32_t seed = 1;
    bool scenarioStart = false, earth = false;
    bool smoke = false, diagnostic = false, reveal = false, simulate = false, catalog = false, budget = false, purchase = false, buildings = false, production = false, city = false;
};
int play(const PlayOptions& options);
}
