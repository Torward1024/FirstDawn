#include "game/Game.h"
#include "game/LandAI.h"
#include "game/Research.h"
#include "game/WorldReplay.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace firstdawn;
using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do{++checks;if(!(x))throw std::runtime_error(std::string(#x)+" at line "+std::to_string(__LINE__));}while(false)
J parse(const char* s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J read(const char* p){std::ifstream f(p);J j;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j));return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;j.object.emplace_back(key,J{});return j.object.back().second;}
void erase(J& j,const char* key){j.object.erase(std::remove_if(j.object.begin(),j.object.end(),[&](const auto& p){return p.first==key;}),j.object.end());}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
const WorldAction* captured(const Game& g){for(const auto& a:g.worldActions())if(a.kind==WorldActionKind::Capture)return &a;return nullptr;}
int main(){try{
    scrp::Vfs::mountDir("assets");Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    for(const auto& row:read("tests/fixtures/captured_advances.json").array) {
        auto r=rules;std::set<std::string> ours,theirs;
        for(const auto& item:row["advances"].array) {
            const auto index=r.research.offerOrder.at(size_t(item.at(0).asInt()));CHECK(index>=0);
            const auto& id=r.technologies[size_t(index)].id;r.rivalResearch.advanceWeights[id]={item.at(1).asInt(),item.at(2).asInt()};
            if(item.at(3).boolean)ours.insert(id);
            if(item.at(4).boolean)theirs.insert(id);
        }
        const int native=row["winner"].asInt();
        CHECK(selectCapturedAdvance(r,ours,theirs,row["personality"].asInt())==(native<0 ? -1 : r.research.offerOrder.at(size_t(native))));
    }
    for(const auto& row:read("tests/fixtures/occupation_priority.json").array)
        CHECK(landOccupationScore(rules.rivalOccupation,row.at(0).asInt(),row.at(1).boolean,row.at(2).boolean)==row.at(3).asInt());
    const auto script=read("tests/scenarios/rival_occupation.json");
    auto setup=[&](const Rules& r,const Limits& l,const J& s,unsigned seed=1) {
        Game g(r,l);g.newGame(seed);if(!g.scenario(s,error))throw std::runtime_error(error);++checks;return g;
    };
    auto turn=[&](Game& g){CHECK(g.apply({Order::EndTurn},error));};
    auto roundTrip=[&](const Game& g,const Rules& r,const Limits& l){Game loaded(r,l);CHECK(loaded.restore(g.snapshot(),error));CHECK(encoded(g.snapshot())==encoded(loaded.snapshot()));};
    auto game=setup(rules,limits,script);turn(game);CHECK(!game.turnPending() && !game.conquestChoice());
    const auto* town=game.cityAt(10,10);CHECK(town && town->owner==3 && town->population==3 && town->shields==0);
    CHECK(game.money()==240 && game.money(3)==1160 && game.capital()==0);
    CHECK(game.knows("physics",3) && game.knows("physics") && !game.knows("bronze_working",3));
    CHECK(!town->inheritedProduction && game.canProduce(town->id,town->production));
    CHECK(!game.unit(7) && !game.unit(8) && !game.unit(9) && game.unit(1) && game.unit(30)->home==40);
    const auto* action=captured(game);CHECK(action && action->visible && action->citiesBefore[0].owner==0 && action->citiesAfter[0].owner==3);
    CHECK(std::any_of(action->before.begin(),action->before.end(),[](const Unit& u){return u.id==9;}));
    CHECK(action->event.key=="notice.rival_city_captured_technology");roundTrip(game,rules,limits);
    WorldReplay replay;replay.begin(game,100,100,100,false);bool saw=false;uint64_t time=100;
    while(replay.active()) {
        if(replay.current()->kind==WorldActionKind::Capture) {
            saw=true;CHECK(replay.cityAt(10,10)->owner==0);CHECK(replay.motion().unit==30);
            CHECK(replay.participant(30));CHECK(!replay.participant(7) && !replay.participant(9));
        }
        time+=100;replay.advance(time);
    }
    CHECK(saw && replay.cityAt(10,10)->owner==3 && replay.units().size()==game.units().size());
    // A different victim supplies its own treasury and advances; the human is unchanged.
    auto rival=script;auto& s=field(rival,"setup");field(field(s,"cities").array[0],"owner")=parse("2");field(s,"capital")=parse("0");
    field(field(s,"cities").array[0],"production")=parse("\"barracks\"");field(field(s,"cities").array[0],"shields")=parse("0");
    field(s,"units").array.erase(field(s,"units").array.begin()+1,field(s,"units").array.begin()+4);
    field(s,"foreign_treasuries")=parse("[{\"owner\":2,\"money\":900},{\"owner\":3,\"money\":200}]");
    field(s,"foreign_knowledge")=parse("[{\"owner\":2,\"known\":[\"astronomy\"]},{\"owner\":3,\"known\":[]}]");
    field(s,"foreign_economies").array.push_back(parse("{\"owner\":2,\"government\":\"anarchy\",\"trade_rates\":[0,0,10]}"));
    auto other=setup(rules,limits,rival);turn(other);CHECK(other.cityAt(10,10)->owner==3);
    CHECK(other.money()==1200 && other.money(2)==180 && other.money(3)==920);
    CHECK(other.knows("astronomy",3) && !other.knows("physics",3) && !other.conquestChoice());roundTrip(other,rules,limits);
    // Even a razed city grants plunder and one ordinary advance.
    auto raze=script;field(field(field(raze,"setup"),"cities").array[0],"population")=parse("1");
    auto destroyed=setup(rules,limits,raze);turn(destroyed);CHECK(!destroyed.cityAt(10,10));
    CHECK(destroyed.money()==600 && destroyed.money(3)==800 && destroyed.knows("physics",3));CHECK(captured(destroyed)->citiesAfter.empty());roundTrip(destroyed,rules,limits);
    auto peaceful=script;field(field(peaceful,"setup"),"peace_treaties")=parse("[[0,3]]");
    auto peace=setup(rules,limits,peaceful);turn(peace);CHECK(peace.cityAt(10,10)->owner==0 && !captured(peace) && peace.unit(9));
    auto disabled=rules;disabled.rivalOccupation.enabled=false;field(field(disabled.source,"rival_occupation"),"enabled").boolean=false;
    auto off=setup(disabled,limits,script);turn(off);CHECK(off.cityAt(10,10)->owner==0 && !captured(off));
    // Overflow/limits reject only the attempted capture; its city and home units remain.
    auto rich=script;field(field(rich,"setup"),"foreign_treasuries")=parse("[{\"owner\":3,\"money\":\"18446744073709551615\"}]");
    auto overflow=setup(rules,limits,rich);turn(overflow);CHECK(overflow.cityAt(10,10)->owner==0 && overflow.money()==1200 && overflow.money(3)==UINT64_MAX && overflow.unit(9));
    auto caps=limits;caps.money=1000;auto capped=script;field(field(capped,"setup"),"money")=parse("900");
    field(field(capped,"setup"),"foreign_treasuries")=parse("[{\"owner\":3,\"money\":500}]");
    auto blocked=setup(rules,caps,capped);turn(blocked);CHECK(blocked.cityAt(10,10)->owner==0 && blocked.money()==900 && blocked.money(3)==500 && blocked.unit(9));
    auto wideRules=rules;wideRules.rivalResearch.enabled=wideRules.rivalProduction.enabled=wideRules.financePolicy.rivalRatesEnabled=false;
    field(field(field(wideRules.source,"finance_policy"),"rival_rates"),"enabled").boolean=false;
    field(field(wideRules.source,"rival_research"),"enabled").boolean=false;
    field(field(wideRules.source,"rival_production"),"enabled").boolean=false;
    auto wide=script;field(field(wide,"setup"),"foreign_research")=parse("[{\"owner\":3,\"progress\":0,\"future_technologies\":\"18446744073709551614\"}]");
    auto full=setup(wideRules,limits,wide);turn(full);
    CHECK(full.cityAt(10,10)->owner==0 && full.money()==1200 && !full.knows("physics",3) && full.unit(9));roundTrip(full,wideRules,limits);
    // Winning a battle does not enter its tile; occupation is the following action.
    auto battleRules=rules;battleRules.contactScheduling=false;field(field(battleRules.source,"contact_scheduling"),"enabled").boolean=false;
    auto defended=script;field(field(defended,"setup"),"units").array.push_back(parse("{\"id\":2,\"type\":\"diplomat\",\"x\":10,\"y\":10,\"home\":20}"));
    field(field(field(defended,"setup"),"cities").array[0],"buildings").array.push_back(parse("\"city_walls\""));
    auto fight=setup(battleRules,limits,defended,2);turn(fight);
    if(!fight.cityAt(10,10) || fight.cityAt(10,10)->owner!=3) {
        for(const auto& a:fight.worldActions()) std::cerr<<"Action "<<int(a.kind)<<" actor "<<a.actor<<" at "<<a.x<<","<<a.y<<" key "<<a.event.key<<'\n';
        for(const auto& u:fight.units())std::cerr<<"Unit "<<u.id<<" at "<<u.x<<","<<u.y<<" moves "<<u.moves<<'\n';
    }
    CHECK(fight.cityAt(10,10) && fight.cityAt(10,10)->owner==3);
    auto first=std::find_if(fight.worldActions().begin(),fight.worldActions().end(),[](const auto& a){return a.kind==WorldActionKind::Battle;});
    auto entry=std::find_if(fight.worldActions().begin(),fight.worldActions().end(),[](const auto& a){return a.kind==WorldActionKind::Capture;});
    CHECK(first!=fight.worldActions().end() && entry!=fight.worldActions().end() && first<entry);roundTrip(fight,battleRules,limits);
    // A post-capture contact saves committed rewards, then resumes without repeating them.
    auto contact=script;auto& scout=field(field(contact,"setup"),"units").array[0];field(scout,"x")=parse("11");field(scout,"y")=parse("11");
    auto paused=setup(rules,limits,contact);turn(paused);CHECK(paused.turnPending() && paused.cityAt(10,10)->owner==3 && paused.audience().owner==3);
    CHECK(paused.money()==240 && paused.money(3)==1160 && paused.knows("physics",3));
    Game loaded(rules,limits);CHECK(loaded.restore(paused.snapshot(),error));
    CHECK(paused.apply({Order::Audience,0,3,0,"decline"},error));CHECK(loaded.apply({Order::Audience,0,3,0,"decline"},error));
    CHECK(encoded(paused.snapshot())==encoded(loaded.snapshot()) && paused.turn()==1 && !paused.turnPending());
    CHECK(paused.money()==240 && paused.money(3)==1160);roundTrip(paused,rules,limits);
    // Older compatible rules migrate the optional policy without transferring any city.
    auto old=setup(rules,limits,script).snapshot();erase(field(old,"rules"),"rival_occupation");CHECK(loaded.restore(old,error));CHECK(loaded.cityAt(10,10)->owner==0);
    std::cout<<"Occupation: "<<checks<<" checks, 96 native advance and 20 priority cases passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Occupation failure: "<<e.what()<<'\n';return 1;}}
