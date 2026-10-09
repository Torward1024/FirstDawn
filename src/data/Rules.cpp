#include "Rules.h"
#include "scrp/Config.h"
#include "scrp/Utf8.h"
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include <limits>

namespace firstdawn {
namespace {
using J = scrp::JsonValue;
int integer(const J& node, const char* name, int min, int max) {
    const auto& value = node[name];
    if (value.type != J::Type::Number || !std::isfinite(value.number) ||
        std::floor(value.number) != value.number || value.number < min || value.number > max)
        throw std::runtime_error(std::string("Invalid integer: ") + name);
    return value.asInt();
}
std::string string(const J& node, const char* name) {
    const auto& value = node[name];
    if (value.type != J::Type::String || value.str.empty() || !scrp::Utf8::valid(value.str))
        throw std::runtime_error(std::string("Invalid string: ") + name);
    return value.str;
}
bool boolean(const J& node, const char* name) {
    if (node[name].type != J::Type::Bool) throw std::runtime_error(std::string("Invalid boolean: ") + name);
    return node[name].boolean;
}
void arrayInts(const J& node, const char* name, int* out, int count, int max) {
    const auto& values = node[name];
    if (!values.isArray() || values.size() != size_t(count)) throw std::runtime_error(std::string("Invalid array: ") + name);
    for (int i = 0; i < count; ++i) {
        const auto& value = values.at(i);
        if (value.type != J::Type::Number || std::floor(value.number) != value.number || value.number < 0 || value.number > max)
            throw std::runtime_error(std::string("Invalid array value: ") + name);
        out[i] = value.asInt();
    }
}
}
int Rules::terrain(const std::string& name) const {
    for (size_t i = 0; i < terrains.size(); ++i) if (terrains[i].id == name) return int(i);
    return -1;
}
int Rules::unit(const std::string& name) const {
    for (size_t i = 0; i < units.size(); ++i) if (units[i].id == name) return int(i);
    return -1;
}
bool Rules::parse(const scrp::JsonValue& root, std::string& error) {
    try {
        Rules next; next.source = root;
        if (!root.isObject() || integer(root, "schema_version", 1, 1) != 1) throw std::runtime_error("Unsupported rules schema");
        next.id = string(root, "id");
        const auto& world = root["world"];
        next.width = integer(world, "width", 8, std::numeric_limits<int>::max());
        next.height = integer(world, "height", 8, std::numeric_limits<int>::max());
        next.startX = integer(world, "start_x", 0, next.width - 1); next.startY = integer(world, "start_y", 1, next.height - 2);
        next.wrapX = boolean(world, "wrap_x");
        next.allowFirstStep = boolean(root["movement"], "allow_first_step");
        next.citySight = integer(root["cities"], "sight", 0, std::numeric_limits<int>::max());
        const auto& names = root["cities"]["names"];
        if (!names.isArray() || names.array.empty()) throw std::runtime_error("Missing city names");
        for (const auto& name : names.array) {
            if (name.type != J::Type::String || name.str.empty() || !scrp::Utf8::valid(name.str)) throw std::runtime_error("Invalid city name");
            next.cityNames.push_back(name.str);
        }
        if (!root["terrains"].isArray() || root["terrains"].array.empty())
            throw std::runtime_error("Missing terrains");
        std::unordered_set<std::string> ids;
        for (const auto& node : root["terrains"].array) {
            TerrainRule t; t.id = string(node, "id"); t.name = string(node, "name");
            if (!ids.insert(t.id).second) throw std::runtime_error("Duplicate terrain id");
            t.movement = integer(node, "movement", 1, std::numeric_limits<int>::max() / 3); t.land = boolean(node, "land");
            arrayInts(node, "color", t.color, 3, 255);
            next.terrains.push_back(t);
        }
        if (!root["units"].isArray() || root["units"].array.empty())
            throw std::runtime_error("Missing units");
        ids.clear();
        for (const auto& node : root["units"].array) {
            UnitRule u; u.id = string(node, "id"); u.name = string(node, "name");
            if (!ids.insert(u.id).second) throw std::runtime_error("Duplicate unit id");
            u.movement = integer(node, "movement_thirds", 1, std::numeric_limits<int>::max()); u.sight = integer(node, "sight", 0, std::numeric_limits<int>::max());
            u.foundCity = boolean(node, "found_city");
            next.units.push_back(u);
        }
        for (const auto* name : {"ocean", "grassland", "arctic"})
            if (next.terrain(name) < 0) throw std::runtime_error(std::string("Generator requires terrain: ") + name);
        if (next.terrains[next.terrain("ocean")].land || !next.terrains[next.terrain("grassland")].land)
            throw std::runtime_error("Invalid ocean/grassland movement domain");
        if (next.unit(root["start_unit"].asString()) < 0) throw std::runtime_error("Unknown starting unit");
        const auto& generator = root["generator"];
        if (!generator["continents"].isArray() || generator["continents"].array.empty())
            throw std::runtime_error("Missing continent definitions");
        for (const auto& continent : generator["continents"].array) {
            integer(continent, "x", 0, next.width - 1); integer(continent, "y", 0, next.height - 1);
            integer(continent, "radius_x", 1, next.width); integer(continent, "radius_y", 1, next.height);
        }
        if (!generator["land_weights"].isObject() || generator["land_weights"].object.empty()) throw std::runtime_error("Missing land weights");
        for (const auto& field : generator["land_weights"].object) {
            const int index = next.terrain(field.first);
            if (index < 0 || !next.terrains[index].land || field.second.type != J::Type::Number ||
                std::floor(field.second.number) != field.second.number || field.second.number < 1 || field.second.number > 1000)
                throw std::runtime_error("Invalid land weight: " + field.first);
        }
        *this = std::move(next); error.clear(); return true;
    } catch (const std::exception& e) { error = std::string("rules.json: ") + e.what(); return false; }
}
bool Rules::load(std::string& error) {
    scrp::JsonValue root;
    return scrp::loadConfig("data/rules.json", root, &error) && parse(root, error);
}
} // namespace firstdawn
