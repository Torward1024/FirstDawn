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
int64_t stock(const City& c) {return c.foodDeficit ? -int64_t(c.foodDeficit) : int64_t(c.food);}
void fixture(Game& g,int owner,int population,int food,bool granary=false,bool aqueduct=false) {
    std::string error;
    CHECK(g.scenario(parsed(R"({"setup":{"default_terrain":"river","explored":false,"units":[],"cities":[
        {"id":10,"x":10,"y":10,"owner":0,"name":"Town","production":"settlers","buildings":["palace"]}
    ]},"commands":[]})"),error));
    auto save=g.snapshot();auto& c=field(save,"cities").array.front();
    field(c,"owner").number=owner;field(c,"population")=scrp::Json::uint64Value(population);
    field(c,"food")=scrp::Json::uint64Value(food<0 ? 0 : food);
    field(c,"food_deficit")=scrp::Json::uint64Value(food<0 ? -food : 0);
    field(c,"labor")=parsed(R"({"mode":"manual","tiles":[],"specialists":[]})");
    if (granary) field(c,"buildings").array.push_back(parsed("\"granary\""));
    if (aqueduct) field(c,"buildings").array.push_back(parsed("\"aqueduct\""));
    field(save,"money")=scrp::Json::uint64Value(1000);
    CHECK(g.restore(save,error));
}

