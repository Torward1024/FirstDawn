#include "game/Game.h"
#include "game/LandMissions.h"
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
    std::ifstream f("tests/fixtures/land_missions.json");J fixture;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),fixture));
    const auto& p=rules.rivalMissions;
    for(const auto& row:fixture["priority"].array) CHECK(assaultPriority(p,row.at(0).asInt(),row.at(1).asInt(),row.at(2).asInt(),row.at(3).boolean,row.at(4).boolean,row.at(5).boolean,row.at(6).boolean)==row.at(7).asInt());
    for(const auto& row:fixture["assignment"].array) {
        std::vector<LandMission> tasks;for(const auto& t:row["tasks"].array) tasks.push_back({t.at(0).asInt(),t.at(1).asInt(),t.at(2).asInt(),t.at(3).asInt(),t.at(4).asInt(),uint64_t(t.at(5).asInt())});
        const auto& u=row["unit"];const auto selected=selectLandMission(p,tasks,u.at(0).asInt(),80,true,u.at(1).asInt(),u.at(2).asInt(),u.at(3).asInt(),u.at(4).asInt(),u.at(5).boolean,u.at(6).boolean);
        if(selected!=row["winner"].asInt())std::cerr<<"Assignment got "<<selected<<" expected "<<row["winner"].asInt()<<": "<<encoded(row)<<'\n';
        CHECK(selected==row["winner"].asInt());
    }
    for(const auto& row:fixture["insertion"].array) {
        std::vector<LandMission> tasks;for(const auto& t:row["before"].array) tasks.push_back({t.at(0).asInt(),t.at(1).asInt(),0,t.at(2).asInt(),t.at(3).asInt(),0});
        const auto& n=row["insert"];insertLandMission(p,tasks,{n.at(0).asInt(),n.at(1).asInt(),0,n.at(2).asInt(),n.at(3).asInt(),0});
        CHECK(tasks.size()==row["after"].size());for(size_t i=0;i<tasks.size();++i) {const auto& t=tasks[i];const auto& v=row["after"].at(i);
            if(t.x!=v.at(0).asInt() || t.y!=v.at(1).asInt() || t.role!=v.at(2).asInt() || t.priority!=v.at(3).asInt())std::cerr<<"Insert at "<<i<<" got "<<t.x<<","<<t.y<<","<<t.role<<","<<t.priority<<": "<<encoded(row)<<'\n';
            CHECK(t.x==v.at(0).asInt() && t.y==v.at(1).asInt() && t.role==v.at(2).asInt() && t.priority==v.at(3).asInt());}
    }
    for(const auto& row:fixture["route_score"].array) CHECK(landRouteScore(p,rules.rivalLand.navigation,row.at(0).asInt(),row.at(1).asInt(),row.at(2).asInt(),row.at(3).boolean,row.at(4).boolean,row.at(5).asInt(),row.at(6).asInt())==row.at(7).asInt());
    CHECK(missionAssignmentBase(p,0)==3 && missionAssignmentBase(p,64)==8 && missionAssignmentBase(p,UINT64_MAX)==99);
    auto unlimited=p;unlimited.taskLimit=0;std::vector<LandMission> many;
    for(int i=0;i<150;++i) insertLandMission(unlimited,many,{i,1,0,1,5,3});
    CHECK(many.size()==150);
    bool overflow=false;try{selectLandMission(p,{{79,49,0,1,5,UINT64_MAX}},3,80,false,0,0,0,1,false,false);}catch(const std::overflow_error&){overflow=true;}CHECK(overflow);
    std::ifstream scene("tests/scenarios/rival_routes.json");J script;
    CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(scene),{}),script));
    field(script,"commands").array.clear();erase(script,"expect");
    auto setup=[&](const Rules& r,const J& s,unsigned seed=1){Game g(r,limits);g.newGame(seed);if(!g.scenario(s,error)) throw std::runtime_error(error);++checks;return g;};
    auto turn=[&](Game& g){CHECK(g.apply({Order::EndTurn},error));};
    auto roundTrip=[&](const Game& g,const Rules& r){Game loaded(r,limits);CHECK(loaded.restore(g.snapshot(),error));CHECK(encoded(g.snapshot())==encoded(loaded.snapshot()));};
    auto game=setup(rules,script);turn(game);CHECK(game.unit(30)->x==6 && game.unit(30)->y==10 && game.unit(30)->landTargetX==12);roundTrip(game,rules);
    turn(game);CHECK(game.unit(30)->x>=8 && game.unit(30)->landTargetX==12);
    for(int i=0;i<4 && game.cityAt(12,10)->owner!=3;++i) turn(game);
    CHECK(game.cityAt(12,10)->owner==3 && game.unit(30)->landTargetX<0 && game.cityAt(12,10)->planningSlot==1);roundTrip(game,rules);
    auto combatRules=rules;combatRules.contactScheduling=false;field(field(combatRules.source,"contact_scheduling"),"enabled").boolean=false;
    // A guard controls both road squares, but its own occupied square can be attacked.
    auto classic=combatRules;
    classic.improvedRivalRoutes=false;
    field(field(classic.source,"movement"),"improved_rival_routes").boolean=false;
    auto road=script;
    auto& roadTiles=field(field(road,"setup"),"tiles");roadTiles=parse("[]");
    for (int x=6;x<=12;++x) {
        auto tile=parse(R"({"x":0,"y":10,"road":true})");field(tile,"x").number=x;
        roadTiles.array.push_back(std::move(tile));
    }
    auto blocked=setup(classic,road);
    auto position=blocked.snapshot();
    for (auto& unit:field(position,"units").array) {
        uint64_t id=0;
        CHECK(scrp::Json::readUInt64(unit["id"],id));
        if (id==1) {
            field(unit,"x")=parse("7");field(unit,"y")=parse("9");
        } else if (id==30) {
            field(unit,"x")=parse("6");field(unit,"land_destination")=parse(R"({"x":12,"y":10})");
        }
    }
    CHECK(blocked.restore(position,error));
    turn(blocked);
    CHECK(std::any_of(blocked.worldActions().begin(),blocked.worldActions().end(),[](const WorldAction& action) {
        return action.kind==WorldActionKind::Battle && action.actor==30 && action.x==7 && action.y==9;
    }));
    CHECK(!blocked.unit(30) || blocked.unit(30)->landTargetX<0);
    roundTrip(blocked,classic);
    auto defended=script;field(field(defended,"setup"),"units").array.push_back(parse("{\"id\":2,\"type\":\"militia\",\"home\":20,\"x\":12,\"y\":10}"));
    auto battle=setup(combatRules,defended,2);bool fought=false,occupied=false;
    for(int i=0;i<10 && battle.unit(30) && battle.cityAt(12,10)->owner!=3;++i) {
        turn(battle);for(const auto& action:battle.worldActions()) {if(action.kind==WorldActionKind::Battle)fought=true;if(action.kind==WorldActionKind::Capture){CHECK(fought);occupied=true;}}
        roundTrip(battle,combatRules);
    }
    CHECK(fought && occupied && battle.cityAt(12,10)->owner==3);
    // A local route goes around a water barrier before ordinary occupation.
    auto barrier=script;auto& barrierCells=field(field(barrier,"setup"),"tiles");barrierCells=parse("[]");
    for(int y=7;y<=13;++y) {auto node=parse("{\"x\":7,\"y\":0,\"terrain\":\"ocean\"}");field(node,"y").number=y;barrierCells.array.push_back(node);}
    auto detour=setup(rules,barrier);for(int i=0;i<12 && detour.cityAt(12,10)->owner!=3;++i) {turn(detour);CHECK(detour.unit(30));roundTrip(detour,rules);}
    CHECK(detour.cityAt(12,10)->owner==3);
    // Shared quotas eventually send additional attackers to a second target.
    auto split=script;auto& splitSetup=field(split,"setup");
    for(int id=31;id<=33;++id) {auto extra=field(splitSetup,"units").array[1];field(extra,"id").number=id;field(splitSetup,"units").array.push_back(extra);}
    auto second=field(splitSetup,"cities").array[0];field(second,"id").number=21;field(second,"y").number=20;field(second,"planning_slot").number=2;field(second,"name")=parse("\"Second\"");field(splitSetup,"cities").array.push_back(second);
    field(field(splitSetup,"foreign_exploration").array[0],"cells").array.push_back(parse("1612"));auto distributed=setup(rules,split);turn(distributed);
    CHECK(distributed.unit(30)->landTargetY==10 && distributed.unit(33)->landTargetY==20);roundTrip(distributed,rules);
    // Routing is deterministic across a saved diplomatic pause; the goal survives.
    auto contact=script;auto& scout=field(field(contact,"setup"),"units").array[0];field(scout,"x")=parse("6");field(scout,"y")=parse("11");
    auto paused=setup(rules,contact);turn(paused);CHECK(paused.turnPending() && paused.unit(30)->landTargetX==12 && paused.audience().owner==3);
    Game resumed(rules,limits);CHECK(resumed.restore(paused.snapshot(),error));const auto gold=paused.money(3);
    const auto food=paused.cityAt(3,10)->food,shields=paused.cityAt(3,10)->shields;
    CHECK(paused.apply({Order::Audience,0,3,0,"decline"},error));CHECK(resumed.apply({Order::Audience,0,3,0,"decline"},error));
    CHECK(encoded(paused.snapshot())==encoded(resumed.snapshot()) && paused.turn()==1 && !paused.turnPending() && paused.money(3)==gold);
    CHECK(paused.cityAt(3,10)->food==food && paused.cityAt(3,10)->shields==shields);
    CHECK(paused.unit(30)->landTargetX==12);CHECK(paused.apply({Order::Move,1,0,1},error));turn(paused);roundTrip(paused,rules);
    auto changed=setup(rules,script);turn(changed);auto changedSave=changed.snapshot();field(changedSave,"peace_treaties")=parse("[[0,3]]");
    CHECK(changed.restore(changedSave,error));turn(changed);CHECK(changed.unit(30)->landTargetX<0 && changed.cityAt(12,10)->owner==0);
    auto removed=setup(rules,script);turn(removed);auto removedSave=removed.snapshot();field(removedSave,"cities").array.erase(field(removedSave,"cities").array.begin());
    CHECK(removed.restore(removedSave,error));turn(removed);CHECK(removed.unit(30)->landTargetX<0);
    auto raze=script;field(field(field(raze,"setup"),"cities").array[0],"population")=parse("1");field(field(field(raze,"setup"),"units").array[0],"type")=parse("\"settlers\"");
    auto freed=setup(rules,raze);for(int i=0;i<8 && freed.cityAt(12,10);++i)turn(freed);CHECK(!freed.cityAt(12,10));
    CHECK(freed.apply({Order::FoundCity,1,0,0,"Rebuilt"},error));CHECK(freed.cityAt(70,40)->planningSlot==1 && freed.cityAt(3,10)->planningSlot==0);roundTrip(freed,rules);
    // Peace, unknown early human towns and disabled missions suppress destinations.
    auto peaceful=script;field(field(peaceful,"setup"),"peace_treaties")=parse("[[0,3]]");auto peace=setup(rules,peaceful);turn(peace);CHECK(peace.unit(30)->landTargetX<0 && peace.cityAt(12,10)->owner==0);
    auto unknown=script;field(field(unknown,"setup"),"foreign_exploration")=parse("[]");auto hidden=setup(rules,unknown);turn(hidden);CHECK(hidden.unit(30)->landTargetX<0);
    auto off=rules;off.rivalMissions.enabled=false;field(field(off.source,"rival_missions"),"enabled").boolean=false;auto disabled=setup(off,script);turn(disabled);CHECK(disabled.unit(30)->landTargetX<0);
    // A wrapped goal is approached across the seam, not around the full world.
    auto seam=script;auto& ss=field(seam,"setup");field(field(ss,"units").array[1],"x")=parse("78");field(field(ss,"cities").array[1],"x")=parse("78");field(field(ss,"cities").array[0],"x")=parse("2");field(ss,"foreign_exploration")=parse("[{\"owner\":3,\"cells\":[802]}]");
    field(field(ss,"units").array[2],"x")=parse("78");
    auto wrapped=setup(rules,seam);turn(wrapped);CHECK(wrapped.unit(30)->x<=1 && wrapped.unit(30)->landTargetX==2);roundTrip(wrapped,rules);
    // Ocean separates regions, so an ordinary land assault is not assigned.
    auto island=script;auto& cells=field(field(island,"setup"),"tiles");cells=J{};cells.type=J::Type::Array;
    for(int y=0;y<rules.height;++y) {J node=parse("{\"x\":8,\"y\":0,\"terrain\":\"ocean\"}");field(node,"y").number=y;cells.array.push_back(node);field(node,"x").number=79;cells.array.push_back(node);}
    auto separate=setup(rules,island);turn(separate);CHECK(separate.unit(30)->landTargetX<0);
    // Malformed state rejects atomically, including duplicate stable city slots.
    auto valid=setup(rules,script);turn(valid);Game loaded(rules,limits);CHECK(loaded.restore(valid.snapshot(),error));const auto stable=encoded(loaded.snapshot());
    for(int mode=0;mode<4;++mode) {auto bad=valid.snapshot();auto& u=field(bad,"units").array[1];
        if(mode==0)field(u,"owner")=parse("0");
        if(mode==1)field(field(u,"land_destination"),"x").number=rules.width;
        if(mode==2)field(field(u,"land_destination"),"extra")=parse("0");
        if(mode==3)field(field(bad,"cities").array[1],"planning_slot")=parse("1");
        CHECK(!loaded.restore(bad,error));CHECK(encoded(loaded.snapshot())==stable);
    }
    auto legacy=setup(rules,script).snapshot();erase(field(legacy,"rules"),"rival_missions");for(auto& c:field(legacy,"cities").array)erase(c,"planning_slot");
    auto& nav=field(field(field(legacy,"rules"),"rival_land"),"local_navigation");for(auto& kv:nav.object)if(kv.first=="stack_weight")kv.first="defense_weight";
    CHECK(loaded.restore(legacy,error));CHECK(loaded.cities()[0].planningSlot!=loaded.cities()[1].planningSlot);roundTrip(loaded,rules);
    auto wide=setup(rules,script).snapshot();field(field(wide,"cities").array[0],"planning_slot")=scrp::Json::uint64Value(9007199254740993ULL);
    CHECK(loaded.restore(wide,error));turn(loaded);CHECK(loaded.cityAt(12,10)->planningSlot==9007199254740993ULL && loaded.unit(30)->landTargetX==12);roundTrip(loaded,rules);
    for(const auto& key:{"units_per_base","city_period","score_limit"}) {auto source=rules.source;field(field(source,"rival_missions"),key).number=0;Rules rejected;CHECK(!rejected.parse(source,error));}
    std::cout<<"Land missions: "<<checks<<" checks; 384 native cases passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Land mission failure: "<<e.what()<<'\n';return 1;}}
