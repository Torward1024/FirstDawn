#include "game/Game.h"
#include "game/LandAI.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)
J parsed(const std::string& s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J& field(J& j,const std::string& key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
J fixture(const char* name){std::ifstream f(name);CHECK(bool(f));return parsed(std::string(std::istreambuf_iterator<char>(f),{}));}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error));CHECK(limits.load(error));
    // Isolated army fixtures intentionally omit a viable human civilization.
    rules.civilizationLifecycle.humanDefeat=false;field(field(rules.source,"civilization_lifecycle"),"human_defeat").boolean=false;
    rules.rivalAttack.enabled=false;field(field(rules.source,"rival_attacks"),"enabled").boolean=false;
    for(const auto& row:fixture("tests/fixtures/land_garrison.json").array) {
        GarrisonContext c;c.home=row.at(0).asInt();c.defense=row.at(1).asInt();c.otherDefense=row.at(2).asInt();
        c.threat=row.at(3).asInt();c.palace=row.at(4).asInt();c.posture=row.at(5).asInt();c.population=row.at(6).asInt();
        c.defenders=row.at(7).asInt();c.bestAfterFortify=row.at(8).asInt();c.earlierDefenders=row.at(9).asInt();
        CHECK(assessGarrison(rules.rivalLand,c).hold==(row.at(10).asInt()!=0));
    }
    for(const auto& row:fixture("tests/fixtures/land_roaming.json").array) {
        LandRoam c;c.observed=row.at(1).asInt();c.movement=row.at(2).asInt();c.terrainDefense=row.at(4).asInt();
        c.friendlyAttack=row.at(5).asInt();c.friendlyDefense=row.at(6).asInt();c.count=row.at(7).asInt();
        c.friendlyPenalty=c.count ? row.at(8).asInt() : 0;c.unseen=row.at(9).asInt();c.occupied=row.at(10).asInt();c.emptyAhead=row.at(11).asInt();
        CHECK(landRoamScore(rules.rivalLand,c,row.at(0).asInt(),row.at(3).asInt(),row.at(12).asInt(),row.at(13).asInt())==row.at(14).asInt());
    }
    // Strongest defender stays; excess guards and offensive troops explore.
    Game game(rules,limits);game.newGame(1);
    CHECK(game.scenario(parsed(R"({"setup":{"default_terrain":"grassland","explored":false,"foreign_exploration":[],
        "units":[{"id":1,"type":"militia","x":1,"y":1},
        {"id":2,"type":"militia","owner":2,"home":20,"x":20,"y":20},
        {"id":3,"type":"phalanx","owner":2,"home":20,"x":20,"y":20},
        {"id":4,"type":"militia","owner":2,"home":20,"x":20,"y":20},
        {"id":5,"type":"legion","owner":3,"home":30,"x":55,"y":20},
        {"id":6,"type":"militia","owner":3,"home":30,"x":50,"y":20}],
        "cities":[{"id":20,"name":"Guards","owner":2,"x":20,"y":20,"population":1,"production":"barracks","buildings":["palace"]},
        {"id":30,"name":"Scouts","owner":3,"x":50,"y":20,"population":1,"production":"barracks","buildings":["palace"]}]},"commands":[]})"),error));
    const auto start=game.snapshot();CHECK(game.apply({Order::EndTurn},error));
    CHECK(game.unit(3) && game.unit(3)->x==20 && game.unit(3)->y==20 && game.unit(3)->activity==Activity::Fortifying);
    CHECK(game.unit(5) && (game.unit(5)->x!=55 || game.unit(5)->y!=20) && game.unit(5)->landHeading>=0);
    CHECK(game.unit(6) && game.unit(6)->activity==Activity::Fortifying);
    CHECK(game.unit(1)->x==1 && game.unit(1)->y==1);
    CHECK(!game.apply({Order::Move,3,1,0},error));
    CHECK(std::any_of(game.units().begin(),game.units().end(),[](const Unit& u){return (u.id==2 || u.id==4) && (u.x!=20 || u.y!=20);}));
    for(int turn=0;turn<20;++turn) {
        Game loaded(rules,limits);CHECK(loaded.restore(game.snapshot(),error));
        CHECK(loaded.apply({Order::EndTurn},error));CHECK(game.apply({Order::EndTurn},error));
        CHECK(encoded(loaded.snapshot())==encoded(game.snapshot()));
    }
    for(size_t i=0;i<game.tiles().size();++i)CHECK(game.tiles()[i].explored==(start["tiles"].at(i).at(1).asInt()!=0));
    auto disabledRules=rules;disabledRules.rivalLand.enabled=false;field(field(disabledRules.source,"rival_land"),"enabled").boolean=false;
    Game disabled(disabledRules,limits);auto state=start;field(field(state,"rules"),"rival_land")=disabledRules.source["rival_land"];
    CHECK(disabled.restore(state,error));CHECK(disabled.apply({Order::EndTurn},error));CHECK(disabled.unit(5)->x==55 && disabled.unit(5)->y==20);
    auto legacy=start;field(legacy,"rules").object.erase(std::remove_if(field(legacy,"rules").object.begin(),field(legacy,"rules").object.end(),[](const auto& p){return p.first=="rival_land";}),field(legacy,"rules").object.end());
    Game old(rules,limits);CHECK(old.restore(legacy,error));CHECK(old.apply({Order::EndTurn},error));CHECK(old.unit(5)->landHeading>=0);
    const auto stable=encoded(old.snapshot());auto invalid=old.snapshot();field(invalid,"units").array.front().object.emplace_back("land_heading",parsed("8"));
    CHECK(!old.restore(invalid,error));CHECK(encoded(old.snapshot())==stable);
    // Sentries are left alone; an adjacent foreign land unit stops this peaceful path.
    auto cautious=start;auto& units=field(cautious,"units").array;
    field(units.front(),"x").number=56;field(units.front(),"y").number=20;
    field(units.at(1),"activity")=parsed("\"sentry\"");
    CHECK(old.restore(cautious,error));CHECK(old.apply({Order::EndTurn},error));
    CHECK(old.unit(5)->x==55 && old.unit(5)->y==20);CHECK(old.unit(2)->activity==Activity::Sentry);
    CHECK(old.unit(1)->x==56 && old.unit(1)->y==20);
    for(const auto* key:{"random_bound","unseen_random_bound","sector","lookahead","stack_limit","terrain_defense_unit","garrison_divisor"}) {
        auto source=rules.source;field(field(source,"rival_land"),key).number=0;Rules rejected;CHECK(!rejected.parse(source,error));
    }
    auto source=rules.source;field(field(source,"rival_land"),"palace_reduction").number=3;Rules rejected;CHECK(!rejected.parse(source,error));
    GarrisonContext huge;huge.home=true;huge.population=UINT64_MAX;huge.defenders=20;CHECK(assessGarrison(rules.rivalLand,huge).hold);
    // A free-rail patrol is bounded by visited cells rather than a move-count cap.
    auto rails=start;for(auto& t:field(rails,"tiles").array){t.array[2].number=1;t.array[6].number=1;}
    CHECK(old.restore(rails,error));CHECK(old.apply({Order::EndTurn},error));
    Game natural(rules,limits);natural.newGame(1);CHECK(natural.apply({Order::FoundCity,1,0,0,"Rome"},error));
    bool moved=false,fortified=false;
    for(int turn=0;turn<100;++turn) {
        if(natural.researchTarget().empty()){const auto choices=natural.researchChoices();if(!choices.empty())CHECK(natural.apply({Order::Research,0,0,0,rules.technologies[choices.front()].id},error));}
        if(turn%10==0) {
            Game loaded(rules,limits);if (!loaded.restore(natural.snapshot(),error)) throw std::runtime_error("Turn "+std::to_string(natural.turn())+": "+error);CHECK(loaded.apply({Order::EndTurn},error));
            CHECK(natural.apply({Order::EndTurn},error));CHECK(encoded(loaded.snapshot())==encoded(natural.snapshot()));
        } else CHECK(natural.apply({Order::EndTurn},error));
        for(const auto& u:natural.units())if(u.owner){moved=moved || u.landHeading>=0;fortified=fortified || u.activity==Activity::Fortified;}
    }
    CHECK(moved && fortified);CHECK(natural.cities().size()>natural.participants().size());
    std::cout<<"Campaign: "<<natural.cities().size()<<" cities, "<<natural.units().size()<<" units after 100 turns\n";
    std::cout<<"Rival land checks: "<<checks<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<"Rival land failure: "<<e.what()<<'\n';return 1;}}
