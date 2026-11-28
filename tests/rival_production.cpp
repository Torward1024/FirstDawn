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
J parsed(const std::string& text) {J value;CHECK(scrp::Json::parse(text,value));return value;}
J& field(J& value,const char* key) {for (auto& p:value.object) if (p.first==key) return p.second;throw std::runtime_error(key);}
void erase(J& value,const char* key) {value.object.erase(std::remove_if(value.object.begin(),value.object.end(),[&](const auto& p){return p.first==key;}),value.object.end());}
std::string encoded(const J& value) {std::string text;CHECK(scrp::Json::stringify(value,text));return text;}
void restore(Game& game,const J& value) {std::string error;if (!game.restore(value,error)) throw std::runtime_error(error);++checks;}
void turn(Game& game) {std::string error;if (!game.apply({Order::EndTurn},error)) throw std::runtime_error(error);++checks;}

void fixture(Game& game,const Rules& rules,int owner,const std::string& production,uint64_t shields=0,bool barracks=false) {
    std::string error;
    CHECK(game.scenario(parsed(R"({"setup":{"default_terrain":"river","explored":false,"units":[],
        "known_technologies":[],"foreign_knowledge":[],"money":1000,
        "tiles":[{"x":11,"y":10,"terrain":"ocean"}],
        "cities":[{"id":10,"x":10,"y":10,"name":"Town","owner":0,"production":"militia","buildings":["palace"]}]
    },"commands":[]})"),error));
    auto save=game.snapshot();auto& city=field(save,"cities").array.front();
    field(city,"owner").number=owner;field(city,"production").str=production;
    field(city,"shields")=scrp::Json::uint64Value(shields);
    if (barracks) field(city,"buildings").array.push_back(parsed("\"barracks\""));
    auto known=parsed("[]");
    for (const auto& id:rules.product(production)->required) {auto item=parsed("\"\"");item.str=id;known.array.push_back(item);}
    if (!owner) field(field(save,"knowledge"),"known")=known;
    else {
        auto foreign=parsed(R"([{"owner":1,"known":[]}])");field(foreign.array.front(),"owner").number=owner;
        field(foreign.array.front(),"known")=known;field(save,"foreign_knowledge")=foreign;
    }
    restore(game,save);
}
void setShields(Game& game,uint64_t shields) {
    auto save=game.snapshot();field(field(save,"cities").array.front(),"shields")=scrp::Json::uint64Value(shields);restore(game,save);
}

