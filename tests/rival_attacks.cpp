#include "game/Game.h"
#include "game/LandAI.h"
#include "game/WorldReplay.h"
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
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)
J parsed(const std::string& s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J& field(J& j,const std::string& key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
J fixture(const char* name){std::ifstream f(name);CHECK(bool(f));return parsed(std::string(std::istreambuf_iterator<char>(f),{}));}
bool battle(const Game& g){return std::any_of(g.worldActions().begin(),g.worldActions().end(),[](const WorldAction& a){return a.kind==WorldActionKind::Battle;});}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error));rules.contactScheduling=false;field(field(rules.source,"contact_scheduling"),"enabled").boolean=false;CHECK(limits.load(error));
    // Isolated army fixtures intentionally omit a viable human civilization.
    rules.civilizationLifecycle.humanDefeat=false;field(field(rules.source,"civilization_lifecycle"),"human_defeat").boolean=false;
    for(const auto& row:fixture("tests/fixtures/land_attack_scores.json").array){LandAttack c;
        c.estimate=row.at(0).asInt();c.stackCost=row.at(1).asInt();c.attackerCost=row.at(2).asInt();c.city=row.at(3).asInt();
        c.role=row.at(4).asInt();c.posture=row.at(5).asInt();c.attack=row.at(6).asInt();c.force=row.at(7).asInt();
        CHECK(landAttackScore(rules.rivalAttack,c)==row.at(8).asInt());}
    for(const auto& row:fixture("tests/fixtures/land_attack_estimates.json").array){
        auto r=rules;useDevelopmentWorld(r);const int a=r.unit("militia"),d=r.unit("phalanx"),t=r.terrain("grassland");
        r.units[a].attack=row.at(0).asInt();r.units[a].ignoresWalls=r.units[a].attack==12;r.units[d].defense=row.at(1).asInt();
        r.terrains[t].defensePercent=row.at(2).asInt()*50;
        Game g(r,limits);g.newGame(1);
        auto setup=parsed(R"({"setup":{"default_terrain":"grassland","units":[{"id":1,"owner":2,"type":"militia","x":10,"y":10},{"id":2,"owner":3,"type":"phalanx","x":11,"y":10}],"cities":[]},"commands":[]})");
        if(row.at(5).asInt()) field(field(setup,"setup"),"cities")=parsed(R"([{"id":20,"owner":3,"name":"Wall","x":11,"y":10,"production":"militia","buildings":["city_walls"]}])");
        CHECK(g.scenario(setup,error));Unit attacker=*g.unit(1),defender=*g.unit(2);
        attacker.moves=row.at(8).asInt();attacker.veteran=row.at(6).asInt();defender.veteran=row.at(7).asInt();
        defender.activity=row.at(3).asInt() ? Activity::Fortified : Activity::Active;
        auto saved=g.snapshot();field(saved,"tiles").array[size_t(10)*r.width+11].array[7].number=row.at(4).asInt();CHECK(g.restore(saved,error));
        CHECK(g.attackEstimate(attacker,defender)==uint64_t(row.at(9).asInt()));
    }
    Game g(rules,limits);g.newGame(1);
    auto script=parsed(R"({"setup":{"default_terrain":"grassland","explored":false,"random_state":1,"foreign_exploration":[],
        "units":[{"id":1,"type":"phalanx","x":10,"y":10},{"id":2,"type":"militia","x":5,"y":5},
        {"id":30,"type":"armor","owner":3,"home":20,"x":11,"y":10},
        {"id":31,"type":"militia","owner":3,"home":20,"x":50,"y":20}],
        "cities":[{"id":20,"name":"Rival","owner":3,"x":50,"y":20,"production":"barracks","buildings":["palace"]}]},"commands":[]})");
    CHECK(g.scenario(script,error));const auto initial=g.snapshot();CHECK(g.apply({Order::EndTurn},error));CHECK(battle(g));
    CHECK(!g.turnEvents().empty());CHECK(g.unit(2));
    const auto first=std::find_if(g.worldActions().begin(),g.worldActions().end(),[](const WorldAction& a){return a.kind==WorldActionKind::Battle;});
    CHECK(first->visible && first->actor==30 && first->x==10 && first->y==10);
    WorldReplay replay;replay.begin(g,100,10,20,false);CHECK(replay.active());CHECK(replay.current()->kind==WorldActionKind::Battle);
    CHECK(replay.participant(1) && replay.participant(30));CHECK(replay.battleTick(100)==0 && replay.battleTick(119)==51);CHECK(!replay.advance(119));CHECK(replay.advance(120));
    for(uint64_t now=140;replay.active() && now<1000;now+=20)replay.advance(now);
    CHECK(!replay.active());CHECK(replay.units().size()==g.units().size());
    for(const auto& u:g.units()){const auto v=std::find_if(replay.units().begin(),replay.units().end(),[&](const Unit& v){return v.id==u.id;});CHECK(v!=replay.units().end() && v->x==u.x && v->y==u.y && v->veteran==u.veteran);}
    replay.begin(g,0,0,0,true);CHECK(!replay.active());
    Game loaded(rules,limits);CHECK(loaded.restore(initial,error));CHECK(loaded.apply({Order::EndTurn},error));CHECK(encoded(loaded.snapshot())==encoded(g.snapshot()));
    auto peaceful=initial;peaceful.object.emplace_back("peace_treaties",parsed("[[0,3]]"));CHECK(loaded.restore(peaceful,error));
    CHECK(loaded.atPeace(0,3) && loaded.atPeace(3,0));CHECK(loaded.apply({Order::EndTurn},error));CHECK(!battle(loaded));
    CHECK(loaded.unit(1) && loaded.unit(30));CHECK(!loaded.apply({Order::Move,1,1,0},error));CHECK(error=="notice.peace_treaty");
    auto peacefulSave=loaded.snapshot();CHECK(loaded.restore(parsed(encoded(peacefulSave)),error));CHECK(loaded.atPeace(0,3));
    const auto stable=encoded(loaded.snapshot());
    for(const auto* bad:{"null","[[]]","[[3,0]]","[[0,0]]","[[0,99]]","[[0,3],[0,3]]"}){
        auto invalid=peacefulSave;field(invalid,"peace_treaties")=parsed(bad);CHECK(!loaded.restore(invalid,error));CHECK(encoded(loaded.snapshot())==stable);}
    auto off=rules;off.rivalAttack.enabled=false;field(field(off.source,"rival_attacks"),"enabled").boolean=false;
    Game disabled(off,limits);auto state=initial;field(state,"rules")=off.source;CHECK(disabled.restore(state,error));CHECK(disabled.apply({Order::EndTurn},error));CHECK(!battle(disabled));
    auto partial=rules;partial.rivalAttack.minimumMoves=10;field(field(partial.source,"rival_attacks"),"minimum_movement_thirds").number=10;
    Game slow(partial,limits);state=initial;field(state,"rules")=partial.source;CHECK(slow.restore(state,error));CHECK(slow.apply({Order::EndTurn},error));CHECK(!battle(slow));
    auto costly=rules;const auto phalanx=costly.unit("phalanx");costly.units[phalanx].cost=UINT64_MAX;
    field(field(costly.source,"units").array[size_t(phalanx)],"shield_cost")=scrp::Json::uint64Value(UINT64_MAX);
    Game overflow(costly,limits);state=initial;field(state,"rules")=costly.source;CHECK(overflow.restore(state,error));const auto safe=encoded(overflow.snapshot());
    CHECK(!overflow.apply({Order::EndTurn},error));CHECK(encoded(overflow.snapshot())==safe && overflow.worldActions().empty());
    // Distant foreign-only actions are kept out of player notices and presentation.
    auto hidden=script;auto& u=field(field(hidden,"setup"),"units").array;u[0].object.emplace_back("owner",parsed("2"));
    CHECK(loaded.scenario(hidden,error));CHECK(loaded.apply({Order::EndTurn},error));CHECK(battle(loaded));
    for(const auto& a:loaded.worldActions())if(a.kind==WorldActionKind::Battle)CHECK(!a.visible);
    CHECK(loaded.turnEvents().empty());replay.begin(loaded,0,10,20,false);CHECK(!replay.active());
    // Razing can remove supported troops whose slots are still in the turn queue.
    auto razeRules=rules;razeRules.units[razeRules.unit("militia")].defense=0;
    Game raze(razeRules,limits);raze.newGame(1);
    CHECK(raze.scenario(parsed(R"({"setup":{"default_terrain":"grassland","random_state":1,"units":[
        {"id":1,"type":"militia","owner":4,"home":40,"x":10,"y":10},
        {"id":2,"type":"militia","x":5,"y":5},{"id":30,"type":"armor","owner":3,"home":20,"x":11,"y":10},
        {"id":60,"type":"militia","owner":4,"home":40,"x":9,"y":10}],
        "cities":[{"id":20,"name":"Rival","owner":3,"x":50,"y":20,"production":"barracks","buildings":["palace"]},
        {"id":40,"name":"Target","owner":4,"x":10,"y":10,"production":"barracks","buildings":["palace"]}]},"commands":[]})"),error));
    CHECK(raze.apply({Order::EndTurn},error));CHECK(!raze.cityAt(10,10) && !raze.unit(60));CHECK(battle(raze));
    replay.begin(raze,0,10,20,true);CHECK(replay.cityAt(10,10));
    for(uint64_t now=20;replay.active() && now<1000;now+=20)replay.advance(now);
    CHECK(!replay.active() && !replay.cityAt(10,10));
    Game campaign(rules,limits);campaign.newGame(1);CHECK(campaign.apply({Order::FoundCity,1,0,0,"Rome"},error));size_t battles=0;
    for(int turn=0;turn<100;++turn) {
        if(campaign.researchTarget().empty()){const auto choices=campaign.researchChoices();if(!choices.empty())CHECK(campaign.apply({Order::Research,0,0,0,rules.technologies[choices.front()].id},error));}
        if(turn%10==0){Game resumed(rules,limits);if (!resumed.restore(campaign.snapshot(),error)) throw std::runtime_error("Turn "+std::to_string(campaign.turn())+": "+error);CHECK(resumed.apply({Order::EndTurn},error));CHECK(campaign.apply({Order::EndTurn},error));CHECK(encoded(resumed.snapshot())==encoded(campaign.snapshot()));}
        else CHECK(campaign.apply({Order::EndTurn},error));
        for(const auto& a:campaign.worldActions())if(a.kind==WorldActionKind::Battle)++battles;
    }
    CHECK(campaign.cities().size()>7);std::cout<<"Campaign: "<<campaign.cities().size()<<" cities, "<<battles<<" battles over 100 turns\n";
    for(const auto* key:{"minimum_movement_thirds","estimate_scale","cost_unit","threshold"}){auto source=rules.source;field(field(source,"rival_attacks"),key).number=0;Rules invalid;CHECK(!invalid.parse(source,error));}
    std::cout<<"Rival attack checks: "<<checks<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<"Rival attack failure: "<<e.what()<<'\n';return 1;}}
