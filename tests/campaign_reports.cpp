#include "game/ReportLayout.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
namespace {
using J=scrp::JsonValue;
#define CHECK(x) do {if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)
J read(const char* path) {
    std::ifstream f(path);J node;
    CHECK(f && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),node));return node;
}
J& field(J& node,const char* key) {
    for (auto& p:node.object) if (p.first==key) return p.second;
    throw std::runtime_error(key);
}
void erase(J& node,const char* key) {
    node.object.erase(std::remove_if(node.object.begin(),node.object.end(),[&](const auto& p){return p.first==key;}),node.object.end());
}
void mix(uint32_t& hash,std::initializer_list<int> values) {
    for (int v:values) hash=(hash^uint32_t(v))*16777619u;
}
void graphCases(const PowerStandingRules& policy,const J& fixture) {
    for (const auto& r:fixture["writes"].array) {
        PowerHistory h;
        recordPowerSample(h,policy,r.at(0).asInt(),{42,uint64_t(r.at(1).asInt()),0,0,0,0,0});
        if (r.at(2).asInt()<0) {CHECK(h.empty());continue;}
        CHECK(h.size()==1 && h.begin()->first==unsigned(r.at(2).asInt()));
        for (size_t slot=0;slot<7;++slot) CHECK(h.begin()->second.at(slot)==r.at(3).at(slot).asInt());
    }
    for (const auto& r:fixture["graphs"].array) {
        PowerHistory h;std::vector<bool> visible;
        const int seed=r.at(3).asInt();
        for (int slot=1;slot<=7;++slot) visible.push_back(slot<=r.at(1).asInt() || (r.at(2).asInt()&(1<<slot)));
        for (unsigned i=0;i<150;++i) for (int slot=1;slot<=7;++slot)
            h[i].push_back(uint8_t((i+3)*(slot+2)*(1+seed)%(seed ? 256 : 40)));
        const auto plot=powerPlot(policy,r.at(0).asInt(),h,visible);
        CHECK(plot.maximum==r.at(4).asInt() && plot.lines.size()==size_t(r.at(5).asInt()));
        uint32_t hash=2166136261u;
        for (const auto& l:plot.lines) mix(hash,{l.slot,l.x1,l.y1,l.x2,l.y2});
        CHECK(hash==uint32_t(r.at(6).number));
        CHECK(plot.ticks.size()==r.at(7).size());
        size_t labels=0;
        for (size_t i=0;i<plot.ticks.size();++i) {
            CHECK(plot.ticks[i].x==r.at(7).at(i).asInt());
            if (plot.ticks[i].label) CHECK(plot.ticks[i].x-4==r.at(8).at(labels++).asInt());
        }
        CHECK(labels==r.at(8).size());
    }
    auto custom=policy;custom.turnsPerSample=2;custom.graphSamples=400;custom.graphDivisor=4;
    PowerHistory h;recordPowerSample(h,custom,650,{44});recordPowerSample(h,custom,651,{56});
    CHECK(h.size()==1 && h.at(325).at(0)==14 && powerPlot(custom,651,h,{true}).lines.empty());
    recordPowerSample(h,custom,654,{UINT64_MAX});
    const auto plot=powerPlot(custom,656,h,{true});
    CHECK(plot.lines.size()==2 && plot.maximum==255);
    for (const auto& l:plot.lines) CHECK(l.x1==l.x2 && l.y1==l.y2);
    for (const auto& r:fixture["rasters"].array) {
        std::vector<std::pair<int,int>> pixels;
        plotGraphPixels({1,r.at(0).asInt(),r.at(1).asInt(),r.at(2).asInt(),r.at(3).asInt()},
            [&](int x,int y){pixels.emplace_back(y,x);});
        std::sort(pixels.begin(),pixels.end());uint32_t hash=2166136261u;
        for (const auto& [y,x]:pixels) mix(hash,{x,y});
        CHECK(hash==uint32_t(r.at(4).number));
    }
}
void scoreCases(const CivilizationScoreRules& rules,const J& fixture) {
    for (const auto& test:fixture["scores"].array) {
        ScoreDetails details;CivilizationScore score;
        for (const auto& row:test["cities"].array) {
            ScoreCity city{details.cities.size(),{},{}};const auto& roles=row.at(3);
            for (size_t i=0;i<3;++i) city.groups[i]=row.at(i).asInt();
            city.groups[3]=roles.size();
            for (size_t i=0;i<roles.size();++i) city.roles[i]=Specialist(roles.at(i).asInt());
            score.citizens+=2*city.groups[0]+city.groups[1]+city.groups[3];details.cities.push_back(std::move(city));
        }
        for (const auto& wonder:test["wonders"].array) details.wonders.push_back(wonder.asInt());
        score.wonders=details.wonders.size();
        if (test["bonuses"].asBool()) {score.peaceTurns=34;score.pollution=1;score.future=2;}
        if (test["ship"].asBool()) {score.shipPopulation=2;score.shipSuccess=75;}
        const auto layout=scoreLayout(details,test["ship"].asBool(),test["bonuses"].asBool());
        CHECK(score.total(rules)==uint64_t(test["total"].asInt()));
        const auto& positions=test["positions"];
        CHECK(!layout.moreCitizens && !layout.moreWonders && layout.portraits.size()==size_t(test["portraits"].asInt()));
        CHECK(layout.achievementsY==positions["achievements"].asInt() && layout.totalY==positions["total"].asInt());
        CHECK(layout.shipY==positions["ship"].asInt() && layout.bonusesY==positions["bonuses"].asInt());
        uint32_t hash=2166136261u;
        for (const auto& c:layout.portraits) mix(hash,{c.sprite,c.x,c.y});
        CHECK(hash==uint32_t(test["digest"].number));
        CHECK(layout.wonders.size()==test["icons"].size());
        for (size_t i=0;i<layout.wonders.size();++i) {
            const auto& a=layout.wonders[i];const auto& b=test["icons"].at(i);
            CHECK(a.building==size_t(b.at(0).asInt()) && a.x==b.at(1).asInt() && a.y==b.at(2).asInt());
        }
    }
    ScoreDetails crowded;crowded.cities.push_back({1,{100,80,0,0},{}});crowded.wonders.resize(20);
    const auto full=scoreLayout(crowded,false,true);
    CHECK(full.portraits.size()==180 && full.wonders.size()==20 && !full.moreCitizens && !full.moreWonders);
    CHECK(full.achievementsY==84 && !full.bonusesY && full.totalY==184);
    ScoreDetails large;large.cities.push_back({1,{0,0,0,UINT64_MAX},{}});
    const auto clipped=scoreLayout(large,true,true);
    CHECK(clipped.moreCitizens && clipped.totalY<186 && clipped.portraits.size()<7000);
}
void campaign(const Rules& rules,const Limits& limits) {
    std::string error;
    Game g(rules,limits);g.newGame(1,"romans",0,"",std::nullopt,1);
    for (int i=0;i<5;++i) CHECK(g.apply({Order::EndTurn},error));
    CHECK(g.turn()==5 && g.powerHistory().size()==2);
    auto saved=g.snapshot();Game loaded(rules,limits);
    CHECK(loaded.restore(saved,error) && loaded.powerHistory()==g.powerHistory());
    for (int i=0;i<4;++i) {CHECK(g.apply({Order::EndTurn},error));CHECK(loaded.apply({Order::EndTurn},error));}
    CHECK(g.powerHistory()==loaded.powerHistory());
    for (const char* bad:{"[[3,1,0,0,0,0,0,0]]","[[0,256,0,0,0,0,0,0]]","[[0,0]]",
                          "[[0,1,2,3,4,5,6,7],[0,1,2,3,4,5,6,7]]"}) {
        auto invalid=saved;CHECK(scrp::Json::parse(bad,field(invalid,"power_history")));
        CHECK(!loaded.restore(invalid,error) && loaded.powerHistory()==g.powerHistory());
    }
    erase(saved,"power_history");erase(field(field(saved,"rules"),"power_standings"),"graph");
    CHECK(loaded.restore(saved,error) && loaded.powerHistory().empty());
    CHECK(loaded.apply({Order::EndTurn},error) && loaded.powerHistory().begin()->first==1);
    auto scene=read("tests/scenarios/civilization_score.json");g.newGame(1);CHECK(g.scenario(scene,error));
    const auto before=g.tradeRates();
    ScoreDetails details;const auto score=g.calculateScore(&details);
    CHECK(score.total(rules.civilizationScore)==147 && g.finalScore()==147 && details.cities.size()==1);
    CHECK(details.wonders.size()==2 && rules.buildings.at(details.wonders.front()).id=="pyramids");
    const auto layout=scoreLayout(details,false,true);
    CHECK(layout.totalY==80 && layout.portraits.size()==6 && g.tradeRates()==before);
}
}

int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    const auto fixture=read("tests/fixtures/campaign_reports.json");
    graphCases(rules.powerStandings,fixture);scoreCases(rules.civilizationScore,fixture);campaign(rules,limits);
    std::cout<<"Campaign power and score comparisons passed\n";return 0;
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
