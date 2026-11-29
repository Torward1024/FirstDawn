#include "DevelopmentWorld.h"
#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace firstdawn;
using J = scrp::JsonValue;
int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) throw std::runtime_error(std::string(#x) + " at line " + std::to_string(__LINE__)); } while(false)
J& field(J& node, const char* name) {
    for (auto& item : node.object) if (item.first == name) return item.second;
    throw std::runtime_error(std::string("Missing fixture field: ") + name);
}
J parsed(const std::string& text) {
    J result; CHECK(scrp::Json::parse(text, result)); return result;
}
std::string encoded(const J& value) {
    std::string result; CHECK(scrp::Json::stringify(value, result)); return result;
}
void number(J& node, const char* key, uint64_t value) {
    J n;n.type=J::Type::Number;n.number=double(value);field(node,key)=n;
}
uint64_t number(const J& node, const char* key) {
    uint64_t value = 0; CHECK(scrp::Json::readUInt64(node[key], value)); return value;
}
J unit(EntityId id, const std::string& type, int owner, int x, int y, int moves = 3) {
    return parsed("{\"id\":" + std::to_string(id) + ",\"type\":\"" + type +
        "\",\"owner\":" + std::to_string(owner) + ",\"x\":" + std::to_string(x) +
        ",\"y\":" + std::to_string(y) + ",\"moves\":" + std::to_string(moves) +
        ",\"activity\":\"active\",\"home\":0,\"transport\":0,\"veteran\":0}");
}
J city(EntityId id = 20, uint64_t population = 3, bool walls = false, int x = 10, int y = 10) {
    return parsed("{\"id\":" + std::to_string(id) + ",\"name\":\"Test city " + std::to_string(id) +
        "\",\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y) +
        ",\"population\":" + std::to_string(population) + ",\"owner\":1,\"walls\":" +
        (walls ? "true" : "false") + ",\"production\":\"settlers\",\"buildings\":" +
        (walls ? "[\"city_walls\"]" : "[]") + "}");
}
struct Fixture {
    Rules rules;
    Limits limits;
    J base;
    Fixture(const Rules& original, const Limits& caps, int difficulty = 2) : limits(caps) {
        auto source = original.source;
        number(field(source, "research"), "difficulty", uint64_t(difficulty));
        std::string error; CHECK(rules.parse(source, error));
        Game game(rules, limits); game.newGame(1); base = game.snapshot();
        field(base, "units") = parsed("[]"); field(base, "cities") = parsed("[]");
        number(base, "next_id", 100); number(base, "capital", 0);
        for (auto& tile : field(base, "tiles").array) {
            tile.array[0].str = "grassland"; tile.array[1].number = 1;
            for (size_t i = 2; i < tile.size(); ++i) tile.array[i].number = 0;
        }
    }
    J battle(uint32_t seed = 1, const std::string& attacker = "militia", const std::string& defender = "militia") const {
        auto save = base; number(save, "random_state", seed);
        field(save, "units").array = {unit(1, attacker, 0, 9, 10), unit(2, defender, 1, 10, 10)};
        return save;
    }
    J& tile(J& save, int x = 10, int y = 10) const { return field(save, "tiles").array[size_t(y) * rules.width + x]; }
    Game load(const J& save) const {
        Game game(rules, limits); std::string error;
        if (!game.restore(save, error)) throw std::runtime_error("Combat fixture rejected: " + error);
        ++checks; return game;
    }
    void roundTrip(const Game& game) const {
        auto restored = load(game.snapshot()); CHECK(encoded(restored.snapshot()) == encoded(game.snapshot()));
    }
    void reject(const J& save, const std::string& reason) const {
        auto game = load(save); const auto before = encoded(game.snapshot()); std::string error;
        CHECK(!game.apply({Order::Move, 1, 1, 0}, error)); CHECK(error == reason);
        CHECK(encoded(game.snapshot()) == before);
    }
};
void attack(Game& game, const char* expected = "notice.battle_won") {
    const auto state=number(game.snapshot(),"random_state");
    const std::string types=game.rules().units[size_t(game.unit(1)->type)].id+" / "+game.rules().units[size_t(game.unit(2)->type)].id;
    std::string message; CHECK(game.apply({Order::Move, 1, 1, 0}, message));
    if (message!=expected) throw std::runtime_error(types+" seed="+std::to_string(state)+": expected "+expected+", got "+message);
    ++checks;
}
}

int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets")); Rules rules; Limits limits; std::string error;
        CHECK(rules.load(error));rules.diplomacy.enabled=false;field(field(rules.source,"diplomacy"),"enabled").boolean=false;useDevelopmentWorld(rules); CHECK(limits.load(error)); Fixture f(rules, limits);

        // Fixed Microsoft RNG vectors, calculated independently of game code:
        // seed 1 -> 41,18467,6334; seed 2 -> 45,29216,24198;
        // seed 42 -> 175,400,17869. Each battle consumes all three draws.
        auto save = f.battle(1); auto game = f.load(save); attack(game);
        CHECK(game.unit(1) && !game.unit(2) && !game.unit(1)->veteran);
        CHECK(game.unit(1)->x == 9 && game.unit(1)->y == 10 && game.unit(1)->moves == 0);
        CHECK(number(game.snapshot(), "random_state") == 415139642); f.roundTrip(game);
        save = f.battle(2); game = f.load(save); attack(game);
        CHECK(game.unit(1)->veteran && number(game.snapshot(), "random_state") == 1585885983);
        number(field(save, "units").array[0], "veteran", 1); game = f.load(save); attack(game);
        CHECK(game.unit(1)->veteran && number(game.snapshot(), "random_state") == 1585885983);
        save = f.battle(42); game = f.load(save); attack(game, "notice.battle_lost");
        CHECK(!game.unit(1) && game.unit(2)->veteran); // Both scaled outcome rolls are zero.
        CHECK(game.combatLosses(0,rules.unit("militia"))==1 && !game.combatLosses(1,rules.unit("militia")));
        CHECK(number(game.snapshot(), "random_state") == 1171099367); f.roundTrip(game);

        // Zero defense is not an automatic loss: a zero attack roll still ties.
        save = f.battle(42, "sail", "trireme");
        f.tile(save).array[0].str = "ocean"; f.tile(save, 9, 10).array[0].str = "ocean";
        game = f.load(save); attack(game, "notice.battle_lost");
        CHECK(!game.unit(1) && game.unit(2) && number(game.snapshot(), "random_state") == 1171099367);
        number(save, "random_state", 1); game = f.load(save); attack(game);
        CHECK(game.unit(1) && !game.unit(2) && number(game.snapshot(), "random_state") == 415139642);
        save = f.battle(1, "settlers"); game = f.load(save); attack(game, "notice.battle_lost");
        CHECK(!game.unit(1) && game.unit(2) && number(game.snapshot(), "random_state") == 415139642);
        save = f.battle(1, "caravan"); game = f.load(save); attack(game, "notice.battle_lost");
        CHECK(!game.unit(1) && game.unit(2));

        // Seed 1003 rolls 3313,7699: A8 gives 1, D8 gives 0, D12 gives 1.
        save = f.battle(1003); game = f.load(save); attack(game);
        field(field(save, "units").array[1], "activity").str = "fortified";
        game = f.load(save); attack(game, "notice.battle_lost"); CHECK(game.unit(2));
        field(field(save, "units").array[1], "activity").str = "active";
        f.tile(save).array[0].str = "forest"; game = f.load(save); attack(game, "notice.battle_lost");
        f.tile(save).array[0].str = "grassland";
        number(field(save, "units").array[1], "veteran", 1);
        game = f.load(save); attack(game, "notice.battle_lost");
        number(field(save, "units").array[0], "veteran", 1);
        game = f.load(save); attack(game); CHECK(game.unit(1)->veteran);

        // Seed 1244 gives A8=2, fortified D12=1, fortress D16=2.
        save = f.battle(1244); field(field(save, "units").array[1], "activity").str = "fortified";
        game = f.load(save); attack(game);
        f.tile(save).array[7].number = 1; game = f.load(save); attack(game, "notice.battle_lost");
        CHECK(game.unit(2) && number(game.snapshot(), "random_state") == 3953895457);

        // Walls replace fortress and fortification; they do not multiply them.
        // Seed 1244: cavalry A16=4, wall D24=3, incorrectly stacked D48=6.
        save = f.battle(1244, "cavalry"); field(save, "cities").array.push_back(city(20, 3, true));
        f.tile(save).array[7].number = 1;
        field(field(save, "units").array[1], "activity").str = "fortified";
        game = f.load(save); attack(game); CHECK(game.cityAt(10, 10)->population == 3);
        f.roundTrip(game);
        // Seed 12345 gives militia A8=4; D8=1, but walled D24=5.
        save = f.battle(12345); field(save, "cities").array.push_back(city());
        game = f.load(save); attack(game); CHECK(game.cityAt(10, 10)->population == 2);
        field(save, "cities").array[0] = city(20, 3, true);
        game = f.load(save); attack(game, "notice.battle_lost"); CHECK(game.cityAt(10, 10)->population == 3);
        field(field(save, "units").array[1], "type").str = "sail";
        game = f.load(save); attack(game, "notice.battle_lost"); // Ships receive city-wall defense.

        // Artillery ignores walls. Air defenders ignore them as well.
        save = f.battle(12345, "artillery", "battleship");
        field(save, "cities").array.push_back(city(20, 3, true));
        game = f.load(save); attack(game); CHECK(game.cityAt(10, 10)->population == 3);
        save = f.battle(12345, "militia", "bomber");
        field(save, "cities").array.push_back(city(20, 3, true));
        game = f.load(save); attack(game); CHECK(game.cityAt(10, 10)->population == 3);
        // Sea defense ignores terrain and fortress before the wall override.
        save = f.battle(1003, "militia", "sail"); field(save, "cities").array.push_back(city());
        f.tile(save).array[0].str = "mountains"; f.tile(save).array[7].number = 1;
        game = f.load(save); attack(game);

        // Defender selection preserves the first equal score, even where its
        // actual combat defense is lower: militia and frigate each score 32.
        save = f.battle(1, "armor"); field(save, "cities").array.push_back(city());
        field(save, "units").array.push_back(unit(3, "frigate", 1, 10, 10));
        game = f.load(save); attack(game); CHECK(!game.unit(2) && game.unit(3));
        std::swap(field(save, "units").array[1], field(save, "units").array[2]);
        game = f.load(save); attack(game); CHECK(!game.unit(2) && game.unit(3));
        field(save,"units").array[1].object.emplace_back("roster_slot",parsed("0"));
        field(save,"units").array[2].object.emplace_back("roster_slot",parsed("1"));
        game = f.load(save); attack(game); CHECK(game.unit(2) && !game.unit(3));
        save = f.battle(1, "armor"); f.tile(save).array[7].number = 1;
        field(save, "units").array.push_back(unit(3, "phalanx", 1, 10, 10));
        game = f.load(save); attack(game); CHECK(game.unit(2) && !game.unit(3));
        field(field(save, "units").array[1], "activity").str = "fortified";
        number(field(save, "units").array[1], "veteran", 1);
        game = f.load(save); attack(game); CHECK(!game.unit(2) && game.unit(3));

        // A normal victory destroys the entire defending stack, but never the
        // attacking stack when the attacker loses.
        save = f.battle(1, "armor");
        field(save, "units").array.push_back(unit(3, "settlers", 1, 10, 10));
        field(save, "units").array.push_back(unit(4, "militia", 0, 9, 10));
        game = f.load(save); attack(game); CHECK(game.units().size() == 2 && game.unit(1) && game.unit(4));
        CHECK(game.combatLosses(1,rules.unit("militia"))==1 && game.combatLosses(1,rules.unit("settlers"))==1);
        CHECK(game.combatLosses(0,rules.unit("armor"))==0);f.roundTrip(game);
        CHECK(game.apply({Order::Disband,4},error));
        CHECK(game.combatLosses(0,rules.unit("militia"))==0);
        save = f.battle(100000);
        field(save, "units").array.push_back(unit(3, "settlers", 0, 9, 10));
        game = f.load(save); attack(game, "notice.battle_lost");
        CHECK(game.units().size() == 2 && game.unit(2) && game.unit(3));
        CHECK(game.unit(2)->veteran && number(game.snapshot(), "random_state") == 1659938933);

        save = f.battle(1, "chariot"); number(field(save, "units").array[0], "moves", 6);
        game = f.load(save); attack(game); CHECK(game.unit(1)->moves == 3 && game.unit(1)->x == 9);
        save = f.battle(1, "bomber"); number(field(save, "units").array[0], "moves", 6);
        game = f.load(save); attack(game); CHECK(game.unit(1)->moves == 0 && game.unit(1)->x == 9);
        save = f.battle(9); number(field(save, "units").array[0], "moves", 2);
        game = f.load(save); attack(game, "notice.battle_lost"); // 2/3 strength turns 1>0 into a tie.
        Fixture chieftain(rules, limits, 0);
        save = f.battle(12345); field(save, "cities").array.push_back(city(20, 3, true));
        game = f.load(save); attack(game, "notice.battle_lost");
        save = chieftain.battle(12345); field(save, "cities").array.push_back(city(20, 3, true));
        game = chieftain.load(save); attack(game); CHECK(game.cityAt(10, 10)->population == 3);

        // Cargo disappears with a lost ship, including an attacking transport.
        save = f.battle(1, "battleship", "transport");
        f.tile(save).array[0].str = "ocean"; f.tile(save, 9, 10).array[0].str = "ocean";
        auto cargo = unit(3, "settlers", 1, 10, 10); number(cargo, "transport", 2);
        field(save, "units").array.push_back(cargo);
        game = f.load(save); attack(game); CHECK(game.units().size() == 1 && game.unit(1)); f.roundTrip(game);
        save = f.battle(1, "transport", "sail");
        f.tile(save).array[0].str = "ocean"; f.tile(save, 9, 10).array[0].str = "ocean";
        cargo = unit(3, "settlers", 0, 9, 10); number(cargo, "transport", 1);
        field(save, "units").array.push_back(cargo);
        game = f.load(save); attack(game, "notice.battle_lost"); CHECK(game.units().size() == 1 && game.unit(2)); f.roundTrip(game);

        // Native ocean cargo loss also affects passengers of a second ship.
        field(save,"units").array.push_back(unit(4,"trireme",0,9,10));
        auto otherCargo=unit(5,"settlers",0,9,10);number(otherCargo,"transport",4);
        field(save,"units").array.push_back(otherCargo);
        game=f.load(save);attack(game,"notice.battle_lost");
        CHECK(game.units().size()==2 && game.unit(2) && game.unit(4));f.roundTrip(game);
        // Cargo aboard a ship in a city survives and loses its transport reference.
        save=f.battle(1,"armor","transport");field(save,"cities").array.push_back(city(20,3,true));
        cargo=unit(3,"settlers",1,10,10);number(cargo,"transport",2);
        field(save,"units").array.push_back(cargo);
        game=f.load(save);attack(game);CHECK(game.unit(3) && !game.unit(3)->transport);f.roundTrip(game);
        field(field(save,"units").array[2],"type").str="riflemen";
        game=f.load(save);attack(game);CHECK(game.unit(2) && !game.unit(3));f.roundTrip(game);

        // Rejected encounters are transactional, including the RNG stream.
        save = f.battle(1, "diplomat"); f.reject(save, "notice.diplomacy_pending");
        save = f.battle(1, "nuclear"); game=f.load(save);
        CHECK(game.apply({Order::Move,1,1,0},error) && error=="world.nuclear_strike");
        CHECK(!game.unit(1) && !game.unit(2)); f.roundTrip(game);
        save = f.battle(1, "submarine"); f.tile(save, 9, 10).array[0].str = "ocean";
        f.reject(save, "notice.submarine_target");
        save = f.battle(1, "militia", "bomber"); f.reject(save, "notice.needs_interceptor");
        field(field(save, "units").array[0], "type").str = "fighter";
        number(field(save,"units").array[0],"moves",6);
        game = f.load(save); attack(game); CHECK(game.unit(1));
        save = f.battle(1, "fighter", "bomber"); f.tile(save).array[0].str = "ocean";
        number(field(save,"units").array[0],"moves",6);
        game = f.load(save); attack(game); CHECK(game.unit(1)); // A lone aircraft is retained over ocean.
        save = f.battle(); f.tile(save, 9, 10).array[0].str = "ocean";
        field(save, "units").array.push_back(unit(3, "transport", 0, 9, 10));
        number(field(save, "units").array[0], "transport", 3);
        f.reject(save, "notice.no_amphibious_attack");
        save = f.battle(1, "battleship"); f.tile(save, 9, 10).array[0].str = "ocean";
        game = f.load(save); attack(game); CHECK(game.unit(1)->x == 9); // Sea bombardment outside cities.
        field(save, "cities").array.push_back(city()); game = f.load(save); attack(game);
        CHECK(game.cityAt(10, 10)->population == 3); // Ocean-origin attack does not kill a citizen.
        save = f.battle(); field(save, "units").array.pop_back(); field(save, "cities").array.push_back(city());
        game=f.load(save);CHECK(game.apply({Order::Move,1,1,0},error));
        CHECK(error=="notice.city_captured" && game.cityAt(10,10)->owner==0 && game.unit(1)->x==10);

        // Every successful unwalled city battle reduces population, not only
        // the last defender. A surviving city retains its other garrison.
        save = f.battle(1, "armor"); field(save, "cities").array.push_back(city());
        field(save, "units").array.push_back(unit(3, "settlers", 1, 10, 10));
        game = f.load(save); attack(game); CHECK(game.unit(3) && game.cityAt(10, 10)->population == 2);
        CHECK(game.unit(1)->x == 9); f.roundTrip(game);
        // Razing removes homed units worldwide and non-land units at the city;
        // another city's land unit remains. Destroyed wonders cannot be rebuilt.
        save = f.battle(1, "armor"); field(save, "cities").array = {city(20, 1), city(21, 2, false, 20, 20)};
        field(field(save, "cities").array[0], "buildings") = parsed("[\"pyramids\"]");
        auto homed = unit(3, "militia", 1, 15, 15); number(homed, "home", 20);
        auto survivor = unit(4, "settlers", 1, 10, 10); number(survivor, "home", 21);
        field(save, "units").array.push_back(homed); field(save, "units").array.push_back(survivor);
        field(save, "units").array.push_back(unit(5, "trireme", 1, 10, 10));
        field(save, "units").array.push_back(unit(6, "bomber", 1, 10, 10));
        auto& ruined = f.tile(save); ruined.array[2].number = ruined.array[3].number = ruined.array[5].number = ruined.array[6].number = 1;
        game = f.load(save); CHECK(game.hasWonder("pyramids", 1)); attack(game, "notice.battle_city_destroyed");
        CHECK(!game.cityAt(10, 10) && game.cities().size() == 1 && !game.hasWonder("pyramids", 1));
        CHECK(game.units().size() == 2 && game.unit(1) && game.unit(4));
        CHECK(!game.tile(10, 10)->road && !game.tile(10, 10)->railroad && !game.tile(10, 10)->irrigation &&
            !game.tile(10, 10)->mine && !game.tile(10, 10)->fortress && !game.tile(10, 10)->pollution);
        const auto after = game.snapshot();
        CHECK(std::any_of(after["built_wonders"].array.begin(), after["built_wonders"].array.end(),
            [](const J& value) { return value.asString() == "pyramids"; }));
        f.roundTrip(game);

        std::cout << "FirstDawn combat: " << checks << " checks passed\n";
        scrp::Vfs::unmountAll(); return 0;
    } catch (const std::exception& e) {
        scrp::Vfs::unmountAll(); std::cerr << "Combat test failure: " << e.what() << '\n'; return 1;
    }
}
