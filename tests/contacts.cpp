#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace firstdawn;
using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do {++checks;if(!(x)) throw std::runtime_error(std::string(#x)+" at line "+std::to_string(__LINE__));} while(false)
J parse(const char* text){J j;CHECK(scrp::Json::parse(text,j));return j;}
J read(const char* path){std::ifstream f(path);J j;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j));return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;j.object.emplace_back(key,J{});return j.object.back().second;}
void erase(J& j,const char* key){j.object.erase(std::remove_if(j.object.begin(),j.object.end(),[&](const auto& p){return p.first==key;}),j.object.end());}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
void answer(Game& game,const char* action,Order order=Order::Audience){std::string error;CHECK(game.apply({order,0,game.audience().owner,0,action},error));}
void ownerTurns(const Rules& rules,const Limits& limits) {
    const auto native=read("tests/fixtures/owner_turns.json");
    auto script=read("tests/scenarios/owner_turns.json");
    field(script,"commands")=parse("[]");erase(script,"expect");
    Game game(rules,limits),loaded(rules,limits),legacy(rules,limits);
    std::string error;game.newGame(1);CHECK(game.scenario(script,error));
    const auto before=game.snapshot();
    const auto rates=game.tradeRates(3);
    const auto treasury=game.money(3),science=game.research(3);
    CHECK(game.apply({Order::EndTurn},error));
    auto first=game.snapshot();
    CHECK(first["pending_turn"]["owner_slot"].asInt()==2 && game.audience().owner==2);
    CHECK(game.needsProductionChoice(20) && game.turn()==0);
    CHECK(!game.unit(41) && !game.unit(42));
    for (const auto index:{0,2}) CHECK(encoded(first["cities"].at(index))==encoded(before["cities"].at(index)));
    CHECK(game.tradeRates(3)==rates && game.money(3)==treasury && game.research(3)==science);
    CHECK(loaded.restore(first,error));answer(game,"decline");answer(loaded,"decline");
    const auto second=game.snapshot();CHECK(encoded(second)==encoded(loaded.snapshot()));
    CHECK(second["pending_turn"]["owner_slot"].asInt()==3 && game.audience().owner==3 && game.turn()==0);
    // Read the expected city slots from the DOS trace, then observe the new unit
    // IDs/home cities at the second meeting, before these units get their moves.
    std::vector<int> expected;
    for (const auto& row:native["contact"].array)
        if (row.at(0).asString()=="city" && row.at(1).asInt()==3) expected.push_back(row.at(2).asInt());
    CHECK(expected.size()==2);
    for (size_t i=0;i<expected.size();++i) {
        const auto* built=game.unit(41+i);CHECK(built && built->owner==3);
        const auto* town=game.cityAt(built->x,built->y);
        CHECK(town && town->id==built->home && town->planningSlot==uint64_t(expected[i]));
    }
    CHECK(encoded(first["cities"].at(1))==encoded(second["cities"].at(1)));
    auto old=second;erase(field(old,"pending_turn"),"owner_slot");CHECK(legacy.restore(old,error));
    CHECK(encoded(legacy.snapshot())==encoded(old));
    CHECK(loaded.restore(second,error));
    answer(game,"decline");answer(loaded,"decline");answer(legacy,"decline");
    CHECK(game.turn()==1 && !game.turnPending() && encoded(game.snapshot())==encoded(loaded.snapshot()));
    CHECK(encoded(legacy.snapshot())==encoded(game.snapshot()));
    // The earlier rival has an army and the later one has a settler. The
    // military meeting must happen first, before the later settler can move.
    auto reversed=script;auto& setup=field(reversed,"setup");
    auto& units=field(setup,"units").array;
    field(units[1],"owner")=parse("3");field(units[2],"owner")=parse("2");
    for (auto& town:field(setup,"cities").array)
        if (town["owner"].asInt()==3) field(town,"owner")=parse("2");
    game.newGame(1);CHECK(game.scenario(reversed,error));CHECK(game.apply({Order::EndTurn},error));
    CHECK(game.audience().owner==2 && game.snapshot()["pending_turn"]["stage"].asInt()==2);
    CHECK(loaded.restore(game.snapshot(),error));answer(game,"decline");answer(loaded,"decline");
    CHECK(game.audience().owner==3 && game.snapshot()["pending_turn"]["stage"].asInt()==1);
    CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    // A checkpoint cannot credit a different owner's cities on resume.
    auto invalid=second;field(field(invalid,"pending_turn"),"owner_slot")=parse("2");
    const auto stable=encoded(game.snapshot());CHECK(!game.restore(invalid,error));CHECK(encoded(game.snapshot())==stable);

    // Play the human in DOS slot 2. An earlier army meets the human before
    // the human city's income and completion; the later owner sees both.
    auto middle=script;auto& mid=field(middle,"setup");
    auto& army=field(mid,"units").array;auto& towns=field(mid,"cities").array;
    field(army[1],"owner")=parse("7");
    field(army[2],"owner")=parse("1");field(army[2],"home")=parse("40");
    field(towns[0],"owner")=parse("7");field(towns[0],"planning_slot")=parse("127");
    field(towns[1],"planning_slot")=parse("3");
    field(towns[2],"owner")=parse("1");field(towns[2],"planning_slot")=parse("1");
    game.newGame(1,"babylonians",1,{},std::nullopt,7);CHECK(game.scenario(middle,error));
    const auto initial=game.snapshot();CHECK(game.apply({Order::EndTurn},error));
    CHECK(game.audience().owner==1 && !game.needsProductionChoice(20));
    CHECK(encoded(game.snapshot()["cities"].at(1))==encoded(initial["cities"].at(1)));
    CHECK(loaded.restore(game.snapshot(),error));answer(game,"decline");answer(loaded,"decline");
    CHECK(game.needsProductionChoice(20) && encoded(game.snapshot())==encoded(loaded.snapshot()));

    // A city captured by the first rival has already missed its new owner's
    // city pass. It cannot finish militia for the displaced owner later on.
    auto capture=parse(R"({"setup":{"default_terrain":"grassland","explored":true,
        "units":[{"id":1,"type":"settlers","x":65,"y":38},{"id":2,"type":"armor","owner":1,"home":10,"x":9,"y":10}],
        "cities":[{"id":10,"owner":1,"x":40,"y":30,"name":"Base","production":"barracks","buildings":["palace"]},
                  {"id":20,"owner":3,"x":10,"y":10,"name":"Border","population":4,"production":"militia","shields":100},
                  {"id":30,"owner":3,"x":58,"y":20,"name":"Court","production":"barracks","buildings":["palace"]}]},
        "commands":[]})");
    game.newGame(1,"babylonians",1,{},std::nullopt,3);CHECK(game.scenario(capture,error));
    CHECK(game.apply({Order::EndTurn},error));CHECK(game.turn()==1 && game.cityAt(10,10)->owner==1);
    CHECK(game.units().size()==2);

    // Earlier saves can also have two different owners in one settler queue.
    auto settlers=parse(R"({"setup":{"default_terrain":"grassland","explored":true,
        "units":[{"id":1,"type":"militia","x":10,"y":10},{"id":2,"type":"settlers","owner":2,"x":11,"y":10},
                 {"id":3,"type":"settlers","owner":3,"x":9,"y":10}],
        "cities":[{"id":20,"x":5,"y":5,"name":"Home","production":"barracks","shields":40}]},"commands":[]})");
    game.newGame(1);CHECK(game.scenario(settlers,error));CHECK(game.apply({Order::EndTurn},error));
    CHECK(game.audience().owner==2);
    auto combined=game.snapshot();auto& phase=field(combined,"pending_turn");
    field(phase,"order")=parse("[2,3]");
    CHECK(!loaded.restore(combined,error));
    erase(phase,"owner_slot");CHECK(legacy.restore(combined,error));
    const auto paid=legacy.cityAt(5,5)->food;answer(legacy,"decline");
    CHECK(legacy.audience().owner==3 && !legacy.snapshot()["pending_turn"].contains("owner_slot"));
    CHECK(loaded.restore(legacy.snapshot(),error));answer(legacy,"decline");answer(loaded,"decline");
    CHECK(legacy.turn()==1 && legacy.cityAt(5,5)->food==paid && encoded(legacy.snapshot())==encoded(loaded.snapshot()));

    // If the next owner's income exceeds a configured cap, the earlier
    // diplomatic checkpoint (including its unanswered meeting) stays intact.
    auto cappedScript=script;auto& economy=field(cappedScript,"setup");
    field(economy,"default_terrain")=parse("\"river\"");field(economy,"money")=parse("0");
    field(economy,"foreign_treasuries")=parse(R"([{"owner":3,"money":1000}])");
    field(economy,"foreign_economies")=parse(R"([{"owner":3,"government":"despotism","trade_rates":[0,10,0]}])");
    auto cappedLimits=limits;cappedLimits.money=1000;Game capped(rules,cappedLimits);capped.newGame(1);
    CHECK(capped.scenario(cappedScript,error));CHECK(capped.budget(3).taxes>capped.budget(3).upkeep);
    CHECK(capped.apply({Order::EndTurn},error));CHECK(capped.audience().owner==2);
    const auto checkpoint=encoded(capped.snapshot());CHECK(!capped.apply({Order::Audience,0,2,0,"decline"},error));
    CHECK(error=="notice.money_limit" && encoded(capped.snapshot())==checkpoint);
}
int main(){try{
    scrp::Vfs::mountDir("assets");Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    for(const auto& row:read("tests/fixtures/sight_contact.json").array)
        CHECK(sightContactEligible(Domain(row.at(0).asInt()),Domain(row.at(1).asInt()),row.at(2).boolean,row.at(3).boolean)==row.at(4).boolean);
    ownerTurns(rules,limits);
    Game game(rules,limits),loaded(rules,limits);game.newGame(1);
    CHECK(game.scenario(parse(R"({"setup":{"default_terrain":"grassland","units":[{"id":1,"type":"militia","x":9,"y":10},{"id":2,"type":"militia","owner":2,"x":11,"y":10},{"id":3,"type":"militia","owner":3,"x":11,"y":11}],"cities":[]},"commands":[]})"),error));
    CHECK(game.apply({Order::Move,1,1,0},error));CHECK(game.audience().owner>0 && !game.turnPending());
    CHECK(game.unit(1)->x==10 && game.unit(1)->moves==0 && game.turn()==0);
    CHECK(loaded.restore(game.snapshot(),error));CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    answer(game,"decline");answer(loaded,"decline");CHECK(game.audience().owner>0);
    answer(game,"decline");answer(loaded,"decline");CHECK(game.audience().owner<0 && !game.snapshot().contains("sight_probe"));
    CHECK(game.unit(1)->x==10 && game.unit(1)->moves==0 && game.contacts().size()==2);
    CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    // Two consecutive meetings preserve the human city's completed order and finances.
    game.newGame(1);CHECK(game.scenario(read("tests/scenarios/contact_phases.json"),error));const auto initial=game.snapshot();
    CHECK(game.apply({Order::EndTurn},error));CHECK(game.turnPending() && game.turn()==0 && game.audience().owner==2);
    const auto paused=game.snapshot();CHECK(paused["pending_turn"]["stage"].asInt()==1);
    CHECK(paused["pending_turn"]["events"].size()>0);CHECK(game.needsProductionChoice(20));
    const auto treasury=game.money();const auto food=game.cities()[0].food;const auto shields=game.cities()[0].shields;
    CHECK(loaded.restore(paused,error));CHECK(encoded(loaded.snapshot())==encoded(paused));
    for(const auto order:{Order::Move,Order::EndTurn,Order::Production,Order::Government}) {
        CHECK(!game.apply({order,1,1,0},error));CHECK(encoded(game.snapshot())==encoded(paused));
    }
    answer(game,"decline");answer(loaded,"decline");CHECK(game.turnPending() && game.audience().owner==3);
    CHECK(game.snapshot()["pending_turn"]["stage"].asInt()==2);CHECK(game.money()==treasury && game.cities()[0].food==food && game.cities()[0].shields==shields);
    CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    answer(game,"receive");CHECK(game.audience().offer=="peace");answer(game,"accept",Order::Peace);
    CHECK(game.turnPending() && game.audience().offer=="signed" && game.turn()==0);
    CHECK(loaded.restore(game.snapshot(),error));answer(game,"leave");answer(loaded,"leave");
    CHECK(!game.turnPending() && game.turn()==1 && game.atPeace(0,3));CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    CHECK(game.money()==treasury && game.cities()[0].food==food && game.cities()[0].shields==shields);
    // Reject malformed cursors, paths, events and missing continuation/probe atomically.
    for(const auto* bad:{"cursor","stage","visited","order","human","started","events","threat"}) {
        auto state=paused;auto& phase=field(state,"pending_turn");
        if(std::string(bad)=="cursor") field(phase,bad)=parse("999");
        else if(std::string(bad)=="stage") field(phase,bad)=parse("0");
        else if(std::string(bad)=="visited") field(phase,bad)=parse("[999999999]");
        else if(std::string(bad)=="order") field(phase,bad)=parse("[2,2]");
        else if(std::string(bad)=="human") field(phase,"order")=parse("[2,1]");
        else if(std::string(bad)=="events") field(phase,bad)=parse("[{}]");
        else field(phase,bad)=parse("0");
        const auto stable=encoded(game.snapshot());CHECK(!game.restore(state,error));CHECK(encoded(game.snapshot())==stable);
    }
    for(const auto* missing:{"audience","sight_probe","pending_turn"}) {auto state=paused;erase(state,missing);CHECK(!game.restore(state,error));}
    // Resume after actual movement/RNG, comparing with a turn whose contact was already declined.
    bool found=false;
    for(unsigned seed=1;seed<=64 && !found;++seed) {
        Game moving(rules,limits);moving.newGame(seed);
        CHECK(moving.scenario(parse(R"({"setup":{"default_terrain":"grassland","units":[{"id":1,"type":"militia","x":10,"y":10},{"id":2,"type":"armor","owner":3,"home":20,"x":7,"y":10}],"cities":[{"id":20,"owner":3,"name":"Base","x":50,"y":20,"production":"barracks","buildings":["palace"]}]},"commands":[]})"),error));
        const auto start=moving.snapshot();CHECK(moving.apply({Order::EndTurn},error));
        const auto checkpoint=moving.snapshot();if(!moving.turnPending() || checkpoint["pending_turn"]["visited"].size()<2) continue;
        CHECK(encoded(checkpoint["random_state"])!=encoded(start["random_state"]));
        CHECK(loaded.restore(checkpoint,error));answer(moving,"decline");answer(loaded,"decline");CHECK(!moving.turnPending());
        CHECK(encoded(moving.snapshot())==encoded(loaded.snapshot()));
        auto quietRules=rules;quietRules.contactScheduling=false;Game quiet(quietRules,limits);auto quietStart=start;
        field(quietStart,"diplomatic_contacts")=parse("[{\"owner\":3,\"turn\":0,\"received\":false}]");
        CHECK(quiet.restore(quietStart,error));CHECK(quiet.apply({Order::EndTurn},error));
        CHECK(encoded(moving.snapshot())==encoded(quiet.snapshot()));found=true;std::cout<<"Mid-movement contact seed: "<<seed<<'\n';
    }
    CHECK(found);
    // Old rules without the optional scheduling policy still migrate without starting a turn.
    auto old=initial;erase(field(old,"rules"),"contact_scheduling");CHECK(game.restore(old,error));CHECK(!game.turnPending());
    std::cout<<"Contacts: "<<checks<<" checks, 36 native gates and resumed RNG continuation passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Contact failure: "<<e.what()<<'\n';return 1;}}
