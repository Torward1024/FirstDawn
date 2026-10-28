#include "game/Game.h"
#include "DevelopmentWorld.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #x);} while(false)
J parsed(const std::string& s) {J v;CHECK(scrp::Json::parse(s,v));return v;}
J& field(J& v,const char* key) {for (auto& p:v.object) if (p.first==key) return p.second;throw std::runtime_error(key);}
std::string encoded(const J& v) {std::string s;CHECK(scrp::Json::stringify(v,s));return s;}
void turn(Game& game) {std::string error;if (!game.apply({Order::EndTurn},error)) throw std::runtime_error(error);++checks;}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));useDevelopmentWorld(rules);
        std::ifstream input("tests/fixtures/finance.json");CHECK(bool(input));
        const auto fixtures=parsed(std::string(std::istreambuf_iterator<char>(input),{}));
        for (const auto& row:fixtures["allocation"].array) {
            std::array<int,3> rates;for (size_t i=0;i<3;++i) rates[i]=row["rates"].at(i).asInt();
            const auto result=allocateTrade(row["trade"].asInt(),row["corruption"].asInt(),rates);
            for (size_t i=0;i<3;++i) CHECK(result[i]==uint64_t(row["result"].at(i).asInt()));
        }
        for (const auto& row:fixtures["finances"].array) {
            std::set<std::string> buildings;for (const auto& id:row["buildings"].array) buildings.insert(id.str);
            int extra=0;for (const auto& id:row["technologies"].array) extra+=effect(rules.technologies[size_t(rules.technology(id.str))].effects,"barracks_maintenance");
            const auto result=settleCityFinances(rules,row["money"].asInt(),row["taxes"].asInt(),buildings,row["anarchy"].boolean,extra);
            if (result.treasury!=uint64_t(row["result"].asInt())) throw std::runtime_error("Owned finance mismatch: "+encoded(row)+" got "+std::to_string(result.treasury));
            ++checks;
            for (const auto& id:result.sold) CHECK(buildings.erase(id)==1);
            std::set<std::string> expected;for (const auto& id:row["remaining"].array) expected.insert(id.str);
            CHECK(buildings==expected);
        }
        for (int luxury=0;luxury<=10;++luxury) for (int tax=0;tax<=10-luxury;++tax) {
            const auto wide=allocateTrade(UINT64_MAX,0,{luxury,tax,10-luxury-tax});
            CHECK(wide[0]<=UINT64_MAX-wide[1]);CHECK(wide[0]+wide[1]==UINT64_MAX-wide[2]);
        }
        for (const auto& rates:std::vector<std::array<int,3>>{{-1,5,6},{0,11,-1},{4,4,4},{INT32_MAX,0,0}}) {
            bool failed=false;try {allocateTrade(1,0,rates);} catch (const std::exception&) {failed=true;}CHECK(failed);
        }
        bool failed=false;try {settleCityFinances(rules,UINT64_MAX,1,{},false,0);} catch (const std::exception&) {failed=true;}CHECK(failed);

        Game game(rules,limits),replay(rules,limits);game.newGame(1,"romans",0);
        const auto scenario=parsed(R"({"setup":{"default_terrain":"river","explored":true,"units":[],"known_technologies":[],
            "foreign_knowledge":[{"owner":1,"known":["gunpowder"]},{"owner":2,"known":["writing"]}],
            "foreign_economies":[{"owner":1,"government":"despotism","trade_rates":[0,10,0]},
                {"owner":2,"government":"despotism","trade_rates":[0,0,10]}],
            "cities":[{"id":10,"x":10,"y":10,"owner":1,"name":"Rival","population":2,"production":"settlers","buildings":["palace","barracks","temple"]},
                {"id":20,"x":40,"y":30,"name":"Home","population":2,"production":"settlers","buildings":["palace"]},
                {"id":30,"x":60,"y":20,"owner":2,"name":"Other","population":2,"production":"settlers","buildings":["palace","library"]}]},
            "commands":[{"order":"trade_rates","luxury":0,"tax":10}]})");
        CHECK(game.scenario(scenario,error));const auto initial=game.snapshot();
        CHECK(game.budget().taxes==3 && game.budget(1).taxes==3 && game.budget(1).upkeep==2);
        CHECK(game.budget(2).taxes==0 && game.budget(2).science==4 && game.budget(2).upkeep==1);
        for (int luxury=0;luxury<=10;++luxury) for (int tax=0;tax<=10-luxury;++tax) {
            const std::array<int,3> rates{luxury,tax,10-luxury-tax};const auto b=game.budget(0,&rates);
            CHECK(b.taxes+b.luxuries+b.science==3);CHECK(b.treasury==0);
        }
        CHECK(encoded(initial)==encoded(game.snapshot()));
        turn(game);CHECK(game.money()==3 && game.money(1)==1 && game.money(2)==80);
        CHECK(!game.cities()[2].buildings.count("library"));CHECK(game.turnEvents().empty());
        CHECK(replay.restore(game.snapshot(),error));turn(game);turn(replay);
        CHECK(encoded(game.snapshot())==encoded(replay.snapshot()));
        CHECK(game.money()==6 && game.money(1)==2 && game.money(2)==80);

        // Anarchy bypasses both income and upkeep, including foreign buildings.
        CHECK(game.restore(initial,error));auto anarchy=initial;field(anarchy,"government").str="anarchy";
        for (auto& nation:field(anarchy,"foreign_economies").array) field(nation,"government").str="anarchy";
        CHECK(game.restore(anarchy,error));CHECK(game.budget(1).taxes==0 && game.budget(1).upkeep==0);
        turn(game);CHECK(game.money()==0 && game.money(1)==0 && game.money(2)==0);
        CHECK(game.cities()[2].buildings.count("library"));

        // Income uses a marketplace completed in this turn, before paying its upkeep.
        CHECK(game.restore(initial,error));auto market=initial;
        field(field(market,"knowledge"),"known")=parsed(R"(["currency"])");
        auto& home=field(market,"cities").array[1];field(home,"production").str="marketplace";
        field(home,"shields")=scrp::Json::uint64Value(rules.buildings[size_t(rules.building("marketplace"))].cost);
        CHECK(game.restore(market,error));turn(game);CHECK(game.cities()[1].buildings.count("marketplace"));
        CHECK(game.money()==3); // Three taxes become four, then one upkeep.

        // A foreign limit/overflow must roll back every owner and the random stream.
        auto capped=limits;capped.money=1;Game limited(rules,capped);limited.newGame(1,"romans",0);
        CHECK(limited.scenario(scenario,error));CHECK(limited.apply({Order::TradeRates,0,0,0},error));
        const auto stable=encoded(limited.snapshot());CHECK(!limited.apply({Order::EndTurn},error));CHECK(encoded(limited.snapshot())==stable);
        auto huge=initial;field(huge,"foreign_treasuries")=parsed(R"([{"owner":1,"money":0}])");
        field(field(huge,"foreign_treasuries").array[0],"money")=scrp::Json::uint64Value(UINT64_MAX);
        CHECK(game.restore(huge,error));const auto before=encoded(game.snapshot());CHECK(!game.apply({Order::EndTurn},error));CHECK(encoded(game.snapshot())==before);

        // No DOS treasury ceiling or JSON floating-point rounding of wide balances.
        auto wealthy=initial;const uint64_t wealth=(uint64_t(1)<<53)+123;
        field(wealthy,"money")=scrp::Json::uint64Value(wealth);
        field(wealthy,"foreign_treasuries")=parsed(R"([{"owner":1,"money":50000}])");
        CHECK(game.restore(wealthy,error));turn(game);CHECK(game.money()==wealth+3 && game.money(1)==50001);
        CHECK(replay.restore(parsed(encoded(game.snapshot())),error));CHECK(replay.money()==wealth+3 && replay.money(1)==50001);

        // Extended rosters survive scenario validation and saves without byte-sized IDs.
        Game large(rules,limits);large.newGame(1,"romans",0);
        auto roster=parsed(R"({"setup":{"default_terrain":"river","units":[],"cities":[]},"commands":[]})");
        auto& setup=field(roster,"setup");
        for (int i=0;i<257;++i) field(setup,"cities").array.push_back(parsed(
            "{\"id\":"+std::to_string(i+1)+",\"name\":\"City "+std::to_string(i+1)+"\",\"owner\":1,\"x\":"+std::to_string(1+(i%26)*3)+",\"y\":"+std::to_string(1+(i/26)*3)+",\"production\":\"settlers\"}"));
        for (int i=0;i<1100;++i) field(setup,"units").array.push_back(parsed(
            "{\"id\":"+std::to_string(10000+i)+",\"owner\":1,\"type\":\"militia\",\"x\":1,\"y\":1}"));
        if (!large.scenario(roster,error)) throw std::runtime_error("Extended roster: "+error);
        ++checks;CHECK(large.cities().size()==257 && large.units().size()==1100);
        CHECK(replay.restore(parsed(encoded(large.snapshot())),error));CHECK(replay.cities().size()==257 && replay.units().size()==1100);

        auto old=initial;auto& oldRules=field(old,"rules");
        oldRules.object.erase(std::remove_if(oldRules.object.begin(),oldRules.object.end(),[](const auto& p){return p.first=="rival_finances" || p.first=="production_purchase" || p.first=="finance_policy" || p.first=="rival_research" || p.first=="building_sale";}),oldRules.object.end());
        CHECK(replay.restore(old,error));CHECK(encoded(replay.snapshot())==encoded(initial));
        auto config=rules.source;field(field(config,"rival_finances"),"enabled").boolean=false;Rules disabled;
        CHECK(disabled.parse(config,error));useDevelopmentWorld(disabled);Game legacy(disabled,limits);legacy.newGame(1,"romans",0);
        CHECK(legacy.scenario(scenario,error));turn(legacy);CHECK(legacy.money()==3 && legacy.money(1)==0 && legacy.money(2)==0);
        CHECK(legacy.cities()[2].buildings.count("library"));
        CHECK(legacy.scenario(parsed("{\"commands\":[],\"expect\":{\"money\":3}}"),error));
        const auto checked=encoded(legacy.snapshot());CHECK(!legacy.scenario(parsed("{\"commands\":[],\"expect\":{\"money\":4}}"),error));CHECK(checked==encoded(legacy.snapshot()));
        field(config,"rival_finances")=parsed(R"({"enabled":1})");CHECK(!disabled.parse(config,error));
        std::cout<<"Finance: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
