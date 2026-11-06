#include "game/Game.h"
#include "DevelopmentWorld.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #x);} while(false)
J parsed(const std::string& text) {J result;CHECK(scrp::Json::parse(text,result));return result;}
J& field(J& value,const char* key) {for (auto& p:value.object) if (p.first==key) return p.second;throw std::runtime_error(key);}
std::string encoded(const J& value) {std::string text;CHECK(scrp::Json::stringify(value,text));return text;}
void turn(Game& game) {std::string error;CHECK(game.apply({Order::EndTurn},error));}
size_t completions(const Game& game) {
    return size_t(std::count_if(game.turnEvents().begin(),game.turnEvents().end(),[](const TurnEvent& e){return e.key=="notice.building_built";}));
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));useDevelopmentWorld(rules);
        const auto base=parsed(R"({"setup":{"default_terrain":"river","explored":true,"units":[],"money":1000,
            "known_technologies":["pottery","masonry","ceremonial_burial"],
            "cities":[{"id":10,"x":10,"y":10,"name":"Home","population":1,"production":"militia"}]},
            "commands":[{"order":"trade_rates","luxury":0,"tax":10}]})");
        Game game(rules,limits),loaded(rules,limits);game.newGame(1,"romans",0);
        CHECK(game.scenario(base,error));const auto initial=game.snapshot();
        CHECK(!game.needsProductionChoice(999));
        for (const auto* id:{"barracks","granary","temple","pyramids"}) {
            auto saved=initial;auto& city=field(saved,"cities").array.front();
            field(city,"production").str=id;field(city,"shields")=scrp::Json::uint64Value(rules.product(id)->cost);
            CHECK(game.restore(saved,error));CHECK(!game.needsProductionChoice(10));turn(game);
            CHECK(game.cities()[0].production==id && game.cities()[0].buildings.count(id));
            CHECK(game.cities()[0].shields==0 && game.needsProductionChoice(10));
            CHECK(completions(game)==1 && game.units().empty());
            CHECK(!game.purchaseQuote(10).allowed());
            CHECK(!game.apply({Order::Production,0,0,0,id,10},error));
            CHECK(loaded.restore(game.snapshot(),error));
            CHECK(loaded.needsProductionChoice(10));
            const auto income=game.cityOutput(10).shields;turn(game);turn(loaded);
            CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
            CHECK(game.cities()[0].shields==income && completions(game)==0 && game.units().empty());
            // Passing the old cost again must neither repeat the building nor discard stock.
            saved=game.snapshot();field(field(saved,"cities").array[0],"shields")=scrp::Json::uint64Value(1000);
            CHECK(game.restore(saved,error));turn(game);
            CHECK(completions(game)==0 && game.cities()[0].shields>=1000 && game.cities()[0].production==id);
            const auto stock=game.cities()[0].shields;
            CHECK(game.apply({Order::Production,0,0,0,"militia",10},error));
            CHECK(!game.needsProductionChoice(10) && game.cities()[0].shields==stock);
            turn(game);CHECK(game.units().size()==1 && game.cities()[0].production=="militia");
        }
        // Two cities competing for one wonder retain both orders. Only one wins.
        auto saved=initial;auto& cities=field(saved,"cities").array;
        auto second=cities[0];field(second,"id")=scrp::Json::uint64Value(20);field(second,"x").number=30;
        field(second,"planning_slot")=scrp::Json::uint64Value(1);cities.push_back(second);field(saved,"next_id")=scrp::Json::uint64Value(21);
        for (auto& city:cities) {field(city,"production").str="pyramids";field(city,"shields")=scrp::Json::uint64Value(1000);}
        CHECK(game.restore(saved,error));turn(game);
        CHECK(completions(game)==1 && game.needsProductionChoice(10) && game.needsProductionChoice(20));
        CHECK(game.cities()[1].shields>=1000 && !game.cities()[1].buildings.count("pyramids"));
        CHECK(loaded.restore(game.snapshot(),error));CHECK(loaded.needsProductionChoice(20));
        // A later global availability refresh (a discovery) preserves both orders.
        CHECK(!game.researchChoices().empty());const auto advance=rules.technologies[game.researchChoices()[0]].id;
        CHECK(game.apply({Order::Research,0,0,0,advance},error));
        saved=game.snapshot();field(saved,"research")=scrp::Json::uint64Value(100000);
        CHECK(game.restore(saved,error));turn(game);CHECK(game.knows(advance));
        CHECK(game.needsProductionChoice(10) && game.needsProductionChoice(20));
        // Unit queues still repeat, and this does not depend on retaining a UI flag.
        saved=initial;field(field(saved,"cities").array[0],"shields")=scrp::Json::uint64Value(1000);
        CHECK(game.restore(saved,error));turn(game);CHECK(game.units().size()==1 && !game.needsProductionChoice(10));
        saved=game.snapshot();field(field(saved,"cities").array[0],"shields")=scrp::Json::uint64Value(1000);
        CHECK(game.restore(saved,error));turn(game);CHECK(game.units().size()==2 && game.cities()[0].production=="militia");
        // Unrelated invalid saves are still rejected.
        saved=initial;field(field(saved,"cities").array[0],"production").str="nuclear_plant";
        CHECK(!game.restore(saved,error));
        scrp::Vfs::unmountAll();std::cout<<"Production completion: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
