#include "game/Game.h"
#include "game/WorldReplay.h"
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
const J* ownerEntry(const J& j,int owner){for(const auto& row:j.array)if(row["owner"].asInt()==owner)return &row;return nullptr;}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    // These fixtures isolate the pre-search permanent-loss and knowledge phases.
    rules.replacementSearch.enabled=false;field(field(rules.source,"replacement_search"),"enabled").boolean=false;
    std::ifstream f("tests/fixtures/elimination.json");J fixture;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),fixture));
    for(const auto& row:fixture["gate"].array) CHECK(permanentRivalLoss(rules.rivalElimination,row.at(0).asInt(),row.at(1).asInt(),row.at(2).asInt()==1,row.at(2).asInt()==0,row.at(3).asInt()!=0)==row.at(4).boolean);
    CHECK(permanentRivalLoss(rules.rivalElimination,UINT64_MAX,4,false,false,false));
    const auto script=parse(R"({"commands":[],"setup":{"default_terrain":"grassland","explored":false,"turn":401,"year":1800,"money":100,"government":"anarchy","known_technologies":[],
      "foreign_knowledge":[{"owner":2,"known":[]},{"owner":3,"known":[]}],"foreign_treasuries":[{"owner":2,"money":333},{"owner":3,"money":900}],
      "foreign_economies":[{"owner":2,"government":"anarchy","trade_rates":[0,0,10]},{"owner":3,"government":"anarchy","trade_rates":[0,0,10]}],
      "foreign_exploration":[{"owner":2,"cells":[1,2]},{"owner":3,"cells":[0,1,100]}],"peace_treaties":[[2,3]],
      "diplomatic_contacts":[{"owner":3,"turn":0,"received":true,"defer_turns":16}],
      "tiles":[{"x":20,"y":20,"terrain":"ocean"}],
      "units":[{"id":1,"type":"armor","x":9,"y":10},{"id":50,"type":"militia","owner":2,"x":60,"y":35},
        {"id":30,"type":"militia","owner":3,"x":45,"y":30},{"id":31,"type":"settlers","owner":3,"x":47,"y":30,"activity":"sentry"},
        {"id":32,"type":"trireme","owner":3,"x":20,"y":20},{"id":33,"type":"settlers","owner":3,"x":20,"y":20,"transport":32,"activity":"sentry"}],
      "cities":[{"id":20,"name":"Target","owner":3,"x":10,"y":10,"population":3,"production":"barracks"},
        {"id":40,"name":"Home","x":5,"y":5,"population":2,"production":"barracks"}]}})");
    auto setup=[&](const Rules& r,const J& s){Game g(r,limits);g.newGame(1);if(!g.scenario(s,error))throw std::runtime_error(error);++checks;return g;};
    auto capture=[&](Game& g){CHECK(g.apply({Order::Move,1,1,0},error));};
    auto roundTrip=[&](const Game& g,const Rules& r){Game loaded(r,limits);CHECK(loaded.restore(g.snapshot(),error));CHECK(encoded(g.snapshot())==encoded(loaded.snapshot()));};
    auto g=setup(rules,script);const auto third=encoded(*ownerEntry(g.snapshot()["foreign_exploration"],2));capture(g);
    CHECK(g.eliminated(3) && !g.eliminated(0) && !g.eliminated(2) && !g.conquestReady());
    CHECK(g.cityAt(10,10)->owner==0 && g.money()==775 && g.money(3)==0 && g.money(2)==333);
    CHECK(g.units().size()==2 && g.unit(1) && g.unit(50) && !g.unit(30) && !g.unit(31) && !g.unit(32) && !g.unit(33));
    CHECK(!g.canMeet(3) && g.eliminations().size()==1 && g.eliminations()[0].captor==0 && g.eliminations()[0].turn==401);
    auto saved=g.snapshot();CHECK(!ownerEntry(saved["foreign_exploration"],3) && !ownerEntry(saved["foreign_treasuries"],3) && !ownerEntry(saved["foreign_knowledge"],3));
    CHECK(encoded(*ownerEntry(saved["foreign_exploration"],2))==third && saved["peace_treaties"].size()==0 && saved["diplomatic_contacts"].size()==0);roundTrip(g,rules);
    CHECK(g.apply({Order::EndTurn},error));CHECK(!ownerEntry(g.snapshot()["foreign_economies"],3) && g.eliminated(3));roundTrip(g,rules);
    for(const auto& row:fixture["cleanup"].array) {
        auto s=script;auto& us=field(field(s,"setup"),"units").array;us.resize(2);
        for(const auto& native:row["units"].array) {auto u=parse("{\"id\":100,\"type\":\"militia\",\"owner\":3,\"x\":45,\"y\":30,\"activity\":\"sentry\"}");
            field(u,"id").number=100+native.at(0).asInt();const auto& type=rules.units.at(size_t(native.at(1).asInt()));field(u,"type").str=type.id;
            if(type.domain!=Domain::Land){field(u,"x").number=20;field(u,"y").number=20;}us.push_back(u);
        }
        auto model=setup(rules,s);capture(model);CHECK(model.eliminated(3));for(const auto& id:row["removed"].array)CHECK(!model.unit(100+id.asInt()));
        CHECK(row["victim_vision_cells"].asInt()==0 && row["other_masks_preserved"].boolean);CHECK(!ownerEntry(model.snapshot()["foreign_exploration"],3));roundTrip(model,rules);
    }
    // Early loss and loss of a non-final city keep the previous active-owner state.
    auto early=script;field(field(early,"setup"),"turn")=parse("350");auto alive=setup(rules,early);capture(alive);CHECK(!alive.eliminated(3) && alive.unit(31) && alive.money(3)==225);roundTrip(alive,rules);
    auto two=script;field(field(two,"setup"),"cities").array.push_back(parse("{\"id\":21,\"name\":\"Second\",\"owner\":3,\"x\":35,\"y\":10}"));auto survives=setup(rules,two);capture(survives);CHECK(!survives.eliminated(3) && survives.unit(31));
    auto off=rules;off.rivalElimination.enabled=false;field(field(off.source,"rival_elimination"),"enabled").boolean=false;auto disabled=setup(off,script);capture(disabled);CHECK(!disabled.eliminated(3) && disabled.unit(30));
    // Captured knowledge is chosen before the former owner's state is cleared.
    auto knowledge=script;field(field(knowledge,"setup"),"foreign_knowledge")=parse("[{\"owner\":2,\"known\":[]},{\"owner\":3,\"known\":[\"physics\"]}]");
    auto pending=setup(rules,knowledge);capture(pending);CHECK(pending.conquestChoice() && !pending.eliminated(3) && pending.unit(31) && pending.snapshot().contains("pending_elimination"));roundTrip(pending,rules);
    Game pendingReload(rules,limits);CHECK(pendingReload.restore(pending.snapshot(),error));CHECK(!pending.apply({Order::Research,0,0,0,"alphabet"},error));
    CHECK(pending.apply({Order::Research,0,0,0,"physics"},error));CHECK(pendingReload.apply({Order::Research,0,0,0,"physics"},error));
    CHECK(pending.knows("physics") && pending.eliminated(3) && !pending.unit(31) && !pending.conquestChoice());CHECK(encoded(pending.snapshot())==encoded(pendingReload.snapshot()));roundTrip(pending,rules);
    // A battle can destroy a size-one city without occupation or plunder.
    auto small=script;field(field(field(small,"setup"),"cities").array[0],"population")=parse("1");field(field(small,"setup"),"units").array.push_back(parse("{\"id\":2,\"type\":\"militia\",\"owner\":3,\"home\":20,\"x\":10,\"y\":10}"));
    auto battleRules=rules;battleRules.diplomacy.enabled=false;field(field(battleRules.source,"diplomacy"),"enabled").boolean=false;
    auto battle=setup(battleRules,small);capture(battle);CHECK(!battle.cityAt(10,10) && battle.eliminated(3) && battle.money()==100);roundTrip(battle,battleRules);
    // Exposed pending military/contact checkpoints remain valid after remote losses.
    auto replay=script;auto& rs=field(replay,"setup");field(rs,"peace_treaties")=parse("[]");field(rs,"diplomatic_contacts")=parse("[]");
    field(rs,"units")=parse("[{\"id\":1,\"type\":\"militia\",\"x\":11,\"y\":11},{\"id\":10,\"type\":\"armor\",\"owner\":2,\"home\":40,\"x\":9,\"y\":10},{\"id\":30,\"type\":\"militia\",\"owner\":3,\"x\":45,\"y\":30},{\"id\":31,\"type\":\"settlers\",\"owner\":3,\"x\":47,\"y\":30,\"activity\":\"sentry\"}]");
    field(field(rs,"cities").array[1],"owner")=parse("2");auto stopped=setup(rules,replay);CHECK(stopped.apply({Order::EndTurn},error));
    CHECK(stopped.turnPending() && stopped.eliminated(3) && stopped.audience().owner==2);Game loaded(rules,limits);CHECK(loaded.restore(stopped.snapshot(),error));
    CHECK(stopped.apply({Order::Audience,0,2,0,"decline"},error));CHECK(loaded.apply({Order::Audience,0,2,0,"decline"},error));CHECK(encoded(stopped.snapshot())==encoded(loaded.snapshot()) && stopped.eliminations().size()==1);roundTrip(stopped,rules);
    auto humanScene=replay;field(field(field(humanScene,"setup"),"cities").array[0],"owner")=parse("0");auto human=setup(rules,humanScene);
    CHECK(human.apply({Order::EndTurn},error));CHECK(human.cityAt(10,10)->owner==2 && !human.eliminated(0) && human.unit(1));roundTrip(human,rules);
    WorldReplay frames;frames.begin(stopped,100,100,100,true);for(uint64_t tick=100;frames.active();tick+=100)frames.advance(tick);CHECK(frames.units().size()==stopped.units().size());
    // Historical participant identity remains, while the final-rival condition is available to ending work.
    auto final=setup(rules,script).snapshot();auto& players=field(field(final,"setup"),"participants").array;players.erase(std::remove_if(players.begin(),players.end(),[](const J& p){return p["owner"].asInt()!=0 && p["owner"].asInt()!=3;}),players.end());
    auto& us=field(final,"units").array;us.erase(std::remove_if(us.begin(),us.end(),[](const J& u){return u["owner"].asInt()==2;}),us.end());
    erase(final,"peace_treaties");CHECK(loaded.restore(final,error));capture(loaded);CHECK(loaded.conquestReady() && loaded.participant(3));roundTrip(loaded,rules);
    auto wide=script;field(field(wide,"setup"),"turn")=scrp::Json::uint64Value(9007199254740993ULL);auto exact=setup(rules,wide);capture(exact);CHECK(exact.eliminations()[0].turn==9007199254740993ULL);roundTrip(exact,rules);
    // Invalid histories reject atomically instead of manufacturing a dead active owner.
    CHECK(loaded.restore(saved,error));const auto stable=encoded(loaded.snapshot());
    for(int mode=0;mode<6;++mode) {auto bad=saved;auto& records=field(bad,"eliminations").array;
        if(mode==0)field(records[0],"owner")=parse("0");
        if(mode==1)records.push_back(records[0]);
        if(mode==2)field(records[0],"turn")=parse("350");
        if(mode==3)field(records[0],"captor")=parse("3");
        if(mode==4)field(bad,"foreign_treasuries").array.push_back(parse("{\"owner\":3,\"money\":0}"));
        if(mode==5)field(bad,"units").array.push_back(parse("{\"id\":30,\"type\":\"militia\",\"owner\":3,\"x\":45,\"y\":30,\"activity\":\"active\",\"moves\":3}"));
        CHECK(!loaded.restore(bad,error));CHECK(encoded(loaded.snapshot())==stable);
    }
    auto old=setup(rules,script).snapshot();erase(field(old,"rules"),"rival_elimination");CHECK(loaded.restore(old,error));CHECK(loaded.eliminations().empty());
    for(const auto& key:{"last_respawn_turn_base","difficulty_step"}) {auto source=rules.source;field(field(source,"rival_elimination"),key).number=-1;Rules rejected;CHECK(!rejected.parse(source,error));}
    std::cout<<"Elimination: "<<checks<<" checks, 120 native gates and 16 cleanup cases passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Elimination failure: "<<e.what()<<'\n';return 1;}}
