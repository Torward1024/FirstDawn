#include "game/Game.h"
#include "DevelopmentWorld.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
using K=HistoryKind;
namespace {
#define CHECK(x) do {if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)
J parse(const std::string& s) {J j;CHECK(scrp::Json::parse(s,j));return j;}
J read(const char* path) {std::ifstream f(path);CHECK(f);return parse(std::string(std::istreambuf_iterator<char>(f),{}));}
J& field(J& j,const char* key) {
    for (auto& p:j.object) if (p.first==key) return p.second;
    throw std::runtime_error(key);
}
std::string encode(const J& j) {std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
void scenario(Game& game,const J& script) {std::string error;if (!game.scenario(script,error)) throw std::runtime_error(error);}
void apply(Game& game,const Command& c) {std::string error;if (!game.apply(c,error)) throw std::runtime_error(error);}
size_t count(const Game& game,K kind) {
    return size_t(std::count_if(game.history().events.begin(),game.history().events.end(),[&](const auto& e){return e.kind==kind;}));
}
void nativeMap(Game game,const ReplayStyle& style,const J& fixture) {
    auto scene=parse(R"({"setup":{"default_terrain":"grassland","tiles":[]},"commands":[]})");
    auto& cells=field(field(scene,"setup"),"tiles");
    for (int y=0;y<game.rules().height;++y)
        cells.array.push_back(parse("{\"x\":"+std::to_string(fixture["water_column"].asInt())+",\"y\":"+std::to_string(y)+",\"terrain\":\"ocean\"}"));
    scenario(game,scene);
    ReplayMap map(game,style);
    for (const auto& step:fixture["steps"].array) {
        const auto name=step.at(0).str;
        HistoryEvent e(name=="found" ? K::Found : name=="capture" ? K::Capture : K::Destroy,0);
        e.slot=step.at(1).asInt();e.x=step.at(2).asInt();e.y=step.at(3).asInt();map.apply(e);
        for (size_t i=0;i<fixture["points"].size();++i) {
            const auto& xy=fixture["points"].at(i);
            CHECK(map.pixels().at(size_t(xy.at(1).asInt())*game.rules().width+xy.at(0).asInt())==step.at(4).at(i).asInt());
        }
    }
}
void campaign(Game game,const ReplayStyle& style,const scrp::Localization& locale) {
    scenario(game,read("tests/scenarios/conquest.json"));
    CHECK(game.history().partial && game.history().start==401 && count(game,K::Existing)==7);
    CHECK(count(game,K::Capture)==5 && count(game,K::Elimination)==5);
    apply(game,{Order::Move,6,1,0});
    CHECK(game.conquestChoice() && count(game,K::Capture)==6 && count(game,K::Elimination)==5);
    std::string error;Game loaded=game;CHECK(loaded.restore(game.snapshot(),error));
    apply(game,{Order::Research,0,0,0,"writing"});apply(loaded,{Order::Research,0,0,0,"writing"});
    CHECK(game.gameOver() && count(game,K::Elimination)==6 && encode(game.snapshot())==encode(loaded.snapshot()));
    CHECK(count(game,K::Discovery)==1 && game.technologyOrigin("writing")==0);
    const auto saved=game.snapshot();
    const auto before=encode(saved);
    const auto report=replayReport(game,style,locale);
    CHECK(report.find("*Rome")!=std::string::npos && report.find("*Delhi")!=std::string::npos);
    CHECK(report.find("1851 AD: ROMANS CAPTURE DELHI")!=std::string::npos && report.find("Earlier history")!=std::string::npos);
    CHECK(report.find("Mongol civilization destroyed by Romans")!=std::string::npos);
    CHECK(replayReport(loaded,style,locale)==report && encode(game.snapshot())==before);
    for (const auto key:{"kind","turn","x","slot","nation"}) {
        auto invalid=saved;auto& row=field(field(invalid,"campaign_history"),"events").array[0];
        field(row,key)=parse("null");CHECK(!game.restore(invalid,error));CHECK(encode(game.snapshot())==before);
    }
    auto old=saved;old.object.erase(std::remove_if(old.object.begin(),old.object.end(),[](const auto& p){return p.first=="campaign_history";}),old.object.end());
    auto future=saved;field(field(future,"campaign_history"),"start")=scrp::Json::uint64Value(game.turn()+1);
    CHECK(!game.restore(future,error) && encode(game.snapshot())==before);
    CHECK(loaded.restore(old,error));CHECK(loaded.history().start==loaded.turn() && count(loaded,K::Existing)==7 && count(loaded,K::Capture)==0);
    CHECK(replayReport(loaded,style,locale).find("CAPTURE")==std::string::npos);
}
void fresh(Game game,const ReplayStyle& style,const scrp::Localization& locale) {
    CHECK(game.history().events.empty());
    const auto id=game.units().front().id;
    apply(game,{Order::FoundCity,id,0,0,"New Rome"});
    CHECK(count(game,K::Found)==1 && !game.history().partial);
    const auto& first=game.history().events.front();
    CHECK(first.turn==0 && replayLine(first,style,game,locale)=="4000 BC: ROMANS FOUND THE CITY OF NEW ROME");
    auto saved=game.snapshot();field(saved,"turn")=scrp::Json::uint64Value(49);
    field(field(saved,"cities").array.front(),"shields")=scrp::Json::uint64Value(50);
    std::string error;CHECK(game.restore(saved,error));
    const auto city=game.cities().front().id;
    apply(game,{Order::Production,0,0,0,"militia",city});apply(game,{Order::EndTurn});
    CHECK(count(game,K::Census)==1 && count(game,K::Standings)==1 && count(game,K::FirstUnit)>=1);
    CHECK(replayReport(game,style,locale).find("*** 1: ")!=std::string::npos);
    const auto& events=game.history().events;
    auto census=std::find_if(events.begin(),events.end(),[](const auto& e){return e.kind==K::Census;});
    CHECK(census->turn==50 && census->population==game.population().inhabitants && census->cities==1);
    saved=game.snapshot();CHECK(game.restore(saved,error) && encode(game.snapshot())==encode(saved));
    const auto unitCount=[&](){return std::count_if(game.history().events.begin(),game.history().events.end(),[](const auto& e){return e.kind==K::FirstUnit && e.detail=="militia";});};
    CHECK(unitCount()==1);
    field(field(saved,"cities").array.front(),"shields")=scrp::Json::uint64Value(50);
    CHECK(game.restore(saved,error));apply(game,{Order::EndTurn});CHECK(unitCount()==1);
}
void developments(Game game,const ReplayStyle& style,const scrp::Localization& locale) {
    auto peace=game;scenario(peace,read("tests/scenarios/peace_replay.json"));
    CHECK(count(peace,K::Peace)==1 && count(peace,K::War)==0 && peace.atPeace(0,3));
    scenario(game,parse(R"({"setup":{"default_terrain":"grassland","turn":40,"year":-3200,
        "known_technologies":["masonry","monarchy"],"units":[],
        "cities":[{"id":10,"name":"Roma","x":5,"y":8,"population":2,"production":"pyramids","shields":600}]},"commands":[]})"));
    apply(game,{Order::EndTurn});
    CHECK(count(game,K::Wonder)==1 && game.hasWonder("pyramids"));
    apply(game,{Order::Government,0,0,0,"revolution"});apply(game,{Order::Government,0,0,0,"monarchy"});
    CHECK(count(game,K::Government)==1);
    const auto report=replayReport(game,style,locale);
    CHECK(report.find("BUILD THE PYRAMIDS")!=std::string::npos && report.find("FORM MONARCHY")!=std::string::npos);
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));Game g(rules,limits);g.newGame(1);
    scrp::Localization locale;CHECK(locale.load("data/localization.json",&error));
    const ReplayStyle style(read("assets/data/game.json")["historical_replay"]);
    const auto fixture=read("tests/fixtures/historical_replay.json");
    for (const auto& pair:fixture["calendar"].array) {
        const int year=pair.at(1).asInt();
        CHECK(style.date(uint64_t(pair.at(0).asInt()),locale)==std::to_string(std::abs(year))+(year<0 ? " BC" : " AD"));
    }
    CHECK(style.date(UINT64_MAX,locale)=="18446744073709553065 AD");
    nativeMap(g,style,fixture);campaign(g,style,locale);fresh(g,style,locale);developments(g,style,locale);
    useDevelopmentWorld(rules);Game fixed(rules,limits);fixed.newGame(1);
    scenario(fixed,read("tests/scenarios/peace_replay.json"));
    CHECK(!fixed.participant(3) && count(fixed,K::Peace)==1 && fixed.atPeace(0,3));
    std::cout<<"Historical replay calendar, territory, campaign events, migration and report passed\n";return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
