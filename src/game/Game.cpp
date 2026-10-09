#include "Game.h"
#include "scrp/Rng.h"
#include "scrp/Utf8.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <unordered_set>

namespace firstdawn {
namespace {
using J = scrp::JsonValue;
J num(double n) { J value; value.type = J::Type::Number; value.number = n; return value; }
J text(const std::string& s) { J value; value.type = J::Type::String; value.str = s; return value; }
J array() { J value; value.type = J::Type::Array; return value; }
J object() { J value; value.type = J::Type::Object; return value; }
void put(J& value, const char* key, J field) { value.object.emplace_back(key, std::move(field)); }
int integer(const J& value, const char* key, int lo, int hi) {
    const auto& v = value[key];
    if (v.type != J::Type::Number || !std::isfinite(v.number) || std::floor(v.number) != v.number || v.number < lo || v.number > hi)
        throw std::runtime_error(std::string("Invalid save field: ") + key);
    return v.asInt();
}
std::string signature(const J& value) {
    std::string result, error;
    if (!scrp::Json::stringify(value, result, &error)) throw std::runtime_error(error);
    return result;
}
}
int Game::wrap(int64_t x) const {
    if (!rules_.wrapX) return x < std::numeric_limits<int>::min() || x > std::numeric_limits<int>::max() ? -1 : int(x);
    return int((int64_t(x) % rules_.width + rules_.width) % rules_.width);
}
const Tile* Game::tile(int x, int y) const {
    x = wrap(x);
    if (x < 0 || x >= rules_.width || y < 0 || y >= rules_.height || tiles_.empty()) return nullptr;
    return &tiles_[size_t(y) * rules_.width + x];
}
const Unit* Game::unit(EntityId id) const {
    for (const auto& u : units_) if (u.id == id) return &u;
    return nullptr;
}
const City* Game::cityAt(int x, int y) const {
    x = wrap(x); for (const auto& city : cities_) if (city.x == x && city.y == y) return &city;
    return nullptr;
}
bool Game::hasGarrison(const City& city) const {
    return std::any_of(units_.begin(), units_.end(), [&](const Unit& u) { return u.x == city.x && u.y == city.y && u.activity != Activity::Active; });
}
void Game::newGame(uint32_t seed) {
    if (!Limits::allows(limits_.mapWidth, rules_.width) || !Limits::allows(limits_.mapHeight, rules_.height) ||
        !Limits::allows(limits_.mapTiles, uint64_t(rules_.width) * rules_.height) || !Limits::allows(limits_.units, 1))
        throw std::runtime_error("Starting world exceeds limits.json");
    if (size_t(rules_.width) > tiles_.max_size() / size_t(rules_.height)) throw std::runtime_error("Map allocation size overflow");
    seed_ = seed; turn_ = money_ = 0; nextId_ = 1; units_.clear(); cities_.clear(); noticeArguments_.clear();
    tiles_.assign(size_t(rules_.width) * rules_.height, {});
    scrp::Rng rng(seed);
    const auto& generator = rules_.source["generator"];
    int total = 0; for (const auto& field : generator["land_weights"].object) total += field.second.asInt();
    for (int y = 0; y < rules_.height; ++y) for (int x = 0; x < rules_.width; ++x) {
        int terrain = rules_.terrain("ocean");
        for (const auto& continent : generator["continents"].array) {
            double dx = std::abs(x - continent["x"].asInt());
            if (rules_.wrapX) dx = std::min(dx, rules_.width - dx);
            dx /= continent["radius_x"].asInt();
            const double dy = double(y - continent["y"].asInt()) / continent["radius_y"].asInt();
            if (dx * dx + dy * dy < 1 + rng.range(-.18f, .18f)) {
                int pick = rng.rangeInt(1, total);
                for (const auto& field : generator["land_weights"].object) {
                    pick -= field.second.asInt(); if (pick <= 0) { terrain = rules_.terrain(field.first); break; }
                }
                break;
            }
        }
        if (y == 0 || y == rules_.height - 1) terrain = rules_.terrain("arctic");
        tiles_[size_t(y) * rules_.width + x].terrain = terrain;
    }
    // A safe starting area is a development-generator policy, not a DOS algorithm.
    for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
        const int x = wrap(rules_.startX + dx), y = rules_.startY + dy;
        if (tile(x, y)) tiles_[size_t(y) * rules_.width + x].terrain = rules_.terrain("grassland");
    }
    const int type = rules_.unit(rules_.source["start_unit"].asString());
    units_.push_back({nextId_++, type, rules_.startX, rules_.startY, rules_.units[type].movement});
    updateVision();
}
void Game::updateVision() {
    for (auto& t : tiles_) t.visible = false;
    auto reveal = [&](int cx, int cy, int radius) {
        const int minY = int(std::max<int64_t>(0, int64_t(cy) - radius)), maxY = int(std::min<int64_t>(rules_.height - 1, int64_t(cy) + radius));
        int64_t minX = int64_t(cx) - radius, maxX = int64_t(cx) + radius;
        if (rules_.wrapX && int64_t(radius) * 2 + 1 >= rules_.width) { minX = 0; maxX = rules_.width - 1; }
        if (!rules_.wrapX) { minX = std::max<int64_t>(0, minX); maxX = std::min<int64_t>(rules_.width - 1, maxX); }
        for (int y = minY; y <= maxY; ++y) for (int64_t wx = minX; wx <= maxX; ++wx) {
            const int x = wrap(wx); auto& t = tiles_[size_t(y) * rules_.width + x]; t.explored = t.visible = true;
        }
    };
    for (const auto& u : units_) reveal(u.x, u.y, rules_.units[u.type].sight);
    for (const auto& c : cities_) reveal(c.x, c.y, rules_.citySight);
}
bool Game::apply(const Command& command, std::string& message) {
    noticeArguments_.clear();
    auto fail = [&](const char* reason) { message = reason; return false; };
    if (tiles_.empty()) return fail("notice.no_game");
    if (command.order == Order::EndTurn) {
        if (turn_ == std::numeric_limits<uint64_t>::max() || !Limits::allows(limits_.turns, turn_ + 1)) return fail("notice.turn_limit");
        ++turn_; for (auto& u : units_) u.moves = rules_.units[u.type].movement;
        updateVision(); message = "notice.new_turn"; return true;
    }
    auto it = std::find_if(units_.begin(), units_.end(), [&](const Unit& u) { return u.id == command.unit; });
    if (it == units_.end()) return fail("notice.no_unit");
    if (it->moves <= 0) return fail("notice.no_movement");
    if (command.order == Order::Skip) { it->moves = 0; message = "notice.skipped"; return true; }
    if (command.order == Order::Move) {
        if (command.dx < -1 || command.dx > 1 || command.dy < -1 || command.dy > 1 || (command.dx == 0 && command.dy == 0)) return fail("notice.invalid_direction");
        const int x = wrap(int64_t(it->x) + command.dx), y = it->y + command.dy;
        const Tile* target = tile(x, y);
        if (!target) return fail("notice.world_edge");
        const auto& terrain = rules_.terrains[target->terrain];
        if (!terrain.land) return fail("notice.needs_ship");
        const int cost = terrain.movement * 3;
        if (cost > it->moves && !(rules_.allowFirstStep && it->moves == rules_.units[it->type].movement)) {
            it->moves = 0; message = "notice.insufficient_movement"; return true;
        }
        it->x = x; it->y = y; it->moves = std::max(0, it->moves - cost);
        updateVision(); message = "terrain." + terrain.id; return true;
    }
    if (command.order == Order::FoundCity) {
        if (!rules_.units[it->type].foundCity) return fail("notice.cannot_found");
        if (cityAt(it->x, it->y)) return fail("notice.city_exists");
        if (!rules_.terrains[tile(it->x, it->y)->terrain].land) return fail("notice.land_city");
        const auto name = command.name.empty() ? suggestedCityName() : command.name;
        if (!scrp::Utf8::valid(name) || !Limits::allows(limits_.cityNameBytes, name.size()) || std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; }))
            return fail("notice.invalid_name");
        if (!Limits::allows(limits_.cities, uint64_t(cities_.size()) + 1) || !Limits::allows(limits_.population, 1)) return fail("notice.city_limit");
        if (nextId_ == std::numeric_limits<EntityId>::max()) return fail("notice.id_overflow");
        cities_.push_back({nextId_++, it->x, it->y, 1, name});
        units_.erase(it); updateVision(); noticeArguments_ = {{"city", name}}; message = "notice.city_founded"; return true;
    }
    return fail("notice.unsupported_order");
}
std::string Game::suggestedCityName() const {
    for (const auto& name : rules_.cityNames) {
        if (std::none_of(cities_.begin(), cities_.end(), [&](const City& c) { return c.name == name; })) return name;
    }
    return rules_.cityNames.front() + " " + std::to_string(cities_.size() + 1);
}
scrp::JsonValue Game::snapshot() const {
    auto root = object(); put(root, "schema_version", num(1)); put(root, "rules", rules_.source);
    put(root, "turn", scrp::Json::uint64Value(turn_)); put(root, "money", scrp::Json::uint64Value(money_));
    put(root, "seed", num(seed_)); put(root, "next_id", scrp::Json::uint64Value(nextId_));
    auto tiles = array();
    for (const auto& t : tiles_) { auto node = array(); node.array = {text(rules_.terrains[t.terrain].id), num(t.explored ? 1 : 0)}; tiles.array.push_back(std::move(node)); }
    put(root, "tiles", std::move(tiles)); auto units = array();
    for (const auto& u : units_) {
        auto node = object(); put(node, "id", scrp::Json::uint64Value(u.id)); put(node, "type", text(rules_.units[u.type].id));
        put(node, "x", num(u.x)); put(node, "y", num(u.y)); put(node, "moves", num(u.moves));
        put(node, "activity", text(u.activity == Activity::Sentry ? "sentry" : u.activity == Activity::Fortified ? "fortified" : "active")); units.array.push_back(std::move(node));
    }
    put(root, "units", std::move(units)); auto cities = array();
    for (const auto& c : cities_) {
        auto node = object(); put(node, "id", scrp::Json::uint64Value(c.id)); put(node, "x", num(c.x)); put(node, "y", num(c.y));
        put(node, "population", scrp::Json::uint64Value(c.population)); put(node, "name", text(c.name));
        J walls; walls.type = J::Type::Bool; walls.boolean = c.walls; put(node, "walls", walls); cities.array.push_back(std::move(node));
    }
    put(root, "cities", std::move(cities)); return root;
}
bool Game::restore(const scrp::JsonValue& root, std::string& error) {
    try {
        Game next(rules_, limits_);
        integer(root, "schema_version", 1, 1);
        if (signature(root["rules"]) != signature(rules_.source)) throw std::runtime_error("Save uses a different ruleset");
        if (!scrp::Json::readUInt64(root["turn"], next.turn_) || !Limits::allows(limits_.turns, next.turn_) ||
            !scrp::Json::readUInt64(root["money"], next.money_) || !Limits::allows(limits_.money, next.money_) ||
            !scrp::Json::readUInt64(root["next_id"], next.nextId_) || next.nextId_ == 0)
            throw std::runtime_error("Invalid save counters or limits exceeded");
        const auto& seed = root["seed"];
        if (seed.type != J::Type::Number || !std::isfinite(seed.number) || std::floor(seed.number) != seed.number || seed.number < 0 || seed.number > UINT32_MAX)
            throw std::runtime_error("Invalid saved seed");
        next.seed_ = uint32_t(seed.number);
        const auto& tiles = root["tiles"];
        if (!tiles.isArray() || tiles.size() != size_t(rules_.width) * rules_.height) throw std::runtime_error("Invalid saved map dimensions");
        for (const auto& node : tiles.array) {
            if (!node.isArray() || node.size() != 2 || node.at(0).type != J::Type::String || node.at(1).type != J::Type::Number ||
                (node.at(1).number != 0 && node.at(1).number != 1)) throw std::runtime_error("Invalid saved tile");
            const int type = rules_.terrain(node.at(0).str); if (type < 0) throw std::runtime_error("Unknown saved terrain");
            next.tiles_.push_back({type, node.at(1).number == 1, false});
        }
        if (!Limits::allows(limits_.mapWidth, rules_.width) || !Limits::allows(limits_.mapHeight, rules_.height) ||
            !Limits::allows(limits_.mapTiles, tiles.size()) || !root["units"].isArray() || !Limits::allows(limits_.units, root["units"].size()) ||
            !root["cities"].isArray() || !Limits::allows(limits_.cities, root["cities"].size()))
            throw std::runtime_error("Invalid saved entities");
        std::unordered_set<EntityId> ids;
        auto position = [&](const J& node, EntityId& id, int& x, int& y) {
            if (!scrp::Json::readUInt64(node["id"], id) || id == 0 || id >= next.nextId_) throw std::runtime_error("Invalid saved entity id");
            x = integer(node, "x", 0, rules_.width - 1); y = integer(node, "y", 0, rules_.height - 1);
            if (!ids.insert(id).second || !rules_.terrains[next.tile(x, y)->terrain].land) throw std::runtime_error("Invalid entity id or position");
        };
        for (const auto& node : root["units"].array) {
            Unit u; position(node, u.id, u.x, u.y);
            if (node["type"].type != J::Type::String || (u.type = rules_.unit(node["type"].str)) < 0) throw std::runtime_error("Unknown saved unit");
            const auto activity = node["activity"].asString();
            if (activity != "active" && activity != "sentry" && activity != "fortified") throw std::runtime_error("Invalid saved unit activity");
            u.activity = activity == "sentry" ? Activity::Sentry : activity == "fortified" ? Activity::Fortified : Activity::Active;
            u.moves = integer(node, "moves", 0, rules_.units[u.type].movement); next.units_.push_back(u);
        }
        for (const auto& node : root["cities"].array) {
            City c; position(node, c.id, c.x, c.y);
            if (!scrp::Json::readUInt64(node["population"], c.population) || c.population == 0 || !Limits::allows(limits_.population, c.population))
                throw std::runtime_error("Invalid saved population");
            if (node["name"].type != J::Type::String || node["name"].str.empty() || !scrp::Utf8::valid(node["name"].str) || !Limits::allows(limits_.cityNameBytes, node["name"].str.size()) ||
                std::any_of(node["name"].str.begin(), node["name"].str.end(), [](unsigned char ch) { return ch < 32 || ch == 127; }) || next.cityAt(c.x, c.y))
                throw std::runtime_error("Invalid saved city");
            if (node["walls"].type != J::Type::Bool) throw std::runtime_error("Invalid saved walls flag");
            c.name = node["name"].str; c.walls = node["walls"].boolean; next.cities_.push_back(c);
        }
        next.updateVision(); *this = std::move(next); error.clear(); return true;
    } catch (const std::exception& e) { error = e.what(); return false; }
}
bool Game::save(const scrp::SaveStore& store, const std::string& name, std::string& error) const {
    if (tiles_.empty()) { error = "No game in progress"; return false; }
    std::string output;
    if (!scrp::Json::stringify(snapshot(), output, &error)) return false;
    if (!store.writeAtomic(name, output)) { error = "Could not write save"; return false; }
    error.clear(); return true;
}
bool Game::load(const scrp::SaveStore& store, const std::string& name, std::string& error) {
    scrp::JsonValue value; return store.read(name, value, &error) && restore(value, error);
}
bool Game::scenario(const scrp::JsonValue& script, std::string& error) {
    if (!script.isObject() || !script["commands"].isArray()) { error = "Invalid scenario"; return false; }
    for (const auto& node : script["commands"].array) {
        Command command{Order::EndTurn}; const auto kind = node["order"].asString();
        if (kind == "move") { command.order = Order::Move; command.dx = node["dx"].asInt(); command.dy = node["dy"].asInt(); }
        else if (kind == "found_city") { command.order = Order::FoundCity; command.name = node["name"].asString(); }
        else if (kind == "skip") command.order = Order::Skip;
        else if (kind != "end_turn") { error = "Unknown scenario order"; return false; }
        command.unit = units_.empty() ? 0 : units_.front().id;
        if (node.has("unit") && !scrp::Json::readUInt64(node["unit"], command.unit)) { error = "Invalid scenario unit id"; return false; }
        const bool accepted = apply(command, error);
        if (accepted != node["accepted"].asBool(true)) { error = "Unexpected scenario result: " + error; return false; }
    }
    for (const auto* name : {"turn", "units", "cities"}) if (script["expect"].has(name)) {
        const uint64_t actual = std::string(name) == "turn" ? turn_ : std::string(name) == "units" ? units_.size() : cities_.size();
        uint64_t expected;
        if (!scrp::Json::readUInt64(script["expect"][name], expected) || expected != actual) { error = std::string("Scenario mismatch: ") + name; return false; }
    }
    error.clear(); return true;
}
} // namespace firstdawn
