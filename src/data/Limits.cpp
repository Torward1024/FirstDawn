#include "Limits.h"
#include "scrp/Config.h"
#include <stdexcept>

namespace firstdawn {
bool Limits::parse(const scrp::JsonValue& root, std::string& error) {
    try {
        Limits next; next.source = root;
        if (!root.isObject() || root["schema_version"].type != scrp::JsonValue::Type::Number || root["schema_version"].number != 1)
            throw std::runtime_error("Unsupported limit schema");
        auto limit = [&](const char* name, std::optional<uint64_t>& out) {
            if (!root.contains(name)) throw std::runtime_error(std::string("Missing limit: ") + name);
            const auto& value = root[name];
            if (value.isNull()) { out.reset(); return; }
            uint64_t number;
            if (!scrp::Json::readUInt64(value, number)) throw std::runtime_error(std::string("Invalid limit: ") + name);
            out = number;
        };
        limit("map_width", next.mapWidth); limit("map_height", next.mapHeight); limit("map_tiles", next.mapTiles);
        limit("units", next.units); limit("cities", next.cities); limit("city_population", next.population);
        limit("money", next.money); limit("turns", next.turns); limit("city_name_bytes", next.cityNameBytes);
        limit("research",next.research);
        if (root.contains("leader_name_bytes")) limit("leader_name_bytes",next.leaderNameBytes);
        if (root.contains("dos_turn_treasury")) limit("dos_turn_treasury",next.dosTurnTreasury);
        *this = std::move(next); error.clear(); return true;
    } catch (const std::exception& e) { error = std::string("limits.json: ") + e.what(); return false; }
}
bool Limits::load(std::string& error) {
    scrp::JsonValue root;
    return scrp::loadConfig("data/limits.json", root, &error) && parse(root, error);
}
} // namespace firstdawn