int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));useDevelopmentWorld(rules);
        rules.rivalSelection.enabled=false;field(field(rules.source,"rival_selection"),"enabled").boolean=false;
        // Isolate completion from the separately tested foreign financial phase.
        rules.rivalFinances=false;field(field(rules.source,"rival_finances"),"enabled").boolean=false;
        // Independent numeric expectations from owned completion branches: native
        // costs, threshold boundaries, owner parameters, barracks and overflow.
        for (int type=1;type<=24;++type) for (int owner:{0,1+type%2}) {
            const int delta=7;
            Game game(rules,limits);game.newGame(1,"romans",2);
            const auto& spec=rules.units[size_t(type)];fixture(game,rules,owner,spec.id,0,true);
            const auto income=game.cityOutput(10).shields;
            const auto cost=spec.cost*(owner ? 120 : 100)/100;
            CHECK(cost>income);setShields(game,cost-income+delta);
            const auto before=game.snapshot();turn(game);
            CHECK(game.units().size()==size_t(delta>=0));
            CHECK(game.cities()[0].shields==(delta<0 ? cost-1 : owner ? uint64_t(delta) : 0));
            CHECK(game.cities()[0].production==spec.id && game.cities()[0].population==1);
            if (delta>=0) {
                const auto& u=game.units()[0];CHECK(u.owner==owner && u.type==type && u.home==10);
                CHECK(u.x==10 && u.y==10 && u.veteran && u.fuel==spec.fuel);
                CHECK(u.activity==Activity::Active && u.moves>0);
            }
            if (owner) {
                CHECK(game.money()==1000 && game.research()==0 && game.turnEvents().empty());
                const auto after=game.snapshot();
                CHECK(encoded(before["tiles"])==encoded(after["tiles"]));
                CHECK(encoded(before["knowledge"])==encoded(after["knowledge"]));
                CHECK(encoded(before["foreign_treasuries"])==encoded(after["foreign_treasuries"]));
                Game loaded(rules,limits);restore(loaded,after);CHECK(encoded(after)==encoded(loaded.snapshot()));
            }
        }
        for (int difficulty=0;difficulty<5;++difficulty) for (int delta:{-1,0,7}) {
            Game game(rules,limits);game.newGame(1,"romans",difficulty);fixture(game,rules,1,"militia");
            const uint64_t cost=16-2*difficulty;
            setShields(game,cost-game.cityOutput(10).shields+delta);turn(game);
            CHECK(game.units().size()==size_t(delta>=0));
            CHECK(game.cities()[0].shields==(delta<0 ? cost-1 : uint64_t(delta)));
            if (delta>=0) CHECK(!game.units()[0].veteran);
        }
        Game game(rules,limits);game.newGame(1,"romans",3);fixture(game,rules,1,"militia",1000);
        auto save=game.snapshot();field(field(save,"cities").array[0],"population")=scrp::Json::uint64Value(20);
        restore(game,save);CHECK(game.cityOutput(10).disorder);turn(game);
        CHECK(game.units().size()==1 && game.cities()[0].shields==990); // Stored shields can finish during disorder.

        // One completion per city phase, persistent surplus, no player-facing wakeup.
        fixture(game,rules,1,"militia",1000);turn(game);CHECK(game.units().size()==1);
        Game loaded(rules,limits);restore(loaded,game.snapshot());turn(game);turn(loaded);
        CHECK(game.units().size()==2 && !game.hasReadyUnit());CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
        CHECK(game.units()[0].id!=game.units()[1].id);

        // These special unit queues retain their shields when the owner cannot finish them.
        for (const auto* id:{"settlers","diplomat","caravan"}) {
            fixture(game,rules,1,id,1000);const auto income=game.cityOutput(10).shields;turn(game);
            CHECK(game.units().empty() && game.cities()[0].shields==1000+income && game.cities()[0].production==id);
        }
        for (const auto* id:{"pyramids","darwins_voyage"}) {
            fixture(game,rules,1,id,1000);turn(game);
            CHECK(game.hasWonder(id,1) && !game.canProduce(10,id) && game.cities()[0].shields==0);
            CHECK(game.exploredBy(0,10,10) && game.cities().front().lastSeenPopulation>0);
            CHECK(std::count_if(game.turnEvents().begin(),game.turnEvents().end(),[](const auto& e){return e.key=="notice.building_built";})==1);
        }
        fixture(game,rules,1,"phalanx",1000);save=game.snapshot();field(save,"foreign_knowledge")=parsed("[]");restore(game,save);
        turn(game);CHECK(game.units().empty() && game.cities()[0].production=="phalanx");
        fixture(game,rules,1,"militia",1000);save=game.snapshot();
        field(save,"foreign_knowledge")=parsed(R"([{"owner":1,"known":["gunpowder"]}])");restore(game,save);
        turn(game);CHECK(game.units().empty());
        fixture(game,rules,1,"trireme",1000);
        CHECK(game.scenario(parsed(R"({"setup":{"tiles":[{"x":11,"y":10,"terrain":"river"}]},"commands":[]})"),error));
        turn(game);CHECK(game.units().empty());

        // Configurable unit caps retain the whole pending store; removal of the
        // cap is a mod decision, not a hardcoded native 128-slot restriction.
        auto capped=limits;capped.units=1;Game limited(rules,capped);limited.newGame(1,"romans",3);
        fixture(limited,rules,1,"militia",1000);turn(limited);
        const auto stock=limited.cities()[0].shields,net=limited.cityOutput(10).shields;turn(limited);
        CHECK(limited.units().size()==1 && limited.cities()[0].shields==stock+net);

        // Rule omission/disable preserves old custom content; explicit factors
        // support mods and round fractional shield prices down, minimum one.
        for (const auto& price:std::vector<std::pair<std::string,uint64_t>>{
            {"[155,155,155,155,155]",15},{"[1,1,1,1,1]",1}}) {
            auto source=rules.source;field(field(source,"rival_production"),"cost_percent")=parsed(price.first);
            Rules mod;CHECK(mod.parse(source,error));Game custom(mod,limits);custom.newGame(1,"romans",3);
            fixture(custom,mod,1,"militia",1000);const auto income=custom.cityOutput(10).shields;turn(custom);
            CHECK(custom.cities()[0].shields==1000+income-price.second);
        }
        for (bool omit:{false,true}) {
            auto source=rules.source;
            if (omit) erase(source,"rival_production");else field(field(source,"rival_production"),"enabled").boolean=false;
            Rules mod;CHECK(mod.parse(source,error));CHECK(!mod.rivalProduction.enabled);
            Game custom(mod,limits);custom.newGame(1);fixture(custom,mod,1,"militia",1000);turn(custom);
            CHECK(custom.units().empty());
        }
        for (const auto* invalid:{"null","[]","[0,1,1,1,1]","[1,1,1,1,10001]","[1,1,1,1,1.5]"}) {
            auto source=rules.source;field(field(source,"rival_production"),"cost_percent")=parsed(invalid);
            Rules mod;CHECK(!mod.parse(source,error));
        }
        fixture(game,rules,1,"militia",5);save=game.snapshot();erase(field(save,"rules"),"rival_production");
        erase(field(save,"rules"),"rival_selection");
        erase(field(save,"rules"),"rival_strategy");
        erase(field(save,"rules"),"rival_extended_selection");
        erase(field(save,"rules"),"rival_finances");
        erase(field(save,"rules"),"production_purchase");
        erase(field(save,"rules"),"finance_policy");erase(field(save,"rules"),"rival_research");erase(field(save,"rules"),"building_sale");
        restore(loaded,save);CHECK(loaded.cities()[0].shields==5 && loaded.units().empty());

        // Failure after a production mutation rolls back unit ID, stores and RNG.
        fixture(game,rules,1,"militia",1000);save=game.snapshot();
        auto second=field(save,"cities").array.front();field(second,"id")=scrp::Json::uint64Value(20);
        field(second,"x").number=40;field(second,"shields")=scrp::Json::uint64Value(UINT64_MAX);
        field(second,"planning_slot")=scrp::Json::uint64Value(1);field(save,"cities").array.push_back(second);field(save,"next_id")=scrp::Json::uint64Value(21);
        restore(game,save);CHECK(game.cityOutput(20).shields>0);const auto before=encoded(game.snapshot());
        CHECK(!game.apply({Order::EndTurn},error));CHECK(encoded(game.snapshot())==before);
        std::cout<<"Rival production: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
