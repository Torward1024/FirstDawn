#include "game/Game.h"
#include "game/PeaceMeeting.h"
#include "scrp/Vfs.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace firstdawn;using J=scrp::JsonValue;int checks=0;
#define CHECK(x) do {++checks;if(!(x))throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)
J parse(const char* s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J read(const char* p){std::ifstream f(p);J j;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j));return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;j.object.emplace_back(key,J{});return j.object.back().second;}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
void apply(Game& g,Order order,const char* name){std::string error;CHECK(g.apply({order,0,3,0,name},error));}
void receive(Game& g){apply(g,Order::Audience,"request");apply(g,Order::Audience,"receive");}
}
int main(){try{
    scrp::Vfs::mountDir("assets");Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    const auto cases=read("tests/fixtures/peace_assessments.json");size_t index=0;
    for(const auto& row:cases.array){MeetingContext c;
        for(const auto& r:row["regions"].array){c.regions.push_back({{r.at(0).asInt(),r.at(1).asInt(),r.at(2).asInt()},{r.at(3).asInt(),r.at(4).asInt(),r.at(5).asInt()}});c.rivalCities+=uint64_t(r.at(5).asInt());}
        c.humanPower=row["human_power"].asInt();c.rivalPower=row["rival_power"].asInt();c.money=row["money"].asInt();
        c.humanNuclear=row["human_nuclear"].asInt();c.rivalNuclear=row["rival_nuclear"].asInt();c.difficulty=row["difficulty"].asInt();
        c.first=row["first"].boolean;c.forcedPeace=row["forced"].boolean;c.rivalSenate=row["rival_senate"].boolean;
        const auto result=assessMeeting(rules.peaceMeeting,c);
        if(result.tribute!=uint64_t(row["tribute"].asInt()) || result.hostile!=row["hostile"].boolean)
            throw std::runtime_error("Native assessment "+std::to_string(index)+": "+std::to_string(result.tribute)+"/"+std::to_string(result.hostile)+" expected "+std::to_string(row["tribute"].asInt())+"/"+std::to_string(row["hostile"].boolean));
        ++index;++checks;
    }
    Game g(rules,limits);g.newGame(1);CHECK(g.scenario(read("tests/scenarios/diplomacy.json"),error));const auto initial=g.snapshot();
    receive(g);CHECK(g.audience().offer=="peace" && !g.atPeace(0,3));
    const auto offered=g.snapshot();const auto before=encoded(offered);
    CHECK(!g.apply({Order::Peace,0,2,0,"accept"},error));CHECK(encoded(g.snapshot())==before);
    CHECK(!g.apply({Order::Peace,0,3,0,"unknown"},error));CHECK(encoded(g.snapshot())==before);
    apply(g,Order::Peace,"accept");CHECK(g.atPeace(0,3) && g.atPeace(3,0));CHECK(g.audience().offer=="signed");
    CHECK(g.contacts().at(3).defer==16);CHECK(!g.apply({Order::EndTurn},error));
    Game loaded(rules,limits);CHECK(loaded.restore(g.snapshot(),error));CHECK(loaded.audience().offer=="signed");
    apply(g,Order::Audience,"leave");apply(loaded,Order::Audience,"leave");CHECK(encoded(g.snapshot())==encoded(loaded.snapshot()));
    CHECK(g.contacts().at(3).defer==16);CHECK(!g.apply({Order::Move,1,1,0},error));CHECK(error=="notice.peace_treaty");
    auto state=g.snapshot();field(state,"turn")=scrp::Json::uint64Value(31);CHECK(g.restore(state,error));CHECK(!g.contactDue(3));
    field(state,"turn")=scrp::Json::uint64Value(32);CHECK(g.restore(state,error));CHECK(g.contactDue(3));
    CHECK(g.restore(offered,error));apply(g,Order::Peace,"reject");CHECK(!g.atPeace(0,3) && g.audience().owner<0);
    for(const auto* government:{"republic","democracy"}){
        state=offered;field(state,"government")=parse((std::string("\"")+government+"\"").c_str());
        CHECK(g.restore(state,error));apply(g,Order::Peace,"reject");CHECK(g.atPeace(0,3) && g.audience().offer=="senate");
        CHECK(loaded.restore(g.snapshot(),error));apply(loaded,Order::Audience,"leave");CHECK(loaded.atPeace(0,3));
    }
    g.newGame(1,{},4);CHECK(g.scenario(read("tests/scenarios/peace_tribute.json"),error));receive(g);
    CHECK(g.audience().offer=="tribute");const auto amount=g.audience().gold;CHECK(amount==350);
    const auto tribute=g.snapshot();const auto rivalMoney=g.money(3),humanMoney=g.money();
    CHECK(loaded.restore(tribute,error));apply(g,Order::Peace,"accept");apply(loaded,Order::Peace,"accept");
    CHECK(g.audience().offer=="peace" && !g.atPeace(0,3));CHECK(g.money()==humanMoney-amount && g.money(3)==rivalMoney+amount);
    CHECK(encoded(g.snapshot())==encoded(loaded.snapshot()));CHECK(loaded.restore(g.snapshot(),error));
    apply(g,Order::Peace,"accept");apply(g,Order::Audience,"leave");CHECK(g.atPeace(0,3));
    CHECK(g.restore(tribute,error));apply(g,Order::Peace,"reject");CHECK(g.money()==humanMoney && g.money(3)==rivalMoney && !g.atPeace(0,3));
    auto overflowing=tribute;auto& treasuries=field(overflowing,"foreign_treasuries");
    for(auto& owner:treasuries.array)if(owner["owner"].asInt()==3)field(owner,"money")=scrp::Json::uint64Value(UINT64_MAX);
    CHECK(g.restore(overflowing,error));const auto stable=encoded(g.snapshot());CHECK(!g.apply({Order::Peace,0,3,0,"accept"},error));CHECK(encoded(g.snapshot())==stable);
    auto invalid=offered;field(field(invalid,"audience"),"offer")=parse("\"signed\"");CHECK(!g.restore(invalid,error));
    invalid=tribute;field(field(invalid,"audience"),"gold")=field(invalid,"money");CHECK(!g.restore(invalid,error));
    invalid=offered;field(field(invalid,"audience"),"gold")=parse("1");CHECK(!g.restore(invalid,error));
    invalid=offered;field(field(invalid,"audience"),"offer")=parse("\"unknown\"");CHECK(!g.restore(invalid,error));
    auto legacy=initial;field(legacy,"audience")=parse("{\"owner\":3,\"received\":true}");CHECK(g.restore(legacy,error));CHECK(g.audience().offer.empty());apply(g,Order::Audience,"leave");
    state=initial;field(state,"turn")=scrp::Json::uint64Value(UINT64_MAX);CHECK(g.restore(state,error));receive(g);apply(g,Order::Peace,"accept");
    apply(g,Order::Audience,"leave");CHECK(!g.contactDue(3));CHECK(loaded.restore(g.snapshot(),error));CHECK(!loaded.contactDue(3));
    std::cout<<"Peace: "<<checks<<" checks, "<<cases.size()<<" native assessments passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
