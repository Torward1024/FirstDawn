#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
namespace {
using J = scrp::JsonValue;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(std::string(#expr) + " at line " + std::to_string(__LINE__)); } while (false)

J parse(const char* text) {
    J result;
    CHECK(scrp::Json::parse(text, result));
    return result;
}
J& field(J& object, const char* key) {
    for (auto& entry : object.object) if (entry.first == key) return entry.second;
    return object.object.emplace_back(key, J{}).second;
}
void erase(J& object, const char* key) {
    object.object.erase(std::remove_if(object.object.begin(), object.object.end(),
        [&](const auto& entry) { return entry.first == key; }), object.object.end());
}
std::string encoded(const J& value) {
    std::string result;
    CHECK(scrp::Json::stringify(value, result));
    return result;
}
Game scenario(Game game, const J& script) {
    std::string error;
    if (!game.scenario(script, error)) throw std::runtime_error(error);
    return game;
}
Game restored(Game game, const J& saved) {
    std::string error;
    if (!game.restore(saved, error)) throw std::runtime_error(error);
    return game;
}
void endTurn(Game& game) {
    std::string error;
    if (!game.apply({Order::EndTurn}, error)) throw std::runtime_error(error);
    CHECK(!game.turnPending());
}
void checkPreview(const Game& game, int expectedSlot) {
    const auto plan = game.civilWarPlan(20);
    CHECK(plan && plan->rebelSlot == expectedSlot && plan->anchor == 20);
    CHECK(!plan->wholeRegions && plan->movedPopulation == 3);
    CHECK(plan->rebelCities == std::vector<EntityId>({24, 23, 22}));
    CHECK(plan->rebelPalace == 23 && plan->loyalPalace == 21);
}
void testPreview(const Game& base) {
    const auto script = parse(R"({"commands":[],"setup":{
        "default_terrain":"grassland","turn":100,"units":[],
        "power_rankings":[1,2,7,3,4,5,6],"cities":[
        {"id":100,"name":"Home","x":5,"y":5,"buildings":["palace"]},
        {"id":20,"name":"Capital","owner":3,"x":20,"y":20,"population":4,"buildings":["palace"]},
        {"id":21,"name":"A","owner":3,"x":25,"y":20},
        {"id":22,"name":"B","owner":3,"x":30,"y":20},
        {"id":23,"name":"C","owner":3,"x":35,"y":20},
        {"id":24,"name":"D","owner":3,"x":40,"y":20}]}})");
    auto game = scenario(base, script);
    const auto saved = game.snapshot();
    checkPreview(game, 2);
    CHECK(!game.civilWarPlan(21) && !game.civilWarPlan(100) && !game.civilWarPlan(999));
    CHECK(encoded(game.snapshot()) == encoded(saved));
    const auto replay = restored(base, saved);
    checkPreview(replay, 2);
    CHECK(encoded(replay.snapshot()) == encoded(saved));

    auto occupied = script;
    auto& units = field(field(occupied, "setup"), "units").array;
    units.push_back(parse(R"({"id":1,"owner":2,"type":"settlers","x":5,"y":10})"));
    units.push_back(parse(R"({"id":2,"owner":2,"type":"nuclear","x":6,"y":10})"));
    checkPreview(scenario(base, occupied), 2);
    units.push_back(parse(R"({"id":3,"owner":2,"type":"militia","x":7,"y":10})"));
    checkPreview(scenario(base, occupied), 4);
    for (int owner = 4; owner <= 7; ++owner) {
        auto guard = parse(R"({"id":4,"owner":4,"type":"militia","x":8,"y":10})");
        field(guard, "id").number = owner;
        field(guard, "owner").number = owner;
        field(guard, "x").number = owner + 4;
        units.push_back(std::move(guard));
    }
    CHECK(!scenario(base, occupied).civilWarPlan(20));

    // The first otherwise eligible slot is the human. Refusal ends the scan.
    auto humanFree = script;
    auto& setup = field(humanFree, "setup");
    auto& cities = field(setup, "cities").array;
    cities.erase(cities.begin());
    field(setup, "units") = parse(R"([{"id":1,"type":"settlers","x":5,"y":5}])");
    CHECK(!scenario(base, humanFree).civilWarPlan(20));
    field(setup, "turn") = parse("0");
    checkPreview(scenario(base, humanFree), 1);
    auto strongerHuman = script;
    field(field(strongerHuman, "setup"), "power_rankings") = parse("[7,2,1,3,4,5,6]");
    CHECK(!scenario(base, strongerHuman).civilWarPlan(20));
}
void testRankCache(const Game& base) {
    auto script = parse(R"({"commands":[],"setup":{"default_terrain":"grassland",
        "turn":100,"year":-1000,"money":"9007199254740993","units":[],
        "cities":[{"id":20,"name":"Home","x":5,"y":10},
        {"id":21,"name":"Other","owner":3,"x":40,"y":30,"population":2}]}})");
    auto game = scenario(base, script);
    CHECK(game.powerRanking() == 0 && game.powerRanking(3) == 0);
    endTurn(game);
    CHECK(!game.defeated() && game.powerRanking() == 7 && game.powerRanking(3) == 6);
    const auto saved = game.snapshot();
    for (const auto& player : game.participants())
        CHECK(game.powerRanking(player.owner) == saved["power_rankings"].at(player.slot - 1).asInt());
    auto loaded = restored(base, saved);
    const auto stable = encoded(loaded.snapshot());
    CHECK(stable == encoded(saved));
    std::string error;
    for (const char* invalid : {"null", "[1,2,3,4,5,6]", "[1,2,3,4,5,6,6]",
        "[0,2,3,4,5,6,7]", "[1,2,3,4,5,6,7.5]", "[1,2,3,4,5,6,8]", "[1,2,3,4,5,6,\"7\"]"}) {
        auto broken = saved;
        field(broken, "power_rankings") = parse(invalid);
        CHECK(!loaded.restore(broken, error));
        CHECK(encoded(loaded.snapshot()) == stable);
    }
    auto legacy = saved;
    erase(legacy, "power_rankings");
    erase(field(legacy, "rules"), "power_standings");
    erase(field(legacy, "rules"), "civil_war_planning");
    loaded = restored(base, legacy);
    CHECK(loaded.powerRanking() == 0 && loaded.powerRanking(3) == 0);
    endTurn(game);
    endTurn(loaded);
    CHECK(encoded(loaded.snapshot()) == encoded(game.snapshot()));

    auto defeated = script;
    field(field(defeated, "setup"), "cities") = parse("[]");
    field(field(defeated, "setup"), "power_rankings") = parse("[1,2,3,4,5,6,7]");
    game = scenario(base, defeated);
    endTurn(game);
    CHECK(game.defeated() && game.powerRanking() == 1);
}
void testUnknownOnOverflow(const Rules& rules, const Limits& limits) {
    auto source = rules.source;
    field(field(source, "power_standings"), "population_weight") = scrp::Json::uint64Value(UINT64_MAX);
    Rules heavy;
    std::string error;
    CHECK(heavy.parse(source, error));
    Game game(heavy, limits);
    game.newGame(1);
    game = scenario(game, parse(R"({"commands":[],"setup":{"default_terrain":"grassland",
        "units":[],"cities":[{"id":20,"name":"Home","x":10,"y":10,"population":2}],
        "money":"9007199254740993","power_rankings":[7,6,5,4,3,2,1]}})"));
    const auto turn = game.turn();
    endTurn(game);
    const auto saved = game.snapshot();
    CHECK(game.turn() == turn + 1 && game.money() >= UINT64_C(9007199254740993));
    CHECK(saved["power_rankings"].size() == 7);
    for (const auto& rank : saved["power_rankings"].array) CHECK(rank.asInt() == 0);
    CHECK(encoded(restored(game, saved).snapshot()) == encoded(saved));
}
void testNoPhysicalRoster(const Rules& rules, const Limits& limits) {
    Game game(rules, limits);
    game.newGame(1, "romans", 2, "", std::nullopt, 1);
    auto old = game.snapshot();
    erase(field(old, "setup"), "competition");
    erase(field(old, "setup"), "participants");
    erase(old, "power_rankings");
    game = restored(game, old);
    endTurn(game);
    CHECK(game.participants().empty() && game.powerRanking() == 0);
    const auto cached = game.snapshot()["power_rankings"];
    CHECK(cached.size() == 7);
    for (const auto& rank : cached.array) CHECK(rank.asInt() == 0);

    auto source = rules.source;
    erase(source, "competition");
    Rules solo;
    std::string error;
    CHECK(solo.parse(source, error));
    Game mod(solo, limits);
    mod.newGame(1);
    CHECK(mod.participants().empty());
    endTurn(mod);
    CHECK(mod.turn() == 1 && !mod.defeated() && mod.powerRanking() == 0);
    const auto saved = mod.snapshot();
    CHECK(saved["power_rankings"].isArray() && !saved["power_rankings"].size());
    CHECK(encoded(restored(mod, saved).snapshot()) == encoded(saved));
}
void testRivalProduction(const Game& base) {
    const auto script = parse(R"({"commands":[],"setup":{"default_terrain":"grassland",
        "turn":100,"year":1800,"units":[],"foreign_knowledge":[],
        "cities":[{"id":100,"name":"Home","x":5,"y":5},
        {"id":20,"name":"Camp","owner":3,"x":40,"y":30,"production":"militia"},
        {"id":30,"name":"Town","owner":3,"x":55,"y":35,"production":"barracks"}]}})");
    for (const bool strongest : {false, true}) {
        auto setup = script;
        field(field(setup, "setup"), "power_rankings") = parse(strongest ? "[7,6,5,4,3,2,1]" : "[6,7,5,4,3,2,1]");
        auto game = scenario(base, setup);
        auto saved = game.snapshot();
        // Both queues reach exactly one shield above their base costs this turn.
        for (auto& city : field(saved, "cities").array) {
            if (city["owner"].asInt() != 3) continue;
            const bool unit = city["production"].str == "militia";
            const auto out = game.cityOutput(unit ? 20 : 30);
            CHECK(!out.disorder && out.shields <= 10);
            field(city, "shields") = scrp::Json::uint64Value((unit ? 11 : 41) - out.shields);
        }
        game = restored(base, saved);
        CHECK(game.cityOutput(20).foodBox == (strongest ? 20u : 24u));
        endTurn(game);
        const auto* camp = game.cityAt(40, 30);
        const auto* town = game.cityAt(55, 35);
        CHECK(camp && town);
        CHECK(camp->shields == (strongest ? 1u : 11u));
        const bool builtUnit = std::any_of(game.units().begin(), game.units().end(),
            [&](const Unit& u) { return u.owner == 3 && u.home == 20 && u.type == game.rules().unit("militia"); });
        CHECK(builtUnit == strongest);
        CHECK(bool(town->buildings.count("barracks")) == strongest);
        CHECK(town->shields == (strongest ? 0u : 41u));
    }
}
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));
        std::string error;
        Rules rules;
        Limits limits;
        CHECK(rules.load(error) && limits.load(error));
        Game base(rules, limits);
        base.newGame(1, "romans", 2);
        CHECK(base.powerRanking() == 0);
        testPreview(base);
        testRankCache(base);
        testUnknownOnOverflow(rules, limits);
        testNoPhysicalRoster(rules, limits);
        testRivalProduction(base);
        std::cout << "Power cache, save migration, rival production and civil war preview passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Power state failure: " << e.what() << '\n';
        return 1;
    }
}
