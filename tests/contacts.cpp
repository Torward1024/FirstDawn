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
int main(){try{
    scrp::Vfs::mountDir("assets");Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    for(const auto& row:read("tests/fixtures/sight_contact.json").array)
        CHECK(sightContactEligible(Domain(row.at(0).asInt()),Domain(row.at(1).asInt()),row.at(2).boolean,row.at(3).boolean)==row.at(4).boolean);
    Game game(rules,limits),loaded(rules,limits);game.newGame(1);
    CHECK(game.scenario(parse(R"({"setup":{"default_terrain":"grassland","units":[{"id":1,"type":"militia","x":9,"y":10},{"id":2,"type":"militia","owner":2,"x":11,"y":10},{"id":3,"type":"militia","owner":3,"x":11,"y":11}],"cities":[]},"commands":[]})"),error));
    CHECK(game.apply({Order::Move,1,1,0},error));CHECK(game.audience().owner>0 && !game.turnPending());
    CHECK(game.unit(1)->x==10 && game.unit(1)->moves==0 && game.turn()==0);
    CHECK(loaded.restore(game.snapshot(),error));CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    answer(game,"decline");answer(loaded,"decline");CHECK(game.audience().owner>0);
    answer(game,"decline");answer(loaded,"decline");CHECK(game.audience().owner<0 && !game.snapshot().contains("sight_probe"));
    CHECK(game.unit(1)->x==10 && game.unit(1)->moves==0 && game.contacts().size()==2);
    CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    // Contacts stop both rival stages before later owners act. City finances have already run once.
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
