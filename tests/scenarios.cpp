#include "game/Game.h"
#include "LegacyRules.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace firstdawn;
using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do { ++checks; if (!(x)) throw std::runtime_error(std::string(#x)+" at line "+std::to_string(__LINE__)); } while(false)
J parsed(const std::string& input) { J node;CHECK(scrp::Json::parse(input,node));return node; }
std::string encoded(const J& node) {std::string output;CHECK(scrp::Json::stringify(node,output));return output;}
J& field(J& node,const char* key) {for (auto& f:node.object) if (f.first==key) return f.second;throw std::runtime_error(key);}
void erase(J& node,const char* key) {node.object.erase(std::remove_if(node.object.begin(),node.object.end(),[&](const auto& f){return f.first==key;}),node.object.end());}
J read(const std::string& path) {
    std::ifstream file(path,std::ios::binary);CHECK(bool(file));
    return parsed(std::string(std::istreambuf_iterator<char>(file),{}));
}
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));
        Game game(rules,limits);game.newGame(1);
        CHECK(game.scenario(read("tests/scenarios/first_city.json"),error));
        CHECK(game.turn()==2 && game.units().empty() && game.cities().size()==1);
        game.newGame(42);
        const auto before=encoded(game.snapshot());
        for (const auto* invalid:{
            R"({"setup":null,"commands":[]})",
            R"({"setup":{"default_terrain":"missing"},"commands":[]})",
            R"({"setup":{"default_terrain":"ocean"},"commands":[]})",
            R"({"setup":{"explored":1},"commands":[]})",
            R"({"setup":{"units":{}},"commands":[]})",
            R"({"setup":{"misspelled":true},"commands":[]})",
            R"({"setup":{"tiles":[{"x":0.5,"y":0}]},"commands":[]})",
            R"({"setup":{"tiles":[{"x":80,"y":0}]},"commands":[]})",
            R"({"setup":{"tiles":[{"x":1,"y":1},{"x":1,"y":1}]},"commands":[]})",
            R"({"setup":{"tiles":[{"x":1,"y":1,"fortress":"true"}]},"commands":[]})",
            R"({"setup":{"default_terrain":"grassland","units":[{"id":4,"type":"missing","x":1,"y":1}]},"commands":[]})",
            R"({"setup":{"default_terrain":"grassland","units":[{"id":4,"type":"militia","x":1,"y":1,"owner":99}]},"commands":[]})",
            R"({"setup":{"default_terrain":"grassland","units":[{"id":4,"type":"militia","x":1,"y":1,"moves":99}]},"commands":[]})",
            R"({"setup":{"default_terrain":"grassland","units":[{"id":4,"type":"militia","x":1,"y":1,"veteran":1}]},"commands":[]})",
            R"({"setup":{"default_terrain":"grassland","units":[{"id":4,"type":"militia","x":1,"y":1,"home":99}]},"commands":[]})",
            R"({"setup":{"default_terrain":"grassland","units":[{"id":"18446744073709551615","type":"militia","x":1,"y":1}]},"commands":[]})",
            R"({"setup":{"default_terrain":"grassland","units":[{"id":4,"type":"militia","x":1,"y":1},{"id":4,"type":"militia","x":2,"y":1}]},"commands":[]})",
            R"({"setup":{"default_terrain":"grassland","units":[],"cities":[{"id":4,"x":1,"y":1,"name":"Town","population":0}]},"commands":[]})",
            R"({"setup":{"random_state":4294967296},"commands":[]})",
            R"({"setup":{"money":-1},"commands":[]})",
            R"({"commands":[{"order":"move","dx":"1","dy":0}]})",
            R"({"commands":[{"order":"end_turn","accepted":1}]})",
            R"({"commands":[{"order":"end_turn"},{"order":"unknown"}]})",
            R"({"commands":[{"order":"end_turn"}],"expect":{"turn":999}})"
        }) {
            CHECK(!game.scenario(parsed(invalid),error));CHECK(!error.empty());
            CHECK(encoded(game.snapshot())==before);
        }
        CHECK(game.scenario(parsed(R"({
            "setup":{
                "default_terrain":"grassland","explored":true,"random_state":1234,"money":"10000000000000000000",
                "tiles":[{"x":3,"y":4,"terrain":"hills","road":true,"fortress":true}],
                "units":[{"id":20,"type":"phalanx","x":3,"y":4,"owner":1,"veteran":true,"activity":"fortified","home":40}],
                "cities":[{"id":40,"x":5,"y":4,"name":"Stronghold","owner":1,"population":3,"buildings":["city_walls"]}]
            },"commands":[],"expect":{"turn":0,"units":1,"cities":1}})"),error));
        CHECK(game.unit(20) && game.unit(20)->owner==1 && game.unit(20)->veteran && game.unit(20)->home==40);
        CHECK(game.unit(20)->activity==Activity::Fortified);
        CHECK(game.tile(3,4)->fortress && game.tile(3,4)->road && game.tile(3,4)->terrain==rules.terrain("hills"));
        CHECK(game.cityAt(5,4) && game.cityAt(5,4)->walls && game.cityAt(5,4)->owner==1);
        CHECK(game.money()==10000000000000000000ULL);
        CHECK(game.snapshot()["random_state"].number==1234);
        uint64_t nextId=0;CHECK(scrp::Json::readUInt64(game.snapshot()["next_id"],nextId));CHECK(nextId==41);
        Game restored(rules,limits);CHECK(restored.restore(game.snapshot(),error));
        CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
        // A setup that does not replace entities keeps their IDs and attributes.
        CHECK(game.scenario(parsed(R"({"setup":{"money":5},"commands":[]})"),error));
        CHECK(game.unit(20) && game.cityAt(5,4) && game.money()==5);
        CHECK(game.scenario(parsed(R"({"setup":{"units":[],"cities":[]},"commands":[]})"),error));
        CHECK(game.units().empty() && game.cities().empty());
        CHECK(game.snapshot()["random_state"].number==1234);
        game.newGame(9);CHECK(game.scenario(read("tests/scenarios/combat.json"),error));
        CHECK(game.units().size()==8 && game.cities().size()==2);
        CHECK(game.unit(1)->owner==0 && game.unit(3)->owner==1);
        CHECK(game.tile(18,25)->fortress);
        CHECK(restored.restore(game.snapshot(),error));
        CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
        // Matching pre-combat saves retain research/state; unrelated rules reject.
        auto old=game.snapshot();auto& oldRules=field(old,"rules");legacyEngineering(oldRules);erase(oldRules,"combat");erase(oldRules,"capture");
        for (auto& unit:field(oldRules,"units").array) {erase(unit,"intercepts_air");erase(unit,"attack_exhausts_movement");}
        CHECK(restored.restore(old,error));CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
        field(field(oldRules,"units").array[0],"attack").number=1;
        CHECK(!restored.restore(old,error));CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
        for (const auto* invalid:{
            R"({"setup":{"units":[{"id":1,"type":"militia","x":2,"y":2},{"id":2,"type":"militia","x":2,"y":2,"owner":1}]},"commands":[]})",
            R"({"setup":{"units":[{"id":1,"type":"militia","x":2,"y":2,"home":10}]},"commands":[]})",
            R"({"setup":{"units":[{"id":1,"type":"militia","x":20,"y":25}]},"commands":[]})"
        }) {CHECK(!game.scenario(parsed(invalid),error));CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));}
        CHECK(!game.apply({Order::AutoWorkers,0,0,0,{},10},error));
        Game empty(rules,limits);
        CHECK(!empty.scenario(parsed(R"({"setup":{"default_terrain":"grassland"},"commands":[]})"),error));
        auto restricted=limits;restricted.units=1;
        Game capped(rules,restricted);capped.newGame(1,"",-1,"",std::nullopt,1);
        const auto cappedBefore=encoded(capped.snapshot());
        CHECK(!capped.scenario(read("tests/scenarios/combat.json"),error));
        CHECK(encoded(capped.snapshot())==cappedBefore);
        CHECK(game.scenario(parsed(R"({"setup":{"default_terrain":"ocean","cities":[],"units":[
            {"id":1,"type":"trireme","x":1,"y":1},
            {"id":2,"type":"settlers","x":1,"y":1,"activity":"sentry","transport":1}
        ]},"commands":[]})"),error));
        CHECK(game.unit(2)->transport==1 && game.unit(2)->activity==Activity::Sentry);
        auto rename=read("tests/scenarios/sale_preview.json");
        field(rename,"commands")=parsed(R"([{"order":"rename_city","city":10,"name":"New Rome"},{"order":"rename_city","city":999,"name":"Missing","accepted":false}])");
        CHECK(game.scenario(rename,error));CHECK(game.cities().front().name=="New Rome");
        CHECK(restored.restore(game.snapshot(),error));CHECK(restored.cities().front().name=="New Rome");
        std::cout << "Scenario checks passed: " << checks << '\n';return 0;
    } catch (const std::exception& e) {std::cerr << "Scenario check failed: " << e.what() << '\n';return 1;}
}
