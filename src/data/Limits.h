#pragma once
#include "scrp/Json.h"
#include <cstdint>
#include <optional>
#include <string>

namespace firstdawn {
struct Limits {
    scrp::JsonValue source;
    std::optional<uint64_t> mapWidth, mapHeight, mapTiles, units, cities, population, money, research, turns, cityNameBytes;
    std::optional<uint64_t> leaderNameBytes,dosTurnTreasury;
    bool parse(const scrp::JsonValue& value, std::string& error);
    bool load(std::string& error);
    static bool allows(const std::optional<uint64_t>& maximum, uint64_t count) { return !maximum || count <= *maximum; }
};
} // namespace firstdawn
