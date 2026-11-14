#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
namespace {
#define CHECK(x) do {if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)
J read(const char* path) {
    std::ifstream f(path);J j;
    CHECK(f && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j));return j;
}
J& field(J& obj,const char* key) {
    for (auto& entry:obj.object) if (entry.first==key) return entry.second;
    throw std::runtime_error(std::string("Missing field ")+key);
}
void erase(J& obj,const char* key) {
    obj.object.erase(std::remove_if(obj.object.begin(),obj.object.end(),[&](const auto& e){return e.first==key;}),obj.object.end());
}
J parse(const std::string& data) {J j;CHECK(scrp::Json::parse(data,j));return j;}
std::string encoded(const J& j) {std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
void restore(Game& g,const J& saved) {std::string error;if(!g.restore(saved,error)) throw std::runtime_error(error);}
void apply(Game& g,const Command& cmd) {std::string message;if(!g.apply(cmd,message)) throw std::runtime_error(message);}
void scenario(Game& g,const J& scene) {std::string error;if(!g.scenario(scene,error)) throw std::runtime_error(error);}
const Command keep{Order::YearLimitChoice,0,0,0,"continue"};
void nativeCases(const CivilizationScoreRules& p,const J& cases) {
    CHECK(cases["scores"].size()==70);
    for (const auto& row:cases["scores"].array) {
        auto n=[&](size_t i){return row.at(i).asInt();};
        CivilizationScore s;
        s.citizens=uint64_t(n(0)+n(1)-n(2));s.wonders=n(3);s.pollution=n(4);s.future=n(6);
        s.peaceTurns=n(10)>0 ? n(5) : 0;
        if (n(9)==n(10)) {s.shipPopulation=n(7);s.shipSuccess=unsigned(n(8));}
        CHECK(s.citizens==uint64_t(n(12)) && s.wonders*p.wonderPoints==uint64_t(n(13)));
        CHECK(s.peaceBonus(p)==uint64_t(n(14)) && s.total(p)==uint64_t(n(15)));
        CHECK(civilizationRating(s.total(p),n(11),p)==uint64_t(n(16)));
    }
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    const auto cases=read("tests/fixtures/civilization_score.json");nativeCases(rules.civilizationScore,cases);
    const auto demo=read("tests/scenarios/civilization_score.json");
    auto intro=demo;erase(intro,"expect");field(intro,"commands").array.clear();
    Game g(rules,limits);g.newGame(1);scenario(g,intro);const auto before=g.snapshot();
    CHECK(!g.finalScore());apply(g,{Order::Retire});
    CHECK(g.recordedScore()->wonders==2 && g.recordedScore()->pollution==1 && g.recordedScore()->future==2);
    CHECK(g.recordedScore()->peaceBonus(rules.civilizationScore)==99);
    const auto initial=encoded(g.snapshot());restore(g,g.snapshot());CHECK(encoded(g.snapshot())==initial);
    auto ship=before;field(ship,"spaceship").array[3]=scrp::Json::uint64Value(3);
    ship.object.emplace_back("spaceship_landing",parse(R"({"year":2099,"population":3,"success":77})"));
    restore(g,ship);CHECK(g.launched());restore(g,g.snapshot());apply(g,{Order::Retire});
    CHECK(g.recordedScore()->shipBonus(rules.civilizationScore)==115);
    field(field(ship,"spaceship_landing"),"year").number=2098;restore(g,ship);apply(g,{Order::Retire});
    CHECK(g.recordedScore()->shipBonus(rules.civilizationScore)==0);
    // Score happiness uses a fixed luxury rate even when the treasury uses a different one.
    restore(g,before);auto rates=before;auto& r=field(rates,"trade_rates");
    r.array[0].number=4;r.array[1].number=0;r.array[2].number=6;
    restore(g,rates);const auto display=g.cityOutput(10);
    const uint64_t citizens=6-display.unhappy+display.happy;
    std::array<uint64_t,3> live{};size_t budgetIndex=0;
    for (auto parts:{std::array<int,3>{0,0,10},{10,0,0},{4,0,6}}) {
        for (size_t i=0;i<3;++i) r.array[i].number=parts[i];
        restore(g,rates);const auto mood=g.cityOutput(10);
        live[budgetIndex++]=6-mood.unhappy+mood.happy;apply(g,{Order::Retire});
        CHECK(g.recordedScore()->citizens==citizens && g.tradeRates()==parts);
    }
    CHECK(live[0]!=live[1]);
    g.newGame(1);scenario(g,demo);
    CHECK(g.awaitingYearLimitChoice() && g.peaceTurns()==34 && g.recordedScore()->peaceBonus(rules.civilizationScore)==100);
    const auto pending=g.snapshot();const auto frozen=encoded(pending["civilization_score"]);
    const auto points=g.finalScore();apply(g,keep);apply(g,{Order::EndTurn});CHECK(g.peaceTurns()==35);
    restore(g,g.snapshot());CHECK(g.finalScore()==points && encoded(g.snapshot()["civilization_score"])==frozen);
    const auto continued=g.snapshot();apply(g,{Order::Retire});CHECK(g.finalScore()==points);
    restore(g,pending);apply(g,{Order::YearLimitChoice,0,0,0,"finish"});CHECK(g.finalScore()==points);
    const auto valid=encoded(g.snapshot());
    for (int i=0;i<5;++i) {
        auto bad=pending;
        if (i==0) erase(bad,"civilization_score");
        if (i==1) field(bad,"civilization_score")=J{};
        if (i==2) field(field(bad,"civilization_score"),"ship_success")=scrp::Json::uint64Value(101);
        if (i==3) field(bad,"peace_turns")=scrp::Json::uint64Value(UINT64_MAX);
        if (i==4) field(field(bad,"civilization_score"),"future")=scrp::Json::uint64Value(UINT64_MAX);
        CHECK(!g.restore(bad,error) && encoded(g.snapshot())==valid);
    }
    for (auto old:{pending,continued}) {
        erase(old,"civilization_score");erase(old,"peace_turns");erase(field(old,"rules"),"civilization_score");
        restore(g,old);CHECK(g.peaceTurns()==0);
        CHECK(g.finalScore().has_value()!=g.continuedAfterYearLimit());
        restore(g,g.snapshot());CHECK(g.finalScore().has_value()!=g.continuedAfterYearLimit());
    }
    auto wide=before;field(wide,"future_technologies")=scrp::Json::uint64Value(9007199254740993ULL);
    restore(g,wide);apply(g,{Order::Retire});auto widePoints=g.finalScore();
    CHECK(widePoints && *widePoints>45035996273704965ULL);
    restore(g,g.snapshot());CHECK(g.finalScore()==widePoints);
    field(wide,"future_technologies")=scrp::Json::uint64Value(UINT64_MAX);
    restore(g,wide);const auto beforeOverflow=encoded(g.snapshot());
    CHECK(!g.apply({Order::Retire},error) && encoded(g.snapshot())==beforeOverflow);
    auto combat=read("tests/scenarios/combat.json");erase(combat,"expect");g.newGame(1);scenario(g,combat);
    auto battlefield=g.snapshot();field(battlefield,"turn")=scrp::Json::uint64Value(40);
    field(battlefield,"peace_turns")=scrp::Json::uint64Value(7);
    field(field(battlefield,"units").array.front(),"x").number=17;
    // Hostile human and rival DOS slots are mapped to FirstDawn player zero and rival one.
    for (const auto& row:cases["peace_clock"].array) {
        const int year=row.at(0).asInt(), first=row.at(2).asInt(), second=row.at(3).asInt();
        if (!year || first==0 || second==0 || first==2) continue; // No year zero or barbarian units in this campaign.
        if (first==-1) {
            auto calm=before;field(calm,"year")=parse(std::to_string(year));
            field(calm,"peace_turns")=scrp::Json::uint64Value(7);restore(g,calm);
            apply(g,{Order::EndTurn});CHECK(g.peaceTurns()==uint64_t(row.at(5).asInt()));
        } else {
            field(battlefield,"year")=parse(std::to_string(year));restore(g,battlefield);
            apply(g,{Order::Move,1,1,0});CHECK(g.audience().owner==1 && g.peaceTurns()==7);
            apply(g,{Order::Audience,0,1,0,"decline"});apply(g,{Order::Move,1,1,0});
            CHECK(g.peaceTurns()==uint64_t(row.at(4).asInt()));restore(g,g.snapshot());
        }
    }
    auto hidden=read("tests/scenarios/rival_attacks.json");auto& world=field(hidden,"setup");
    field(world,"units").array.front().object.emplace_back("owner",parse("2"));
    world.object.emplace_back("turn",parse("40"));world.object.emplace_back("year",parse("1999"));
    world.object.emplace_back("peace_turns",parse("30"));g.newGame(1);scenario(g,hidden);
    apply(g,{Order::EndTurn});
    CHECK(std::any_of(g.worldActions().begin(),g.worldActions().end(),[](const WorldAction& a){return a.kind==WorldActionKind::Battle;}));
    CHECK(g.peaceTurns()==0);restore(g,g.snapshot());
    // Capturing an undefended city goes through the occupation path without a unit battle.
    auto assault=read("tests/scenarios/conquest.json");g.newGame(1);scenario(g,assault);
    auto last=g.snapshot();field(last,"peace_turns")=scrp::Json::uint64Value(7);restore(g,last);
    apply(g,{Order::Move,6,1,0});CHECK(g.peaceTurns()==7);
    apply(g,{Order::Research,0,0,0,"writing"});CHECK(g.finalScore()==1296 && !g.recordedScore());
    // Preserve the original final-year score if the same conquest happens later.
    field(last,"year")=scrp::Json::uint64Value(2099);restore(g,last);apply(g,{Order::EndTurn});
    CHECK(g.awaitingYearLimitChoice());const auto lastScore=g.finalScore();apply(g,keep);
    apply(g,{Order::Move,6,1,0});apply(g,{Order::Research,0,0,0,"writing"});
    CHECK(g.outcome()==GameOutcome::Conquest && g.finalScore()==lastScore && !g.conquestScore());restore(g,g.snapshot());
    CivilizationScore large;large.citizens=UINT64_MAX;
    CHECK(large.total(rules.civilizationScore)==UINT64_MAX);
    CHECK(civilizationRating(UINT64_MAX,4,rules.civilizationScore)==UINT64_MAX/10);
    large.wonders=1;large.pollution=2;CHECK(large.total(rules.civilizationScore)==UINT64_MAX);
    auto mod=rules.source;field(field(mod,"civilization_score"),"points_per_wonder").number=7;
    Rules custom;CHECK(custom.parse(mod,error));CivilizationScore one;one.wonders=1;CHECK(one.total(custom.civilizationScore)==7);
    field(field(mod,"civilization_score"),"rating_divisor").number=0;CHECK(!custom.parse(mod,error));
    std::cout<<"Civilization scores, ratings and saved results passed\n";return 0;
} catch (const std::exception& e) {std::cerr<<"Score failure: "<<e.what()<<'\n';return 1;}}
