#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace firstdawn;
using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error(std::string(#x)+" at line "+std::to_string(__LINE__));} while(false)
J read(const char* file) {std::ifstream in(file);J j;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(in),{}),j));return j;}
J parse(const char* text) {J j;CHECK(scrp::Json::parse(text,j));return j;}
J& field(J& j,const char* key) {for(auto& p:j.object)if(p.first==key)return p.second;j.object.emplace_back(key,J{});return j.object.back().second;}
std::string encoded(const J& j) {std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
void accept(Game& g,const char* action) {std::string error;CHECK(g.apply({Order::Audience,0,3,0,action},error));}
}
int main() {try {
    scrp::Vfs::mountDir("assets");Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error));CHECK(limits.load(error));Game game(rules,limits);game.newGame(1);
    const auto script=read("tests/scenarios/diplomacy.json");CHECK(game.scenario(script,error));const auto start=game.snapshot();const auto originalMoney=game.money();
    CHECK(game.canMeet(3));CHECK(game.contactDue(3));CHECK(!game.canMeet(0));CHECK(!game.canMeet(-1));CHECK(!game.canMeet(99));
    CHECK(game.apply({Order::Move,1,1,0},error));CHECK(error=="notice.audience_requested");
    CHECK(game.units().size()==2 && game.unit(1)->x==10 && game.unit(1)->moves==3);CHECK(game.audience().owner==3);
    CHECK(game.money()==originalMoney && !game.atPeace(0,3));
    const auto pending=game.snapshot();const auto stable=encoded(pending);
    for (const auto order:{Order::EndTurn,Order::Move,Order::FoundCity,Order::Research}) {
        CHECK(!game.apply({order,1,1,0},error));CHECK(error=="notice.finish_audience");CHECK(encoded(game.snapshot())==stable);
    }
    CHECK(!game.apply({Order::Audience,0,2,0,"receive"},error));CHECK(encoded(game.snapshot())==stable);
    CHECK(!game.apply({Order::Audience,0,3,0,"leave"},error));CHECK(encoded(game.snapshot())==stable);
    Game loaded(rules,limits);CHECK(loaded.restore(pending,error));CHECK(encoded(loaded.snapshot())==stable);
    accept(game,"receive");CHECK(game.audience().received);CHECK(!game.atPeace(0,3));
    CHECK(loaded.restore(game.snapshot(),error));CHECK(loaded.audience().received);
    CHECK(!game.apply({Order::Audience,0,3,0,"decline"},error));
    accept(game,"leave");accept(loaded,"leave");CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    CHECK(game.contacts().at(3).received && !game.contactDue(3));CHECK(game.audience().owner==-1);
    CHECK(!game.apply({Order::Audience,0,3,0,"request"},error));CHECK(error=="notice.audience_recent");
    CHECK(game.restore(pending,error));accept(game,"decline");CHECK(!game.contacts().at(3).received);CHECK(!game.atPeace(0,3));
    CHECK(game.unit(1)->moves==3 && game.units().size()==2); // A reply cannot silently attack.
    CHECK(game.apply({Order::Move,1,1,0},error));CHECK(game.audience().owner<0 && game.unit(1)->moves<3);
    CHECK(game.restore(start,error));accept(game,"request");accept(game,"decline");
    auto repeated=game.snapshot();field(repeated,"turn")=scrp::Json::uint64Value(16);
    CHECK(game.restore(repeated,error));accept(game,"request");accept(game,"receive");accept(game,"leave");
    repeated=game.snapshot();field(repeated,"turn")=scrp::Json::uint64Value(32);
    CHECK(game.restore(repeated,error));accept(game,"request");accept(game,"decline");CHECK(game.contacts().at(3).received);
    const auto fixtures=read("tests/fixtures/contact_gate.json");
    for (const auto& row:fixtures.array) {
        auto s=start;field(s,"turn")=row["turn"];
        if (row["known"].boolean) {auto contact=parse("[{\"owner\":3,\"turn\":0,\"received\":false}]");field(contact.array[0],"turn")=row["last_turn"];field(s,"diplomatic_contacts")=contact;}
        CHECK(game.restore(s,error));CHECK(game.contactDue(3)==row["due"].boolean);
    }
    auto huge=start;field(huge,"turn")=scrp::Json::uint64Value(UINT64_MAX);
    auto contact=parse("[{\"owner\":3,\"turn\":0,\"received\":false}]");field(contact.array[0],"turn")=scrp::Json::uint64Value(UINT64_MAX-16);
    field(huge,"diplomatic_contacts")=contact;CHECK(game.restore(huge,error));CHECK(game.contactDue(3));
    field(field(huge,"diplomatic_contacts").array[0],"turn")=scrp::Json::uint64Value(UINT64_MAX-15);
    CHECK(game.restore(huge,error));CHECK(!game.contactDue(3));
    for (const auto* invalid:{"{}","[{}]","[{\"owner\":0,\"turn\":0,\"received\":false}]",
         "[{\"owner\":3,\"turn\":1,\"received\":false}]","[{\"owner\":3,\"turn\":0,\"received\":1}]",
         "[{\"owner\":3,\"turn\":0,\"received\":false,\"extra\":0}]",
         "[{\"owner\":3,\"turn\":0,\"received\":false},{\"owner\":3,\"turn\":0,\"received\":true}]"}) {
        CHECK(game.restore(start,error));const auto before=encoded(game.snapshot());auto s=start;field(s,"diplomatic_contacts")=parse(invalid);
        CHECK(!game.restore(s,error));CHECK(encoded(game.snapshot())==before);
    }
    for (const auto* invalid:{"[]","{}","{\"owner\":0,\"received\":false}","{\"owner\":3,\"received\":1}",
         "{\"owner\":3,\"received\":false,\"extra\":0}"}) {
        CHECK(game.restore(start,error));auto s=start;field(s,"audience")=parse(invalid);const auto before=encoded(game.snapshot());
        CHECK(!game.restore(s,error));CHECK(encoded(game.snapshot())==before);
    }
    for (const bool isAudience:{false,true}) {
        CHECK(game.restore(start,error));auto s=isAudience ? pending : start;
        if (isAudience) field(s,"audience").object.push_back(field(s,"audience").object.front());
        else {auto contacts=parse("[{\"owner\":3,\"turn\":0,\"received\":false}]");contacts.array[0].object.push_back(contacts.array[0].object.front());field(s,"diplomatic_contacts")=contacts;}
        const auto before=encoded(game.snapshot());CHECK(!game.restore(s,error));CHECK(encoded(game.snapshot())==before);
    }
    auto hidden=start;field(field(hidden,"units").array[1],"x").number=40;
    CHECK(game.restore(hidden,error));CHECK(!game.canMeet(3));CHECK(!game.apply({Order::Audience,0,3,0,"request"},error));
    field(hidden,"audience")=pending["audience"];CHECK(!game.restore(hidden,error));
    rules.diplomacy.enabled=false;Game disabled(rules,limits);CHECK(disabled.restore(start,error));
    CHECK(!disabled.contactDue(3));CHECK(!disabled.apply({Order::Audience,0,3,0,"request"},error));
    CHECK(!disabled.restore(pending,error));CHECK(disabled.apply({Order::Move,1,1,0},error));CHECK(disabled.audience().owner<0);
    rules.diplomacy.enabled=true;Game migrated(rules,limits);auto legacy=start;
    auto& source=field(legacy,"rules");source.object.erase(std::remove_if(source.object.begin(),source.object.end(),[](const auto& p){return p.first=="diplomacy";}),source.object.end());
    CHECK(migrated.restore(legacy,error));CHECK(migrated.contactDue(3));
    for (const auto* bad:{"null","{\"enabled\":1,\"contact_interval_turns\":16}",
         "{\"enabled\":true,\"contact_interval_turns\":0}","{\"enabled\":true,\"contact_interval_turns\":16,\"extra\":0}"}) {
        auto source=rules.source;field(source,"diplomacy")=parse(bad);Rules rejected;CHECK(!rejected.parse(source,error));
    }
    std::cout<<"Diplomacy: "<<checks<<" checks, "<<fixtures.size()<<" native contact cases passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
