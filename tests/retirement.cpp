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
J parse(const std::string& data) {J v;CHECK(scrp::Json::parse(data,v));return v;}
J read(const char* path) {std::ifstream f(path);CHECK(f);return parse(std::string(std::istreambuf_iterator<char>(f),{}));}
J& field(J& obj,const char* name) {
    for (auto& entry:obj.object) if (entry.first==name) return entry.second;
    throw std::runtime_error(std::string("Missing field ")+name);
}
void erase(J& obj,const char* name) {
    obj.object.erase(std::remove_if(obj.object.begin(),obj.object.end(),[&](const auto& e){return e.first==name;}),obj.object.end());
}
std::string encode(const J& obj) {std::string value;CHECK(scrp::Json::stringify(obj,value));return value;}
void restore(Game& game,const J& saved) {std::string error;if(!game.restore(saved,error)) throw std::runtime_error(error);}
void apply(Game& game,const Command& command) {std::string message;if (!game.apply(command,message)) throw std::runtime_error(message);}
void scenario(Game& game,const J& scene) {std::string error;if(!game.scenario(scene,error)) throw std::runtime_error(error);}
void roundTrip(Game& game) {
    const auto saved=game.snapshot();restore(game,saved);CHECK(encode(game.snapshot())==encode(saved));
}
bool warned(const Game& g) {
    return std::any_of(g.turnEvents().begin(),g.turnEvents().end(),[](const TurnEvent& e){return e.key=="retirement.warning";});
}
const Command keep{Order::YearLimitChoice,0,0,0,"continue"},finish{Order::YearLimitChoice,0,0,0,"finish"};
void compareOriginal(const Rules& rules,const Limits& limits,const J& scene,const J& oracle) {
    auto combat=read("tests/scenarios/conquest.json");
    for (int level=0;level<5;++level) {
        Game base(rules,limits);base.newGame(1,{},level);scenario(base,scene);
        Game assault(rules,limits);assault.newGame(1,{},level);scenario(assault,combat);
        const auto initial=base.snapshot(), lastAssault=assault.snapshot();
        for (const auto& row:oracle["deadline"].array) {
            auto n=[&](size_t i){return row.at(i).asInt();};
            if (n(0)!=level) continue;
            Game g=base;const bool conquest=n(2),prior=n(3);
            auto saved=conquest ? lastAssault : initial;
            field(saved,"year")=scrp::Json::uint64Value(n(1)-1);restore(g,saved);
            if (prior) {
                // Reach the deadline through an actual completed round before resuming.
                field(saved,"year")=scrp::Json::uint64Value(n(1)-2);restore(g,saved);
                apply(g,{Order::EndTurn});CHECK(g.awaitingYearLimitChoice());apply(g,keep);
            }
            if (conquest) {apply(g,{Order::Move,6,1,0});apply(g,{Order::Research,0,0,0,"writing"});}
            else apply(g,{Order::EndTurn});
            CHECK(g.year()==n(1) && warned(g)==bool(n(5)));
            CHECK((g.year()==rules.retirement.finalYear(level))==bool(n(6)));
            CHECK(g.awaitingYearLimitChoice()==bool(n(7)));
            if (g.awaitingYearLimitChoice()) {roundTrip(g);apply(g,n(4)==1 ? keep : finish);}
            CHECK(g.gameOver()==bool(n(9)) && (g.continuedAfterYearLimit() || g.gameOver())==bool(n(10)));
            CHECK(g.outcome()==(conquest ? GameOutcome::Conquest : n(9) ? GameOutcome::YearLimit : GameOutcome::Ongoing));
            if (conquest) CHECK((g.conquestScore()>0)==bool(n(8)));
            CHECK((n(11)!=0)==g.gameOver());
            roundTrip(g);
        }
    }
    for (const auto& row:oracle["retire"].array) {
        Game g(rules,limits);g.newGame(1);scenario(g,scene);
        auto saved=g.snapshot();
        // The fixture supplies a new start date for these existing cities.
        erase(saved,"campaign_history");
        const bool prior=row.at(0).asInt();
        field(saved,"turn")=scrp::Json::uint64Value(row.at(2).asInt()-(prior ? 1 : 0));
        restore(g,saved);
        if (prior) {apply(g,{Order::EndTurn});apply(g,keep);}
        auto date=g.year();apply(g,{Order::Retire});
        CHECK(g.turn()==uint64_t(row.at(2).asInt()) && g.year()==date && g.outcome()==GameOutcome::Retired);
        CHECK(!g.awaitingYearLimitChoice() && !g.canRetire() && g.continuedAfterYearLimit()==prior);
        roundTrip(g);
    }
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    const auto intro=read("tests/scenarios/retirement.json");
    compareOriginal(rules,limits,intro,read("tests/fixtures/retirement.json"));
    Game g(rules,limits);g.newGame(1);
    CHECK(g.canRetire());apply(g,{Order::Retire});CHECK(g.turn()==0 && !g.hasReadyUnit());roundTrip(g);
    CHECK(!g.apply(keep,error) && !g.apply({Order::EndTurn},error));
    g.newGame(1);scenario(g,intro);const auto before=g.snapshot();
    apply(g,{Order::EndTurn});CHECK(g.awaitingYearLimitChoice() && !g.gameOver() && !g.hasReadyUnit());
    const auto pending=g.snapshot();
    for (const Command& c:{Command{Order::EndTurn},Command{Order::Retire},Command{Order::Move,1,1,0},
             Command{Order::YearLimitChoice,0,0,0,"later"}})
        CHECK(!g.apply(c,error) && encode(g.snapshot())==encode(pending));
    apply(g,keep);const auto continued=g.snapshot();
    CHECK(g.year()==2100 && g.hasReadyUnit() && g.canRetire() && !g.apply(keep,error));
    apply(g,{Order::EndTurn});const auto after=g.snapshot();
    restore(g,pending);apply(g,keep);roundTrip(g);apply(g,{Order::EndTurn});CHECK(encode(g.snapshot())==encode(after));
    restore(g,pending);apply(g,finish);const auto finished=g.snapshot();
    CHECK(!g.apply(keep,error) && !g.apply({Order::EndTurn},error));roundTrip(g);
    for (int i=0;i<8;++i) {
        auto bad=i==3 ? after : i==4 ? finished : pending;
        if (i==0) field(field(bad,"year_limit"),"turn")=scrp::Json::uint64Value(0);
        if (i==1) field(field(bad,"year_limit"),"continued")=parse("1");
        if (i==2) field(bad,"year")=scrp::Json::uint64Value(2099);
        if (i==3) field(field(bad,"year_limit"),"continued").boolean=false;
        if (i==4) erase(bad,"year_limit");
        if (i==5) {auto outcome=finished["outcome"];field(outcome,"kind").str="retired";bad.object.emplace_back("outcome",outcome);}
        if (i==6) field(field(bad,"year_limit"),"turn")=scrp::Json::uint64Value(590);
        if (i==7) {
            field(bad,"units").array.clear();field(bad,"cities").array.clear();
            field(bad,"capital")=scrp::Json::uint64Value(0);
        }
        CHECK(!g.restore(bad,error) && encode(g.snapshot())==encode(finished));
    }
    restore(g,continued);apply(g,{Order::Retire});CHECK(g.outcome()==GameOutcome::Retired);roundTrip(g);
    auto legacy=before;erase(field(legacy,"rules"),"retirement");
    field(legacy,"year")=scrp::Json::uint64Value(2100);restore(g,legacy);
    CHECK(!g.awaitingYearLimitChoice());apply(g,{Order::EndTurn});CHECK(g.year()==2101 && !g.awaitingYearLimitChoice());
    auto wide=before;field(wide,"turn")=scrp::Json::uint64Value(9007199254740993ULL);
    restore(g,wide);apply(g,{Order::EndTurn});CHECK(g.turn()==9007199254740994ULL && g.awaitingYearLimitChoice());roundTrip(g);
    // Government and contact decisions survive a save at the end of the year.
    auto government=intro;erase(government,"expect");
    field(field(government,"setup"),"turn").number=3;
    g.newGame(1);scenario(g,government);apply(g,{Order::Government,0,0,0,"revolution"});apply(g,{Order::EndTurn});
    CHECK(g.governmentChoice() && g.awaitingYearLimitChoice());roundTrip(g);apply(g,keep);
    CHECK(!g.canRetire() && !g.apply({Order::Retire},error));apply(g,{Order::Government,0,0,0,"despotism"});CHECK(g.canRetire());
    auto audience=intro;auto& s=field(audience,"setup");
    s.object.emplace_back("default_terrain",parse(R"("grassland")"));
    field(s,"units")=parse(R"([{"id":1,"type":"militia","x":11,"y":11},{"id":11,"type":"settlers","x":54,"y":24},{"id":12,"type":"armor","owner":2,"home":40,"x":9,"y":10}])");
    field(s,"cities")=parse(R"([{"id":10,"name":"Rome","x":10,"y":10,"population":3,"buildings":["palace"]},{"id":40,"name":"Rival","owner":2,"x":5,"y":5}])");
    g.newGame(1);scenario(g,audience);
    auto peaceful=g.snapshot();field(peaceful,"peace_turns")=scrp::Json::uint64Value(g.turn());restore(g,peaceful);
    apply(g,{Order::EndTurn});CHECK(g.peaceTurns()==g.turn()+1);
    CHECK(g.turnPending() && !g.awaitingYearLimitChoice() && !g.canRetire());roundTrip(g);
    apply(g,{Order::Audience,0,2,0,"decline"});CHECK(!g.turnPending() && g.awaitingYearLimitChoice());
    auto noCities=intro;auto& empty=field(noCities,"setup");field(empty,"cities").array.clear();field(empty,"capital").number=0;
    g.newGame(1);scenario(g,noCities);apply(g,{Order::EndTurn});CHECK(g.defeated() && !g.awaitingYearLimitChoice());
    auto mod=rules.source;auto& policy=field(mod,"retirement");
    field(policy,"base_final_year").number=1701;field(policy,"years_per_difficulty").number=0;
    field(policy,"notice_years").number=0;field(policy,"voluntary").boolean=false;
    Rules changed;CHECK(changed.parse(mod,error));Game custom(changed,limits);
    auto customScene=intro;field(field(customScene,"setup"),"year").number=1700;
    custom.newGame(1);scenario(custom,customScene);CHECK(!custom.canRetire());
    apply(custom,{Order::EndTurn});CHECK(custom.year()==1705 && !custom.awaitingYearLimitChoice());
    field(policy,"year_limit").boolean=false;field(policy,"voluntary").boolean=true;
    CHECK(changed.parse(mod,error));custom=Game(changed,limits);
    field(field(customScene,"setup"),"year").number=1696;custom.newGame(1);scenario(custom,customScene);
    apply(custom,{Order::EndTurn});CHECK(custom.year()==1701 && !custom.awaitingYearLimitChoice() && custom.canRetire());
    field(policy,"years_per_difficulty").number=500;CHECK(!changed.parse(mod,error));
    // The original calendar maps 21 AD to 20 AD. A one-year mod can repeat that date.
    field(policy,"base_final_year").number=20;field(policy,"years_per_difficulty").number=0;
    field(policy,"year_limit").boolean=true;
    field(field(mod,"calendar"),"periods")=parse(R"([{"before_year":1000,"step":1}])");
    CHECK(changed.parse(mod,error));custom=Game(changed,limits);
    field(field(customScene,"setup"),"year").number=19;custom.newGame(1);scenario(custom,customScene);
    apply(custom,{Order::EndTurn});CHECK(custom.awaitingYearLimitChoice());apply(custom,keep);
    apply(custom,{Order::EndTurn});CHECK(custom.year()==20 && !custom.awaitingYearLimitChoice());roundTrip(custom);
    g.newGame(1);CHECK(!g.gameOver() && !g.awaitingYearLimitChoice() && !g.continuedAfterYearLimit());
    std::cout<<"Retirement: 60 native deadline cases, two menu dispatches and saved campaign boundaries passed\n";return 0;
} catch (const std::exception& e) {std::cerr<<"Retirement failure: "<<e.what()<<'\n';return 1;}}
