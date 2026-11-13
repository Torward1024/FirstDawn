#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace firstdawn;using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do{++checks;if(!(x))throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));}while(false)
J parse(const char* s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;j.object.emplace_back(key,J{});return j.object.back().second;}
void erase(J& j,const char* key){j.object.erase(std::remove_if(j.object.begin(),j.object.end(),[&](const auto& p){return p.first==key;}),j.object.end());}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    std::ifstream input("tests/fixtures/lifecycle_outcomes.json");J fixture;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(input),{}),fixture));
    Game prototype(rules,limits);prototype.newGame(1);
    auto setup=[&](const J& s){auto g=prototype;if(!g.scenario(s,error))throw std::runtime_error(error);++checks;return g;};
    auto roundTrip=[&](const Game& g){Game loaded(rules,limits);if(!loaded.restore(g.snapshot(),error))throw std::runtime_error(error);CHECK(encoded(loaded.snapshot())==encoded(g.snapshot()));return loaded;};
    auto basic=parse(R"({"commands":[],"setup":{"default_terrain":"grassland","turn":100,"year":-1000,"known_technologies":[],"units":[],"cities":[]}})");
    for(const auto& row:fixture["human"].array) {
        auto scene=basic;auto& s=field(scene,"setup");auto& units=field(s,"units").array;int id=1,settlers=0;
        for(const auto& native:row["units"].array) {
            const int type=native["type"].asInt();if(type==255)continue;CHECK(size_t(type)<rules.units.size());
            auto u=parse("{\"id\":1,\"type\":\"\",\"x\":30,\"y\":20,\"activity\":\"active\"}");field(u,"id").number=id++;
            field(u,"type").str=rules.units[size_t(type)].id;field(u,"x").number=30+id;
            field(u,"activity").str=native["flags"].asInt()==8 ? "sentry" : native["flags"].asInt()==128 ? "fortified" : "active";
            units.push_back(u);settlers+=rules.units[size_t(type)].foundCity ? 1 : 0;
        }
        for(int n=0;n<row["cities"].asInt();++n) {auto city=parse("{\"id\":200,\"name\":\"Home\",\"x\":5,\"y\":5,\"population\":1,\"production\":\"barracks\"}");field(city,"id").number=200+n;field(city,"x").number=5+5*n;field(s,"cities").array.push_back(city);}
        auto g=setup(scene);CHECK(settlers==row["settlers"].asInt());CHECK(!g.defeated());CHECK(g.humanDefeatReady()==row["expected"]["defeated"].boolean);
        CHECK(g.apply({Order::EndTurn},error));CHECK(g.defeated()==row["expected"]["defeated"].boolean);roundTrip(g);
        if(g.defeated()) {
            CHECK(!g.hasReadyUnit() && row["expected"]["flag"].asInt()==-1 && row["expected"]["presentation"].boolean);
            const auto frozen=encoded(g.snapshot());
            for(const auto order:{Order::EndTurn,Order::Move,Order::Skip,Order::FoundCity,Order::Research,Order::TradeRates,Order::Government}) {CHECK(!g.apply({order,1,1,0},error));CHECK(encoded(g.snapshot())==frozen);}
        }
    }
    // Native food callback uses the unattributed/barbarian slot, not the human.
    for(const auto& row:fixture["starvation"].array) {
        auto scene=basic;auto& s=field(scene,"setup");const int owner=row["owner"].asInt()==1 ? 0 : 3;
        auto city=parse("{\"id\":20,\"name\":\"Hungry\",\"owner\":0,\"x\":30,\"y\":20,\"population\":1,\"food_deficit\":1,\"production\":\"barracks\"}");
        field(city,"owner").number=owner;field(city,"population")=row["population"];field(s,"cities").array.push_back(city);
        if(owner)field(s,"cities").array.push_back(parse("{\"id\":40,\"name\":\"Home\",\"x\":5,\"y\":5}"));
        field(s,"units").array.push_back(parse("{\"id\":1,\"type\":\"militia\",\"x\":5,\"y\":5}"));
        if(row["settler"].boolean) {auto u=parse("{\"id\":7,\"type\":\"settlers\",\"owner\":0,\"home\":20,\"x\":30,\"y\":20,\"activity\":\"sentry\"}");field(u,"owner").number=owner;field(s,"units").array.push_back(u);}
        auto g=setup(scene);CHECK(g.apply({Order::EndTurn},error));
        const auto old=std::find_if(g.cities().begin(),g.cities().end(),[](const City& c){return c.id==20;});
        const auto& expected=row["expected"];
        CHECK((old==g.cities().end())==expected["destroyed"].boolean);
        if(old!=g.cities().end())CHECK(old->population==uint64_t(expected["population"].asInt()));
        CHECK(g.defeated()==(!owner && expected["destroyed"].boolean));
        if(owner && expected["destroyed"].boolean) {
            const auto saved=g.snapshot();CHECK(!g.eliminated(owner) && saved["replacements"].size()==1);
            CHECK(saved["replacements"].at(0)["captor"].type==J::Type::Null && expected["callback"].at(1).asInt()==0);
        }
        roundTrip(g);
    }
    const auto dying=parse(R"({"commands":[],"setup":{"default_terrain":"grassland","turn":401,"year":1800,"known_technologies":[],"government":"anarchy","money":100,
      "foreign_knowledge":[{"owner":3,"known":["physics"]}],"foreign_treasuries":[{"owner":3,"money":333}],
      "units":[{"id":1,"type":"militia","x":5,"y":5},{"id":30,"type":"militia","owner":3,"x":45,"y":30}],
      "cities":[{"id":20,"name":"Hungry","owner":3,"x":30,"y":20,"food_deficit":1},{"id":40,"name":"Home","x":5,"y":5}]}})");
    auto loss=setup(dying);CHECK(loss.apply({Order::EndTurn},error));CHECK(loss.eliminated(3));CHECK(!loss.unit(30));CHECK(!loss.conquestChoice());CHECK(!loss.knows("physics"));CHECK(loss.money()==100);
    CHECK(loss.eliminations()[0].captor==-1 && loss.snapshot()["eliminations"].at(0)["captor"].type==J::Type::Null);roundTrip(loss);
    auto two=dying;field(field(two,"setup"),"cities").array.push_back(parse("{\"id\":21,\"name\":\"Other\",\"owner\":3,\"x\":40,\"y\":20}"));auto survives=setup(two);CHECK(survives.apply({Order::EndTurn},error));CHECK(!survives.eliminated(3) && survives.unit(30) && !survives.snapshot().contains("replacements"));
    auto cargo=basic;field(field(cargo,"setup"),"tiles")=parse("[{\"x\":30,\"y\":20,\"terrain\":\"ocean\"}]");
    field(field(cargo,"setup"),"units")=parse("[{\"id\":1,\"type\":\"settlers\",\"x\":30,\"y\":20,\"activity\":\"sentry\",\"transport\":2},{\"id\":2,\"type\":\"transport\",\"x\":30,\"y\":20}]");
    auto afloat=setup(cargo);CHECK(!afloat.humanDefeatReady());CHECK(afloat.apply({Order::EndTurn},error));CHECK(!afloat.defeated());roundTrip(afloat);
    auto wide=basic;field(field(wide,"setup"),"turn")=scrp::Json::uint64Value(9007199254740993ULL);auto exact=setup(wide);CHECK(exact.apply({Order::EndTurn},error));CHECK(exact.defeated() && exact.turn()==9007199254740994ULL);roundTrip(exact);
    auto off=rules;off.civilizationLifecycle={false,false};field(field(off.source,"civilization_lifecycle"),"non_military_loss")=parse("false");field(field(off.source,"civilization_lifecycle"),"human_defeat")=parse("false");
    Game disabled(off,limits);disabled.newGame(1);CHECK(disabled.scenario(dying,error));CHECK(disabled.apply({Order::EndTurn},error));CHECK(!disabled.eliminated(3) && disabled.unit(30));
    disabled.newGame(1);CHECK(disabled.scenario(basic,error));CHECK(disabled.apply({Order::EndTurn},error));CHECK(disabled.humanDefeatReady() && !disabled.defeated());
    // Defeat is checked after a saved rival contact completes, not mid-turn.
    auto assault=basic;auto& attack=field(assault,"setup");
    field(attack,"units")=parse("[{\"id\":1,\"type\":\"militia\",\"x\":11,\"y\":11},{\"id\":10,\"type\":\"armor\",\"owner\":2,\"home\":40,\"x\":9,\"y\":10}]");
    field(attack,"cities")=parse("[{\"id\":20,\"name\":\"Target\",\"x\":10,\"y\":10,\"population\":3},{\"id\":40,\"name\":\"Rival\",\"owner\":2,\"x\":5,\"y\":5}]");
    auto contact=setup(assault);CHECK(contact.apply({Order::EndTurn},error));CHECK(contact.turnPending() && !contact.defeated() && contact.humanDefeatReady());
    auto resumed=roundTrip(contact);CHECK(contact.apply({Order::Audience,0,2,0,"decline"},error));CHECK(resumed.apply({Order::Audience,0,2,0,"decline"},error));CHECK(contact.defeated() && encoded(contact.snapshot())==encoded(resumed.snapshot()));roundTrip(contact);
    auto saved=contact.snapshot();auto loaded=roundTrip(contact);const auto stable=encoded(loaded.snapshot());
    for(int mode=0;mode<5;++mode) {auto bad=saved;
        if(mode==0)field(field(bad,"outcome"),"turn")=parse("1");
        if(mode==1)field(field(bad,"outcome"),"kind")=parse("\"victory\"");
        if(mode==2) {field(bad,"cities").array.push_back(parse("{\"id\":300,\"name\":\"Restored\",\"x\":50,\"y\":20,\"owner\":0,\"population\":1,\"production\":\"barracks\"}"));field(bad,"next_id")=scrp::Json::uint64Value(301);}
        if(mode==3) {field(bad,"units").array.push_back(parse("{\"id\":300,\"type\":\"settlers\",\"x\":50,\"y\":20,\"owner\":0,\"activity\":\"sentry\",\"moves\":3}"));field(bad,"next_id")=scrp::Json::uint64Value(301);}
        if(mode==4)field(field(bad,"outcome"),"unknown")=parse("true");
        CHECK(!loaded.restore(bad,error));CHECK(encoded(loaded.snapshot())==stable);
    }
    auto legacy=saved;erase(legacy,"outcome");erase(field(legacy,"rules"),"civilization_lifecycle");CHECK(loaded.restore(legacy,error));CHECK(!loaded.defeated() && loaded.humanDefeatReady());CHECK(loaded.apply({Order::EndTurn},error) && loaded.defeated());
    loaded.newGame(2);CHECK(!loaded.defeated() && !loaded.humanDefeatReady());
    for(const auto* key:{"non_military_loss","human_defeat"}) {auto source=rules.source;field(field(source,"civilization_lifecycle"),key)=parse("1");Rules rejected;CHECK(!rejected.parse(source,error));}
    std::cout<<"Lifecycle: "<<checks<<" checks, 90 native census/defeat cases and18 starvation callbacks passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Lifecycle failure: "<<e.what()<<'\n';return 1;}}