int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));
        // Isolate growth/production from the later military movement phase.
        rules.rivalLand.enabled=false;field(field(rules.source,"rival_land"),"enabled").boolean=false;useDevelopmentWorld(rules);
        // Isolated owned-code food phases, before their subsequent food income.
        // The development world uses the base factors without native standings.
        struct Case {int population,food,nextPopulation,nextFood;bool granary=false,aqueduct=false;};
        for (int owner:{0,1}) for (const Case c:std::vector<Case>{
            {1,19,1,19},{1,20,2,0},{1,25,2,0},{2,30,3,0},
            {1,20,2,15,true},{2,30,3,20,true},{10,110,10,0},
            {10,110,10,60,true},{10,110,11,60,true,true},{3,-1,2,0},{1,-1,0,0}
        }) {
            Game g(rules,limits);g.newGame(1,"romans",3);fixture(g,owner,c.population,c.food,c.granary,c.aqueduct);
            CHECK(g.apply({Order::EndTurn},error));
            if (!c.nextPopulation) {CHECK(g.cities().empty());continue;}
            const auto& city=g.cities().front();CHECK(city.population==uint64_t(c.nextPopulation));
            const auto out=g.cityOutput(10);
            CHECK(stock(city)+int64_t(out.consumption)-int64_t(out.food)==c.nextFood);
            if (owner) {CHECK(g.turnEvents().empty());CHECK(g.money()==1000 && g.research()==0);}
        }
        for (int d=0;d<5;++d) {
            Game g(rules,limits);g.newGame(1,"romans",d);
            fixture(g,0,1,0);CHECK(g.cityOutput(10).foodBox==20);
            fixture(g,1,1,0);CHECK(g.cityOutput(10).foodBox==uint64_t(32-4*d));
        }
        Game g(rules,limits);g.newGame(1,"romans",0);
        fixture(g,1,1,32,true);CHECK(g.apply({Order::EndTurn},error));
        CHECK(g.cities().front().population==2 && g.cities().front().food==15);

        // A deficit is saved now, but removes a settler/citizen on the next phase.
        g.newGame(1);fixture(g,0,3,0);CHECK(g.apply({Order::EndTurn},error));
        CHECK(g.cities()[0].population==3 && g.cities()[0].foodDeficit==4);
        Game resumed(rules,limits);CHECK(resumed.restore(g.snapshot(),error));
        CHECK(g.apply({Order::EndTurn},error));CHECK(resumed.apply({Order::EndTurn},error));
        CHECK(g.cities()[0].population==2 && g.cities()[0].foodDeficit==2);
        CHECK(encoded(g.snapshot())==encoded(resumed.snapshot()));
        fixture(g,0,3,4);CHECK(g.apply({Order::EndTurn},error));
        CHECK(g.cities()[0].population==3 && !g.cities()[0].food && !g.cities()[0].foodDeficit);

        fixture(g,0,3,-1);
        CHECK(g.scenario(parsed(R"({"setup":{"units":[
            {"id":107,"type":"settlers","x":13,"y":10,"home":10,"roster_slot":1},
            {"id":102,"type":"settlers","x":13,"y":10,"home":10,"roster_slot":9},
            {"id":101,"type":"settlers","x":13,"y":10}
        ]},"commands":[]})"),error));
        CHECK(g.apply({Order::EndTurn},error));CHECK(!g.unit(107) && g.unit(102) && g.unit(101));
        CHECK(g.cities()[0].population==3);
        CHECK(g.turnEvents().front().key=="notice.city_settler_starvation");
        fixture(g,0,1,-1);CHECK(g.apply({Order::EndTurn},error));CHECK(g.cities().empty());
        CHECK(g.turnEvents().front().key=="notice.city_starved");
        fixture(g,0,1,-1);
        CHECK(g.scenario(parsed(R"({"setup":{"capital":10,"tiles":[{"x":10,"y":10,"road":true}],"units":[
            {"id":101,"type":"militia","x":13,"y":10,"home":10},
            {"id":102,"type":"militia","x":13,"y":10}
        ]},"commands":[]})"),error));
        CHECK(g.apply({Order::EndTurn},error));CHECK(g.cities().empty() && !g.capital());
        CHECK(!g.unit(101) && g.unit(102) && !g.tile(10,10)->road);

        // Growth is settled before the new happiness calculation, including disorder.
        fixture(g,0,8,90);auto riot=g.snapshot();
        field(field(riot,"cities").array[0],"labor")=parsed(R"({"mode":"automatic","tiles":[],"specialists":[]})");
        CHECK(g.restore(riot,error));CHECK(g.cityOutput(10).disorder);
        CHECK(g.apply({Order::EndTurn},error));CHECK(g.cities()[0].population==9 && g.cityOutput(10).disorder);

        // A real generated rival city now gathers stores and grows under human fog.
        Rules native;CHECK(native.load(error));Game world(native,limits);world.newGame(1);
        for (int n=0;n<20;++n) CHECK(world.apply({Order::EndTurn},error));
        CHECK(!world.cities().empty());bool grew=false,produced=false;
        for (const auto& c:world.cities()) {
            CHECK(c.owner && !world.tile(c.x,c.y)->explored);grew|=c.population>1;produced|=c.shields>0;
        }
        CHECK(grew && produced);CHECK(world.money()==50 && world.research()==0 && world.turnEvents().empty());
        bool military=false;
        for (const auto& u:world.units()) if (!native.units[size_t(u.type)].foundCity) {
            military=true;CHECK(u.owner && u.home);
            // Patrols can leave home; their support remains assigned to that city.
            CHECK(std::any_of(world.cities().begin(),world.cities().end(),[&](const City& c) {
                return c.id==u.home && c.owner==u.owner;
            }));
        }
        CHECK(military);
        Game replay(native,limits);CHECK(replay.restore(world.snapshot(),error));
        CHECK(world.apply({Order::EndTurn},error));CHECK(replay.apply({Order::EndTurn},error));
        CHECK(encoded(world.snapshot())==encoded(replay.snapshot()));

        // Modded difficulty factors, malformed state and pre-growth saves.
        auto altered=rules.source;field(field(altered,"city_growth"),"rival_food_box_percent")=parsed("[200,200,200,200,200]");
        Rules mod;CHECK(mod.parse(altered,error));Game modded(mod,limits);modded.newGame(1);fixture(modded,1,1,0);
        CHECK(modded.cityOutput(10).foodBox==40);
        for (const auto* invalid:{"null","[]","[0,1,1,1,1]","[1,1,1,1,10001]","[1,1,1,1,1.5]"}) {
            auto bad=rules.source;field(field(bad,"city_growth"),"rival_food_box_percent")=parsed(invalid);
            CHECK(!mod.parse(bad,error));
        }
        fixture(g,0,2,5);const auto stable=encoded(g.snapshot());
        for (const auto* invalid:{"-1","1.5","null","\"bad\"","1"}) {
            auto bad=g.snapshot();field(field(bad,"cities").array[0],"food_deficit")=parsed(invalid);
            CHECK(!g.restore(bad,error));CHECK(encoded(g.snapshot())==stable);
        }
        auto old=g.snapshot();erase(field(old,"rules"),"city_growth");erase(field(old,"cities").array[0],"food_deficit");
        erase(field(old,"rules"),"rival_production");
        erase(field(old,"rules"),"rival_selection");
        erase(field(old,"rules"),"rival_strategy");
        erase(field(old,"rules"),"rival_extended_selection");
        erase(field(old,"rules"),"rival_finances");
        erase(field(old,"rules"),"production_purchase");
        erase(field(old,"rules"),"finance_policy");erase(field(old,"rules"),"rival_research");erase(field(old,"rules"),"building_sale");
        CHECK(g.restore(old,error));CHECK(!g.cities()[0].foodDeficit && g.cities()[0].food==5);
        auto huge=g.snapshot();field(field(huge,"cities").array[0],"food")=scrp::Json::uint64Value(0);
        field(field(huge,"cities").array[0],"food_deficit")=scrp::Json::uint64Value(UINT64_MAX);
        CHECK(g.restore(huge,error));CHECK(g.cities()[0].foodDeficit==UINT64_MAX);
        CHECK(resumed.restore(g.snapshot(),error));CHECK(encoded(g.snapshot())==encoded(resumed.snapshot()));

        // A failure later in the turn must roll back an earlier starvation loss.
        auto cap=limits;cap.research=1;Game atomic(rules,cap);atomic.newGame(1);fixture(atomic,0,3,-1);
        auto saved=atomic.snapshot();field(saved,"research")=scrp::Json::uint64Value(1);
        field(field(saved,"cities").array[0],"labor")=parsed(R"({"mode":"automatic","tiles":[],"specialists":[]})");
        CHECK(atomic.restore(saved,error));const auto before=encoded(atomic.snapshot());
        CHECK(!atomic.apply({Order::EndTurn},error));CHECK(error=="notice.research_limit");CHECK(encoded(atomic.snapshot())==before);
        std::cout<<"City growth: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
