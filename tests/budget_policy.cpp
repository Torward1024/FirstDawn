#include "game/Game.h"
#include "DevelopmentWorld.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace firstdawn;using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #x);} while(false)
J parsed(const std::string& s) {J v;CHECK(scrp::Json::parse(s,v));return v;}
J& field(J& v,const char* key) {for (auto& p:v.object) if (p.first==key) return p.second;throw std::runtime_error(key);}
std::string encoded(const J& v) {std::string s;CHECK(scrp::Json::stringify(v,s));return s;}
std::array<int,3> rates(const J& v) {return {v.at(0).asInt(),v.at(1).asInt(),v.at(2).asInt()};}
void erase(J& v,const char* key) {v.object.erase(std::remove_if(v.object.begin(),v.object.end(),[&](const auto& p){return p.first==key;}),v.object.end());}
void turn(Game& g) {std::string error;if (!g.apply({Order::EndTurn},error)) throw std::runtime_error(error);++checks;}
void enable(Rules& r) {
    r.financePolicy.initialEnabled=r.financePolicy.rivalRatesEnabled=true;
    auto& p=field(r.source,"finance_policy");field(field(p,"initial"),"enabled").boolean=true;field(field(p,"rival_rates"),"enabled").boolean=true;
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));
        const auto nativeSource=rules.source;
        std::ifstream input("tests/fixtures/budget_policy.json");CHECK(bool(input));
        const auto fixture=parsed(std::string(std::istreambuf_iterator<char>(input),{}));
        for (const auto& row:fixture["initial"].array) for (const bool human:{false,true}) {
            const auto actual=startingFinances(rules,row["difficulty"].asInt(),human,row["civilization"].str);
            const auto& expected=row[human ? "human" : "rival"];
            CHECK(actual.money==uint64_t(expected["money"].asInt()));CHECK(actual.rates==rates(expected["rates"]));
        }
        for (const auto& row:fixture["decisions"].array) {
            auto policy=rules.financePolicy;policy.rivalRatesEnabled=row["enabled"].boolean;
            const auto before=rates(row["rates"]);const int flags=row["flags"].asInt();
            const auto actual=row["human"].boolean ? before : rivalBudgetRates(policy,before,row["turn"].asInt(),row["money"].asInt(),
                row["bias"].asInt(),(flags&2)!=0,(flags&1)!=0,row["robotics"].boolean);
            if (actual!=rates(row["result"])) throw std::runtime_error("Native budget mismatch: "+encoded(row));
            ++checks;
        }
        for (int difficulty=0;difficulty<5;++difficulty) {
            Game world(rules,limits);world.newGame(1,"romans",difficulty);
            CHECK(world.money()==uint64_t(difficulty ? 0 : 50));CHECK((world.tradeRates()==std::array<int,3>{0,5,5}));
            for (const auto& p:world.participants()) if (p.owner) {
                const auto start=startingFinances(rules,difficulty,false,p.civilization);
                CHECK(world.money(p.owner)==start.money && world.tradeRates(p.owner)==start.rates);
            }
            Game restored(rules,limits);CHECK(restored.restore(parsed(encoded(world.snapshot())),error));
            CHECK(encoded(restored.snapshot())==encoded(world.snapshot()));
        }
        useDevelopmentWorld(rules);enable(rules);
        const auto scenario=parsed(R"({"setup":{"default_terrain":"river","explored":true,"money":500,"known_technologies":[],
            "units":[{"id":40,"owner":4,"type":"militia","x":70,"y":40}],
            "foreign_treasuries":[{"owner":1,"money":0},{"owner":2,"money":100}],
            "foreign_economies":[{"owner":1,"government":"despotism","trade_rates":[0,8,2]},
                {"owner":2,"government":"despotism","trade_rates":[4,4,2]},
                {"owner":3,"government":"despotism","trade_rates":[4,4,2]},
                {"owner":4,"government":"despotism","trade_rates":[0,0,10]}],
            "cities":[{"id":10,"x":10,"y":10,"owner":1,"name":"Unrest","population":8,"production":"settlers"},
                {"id":20,"x":40,"y":30,"owner":2,"name":"Calm","population":2,"production":"settlers","buildings":["palace"]},
                {"id":30,"x":60,"y":10,"name":"Home","population":2,"production":"settlers"}]},
            "commands":[{"order":"trade_rates","luxury":0,"tax":10}]})");
        Game game(rules,limits),replay(rules,limits);game.newGame(1,"romans",4);
        CHECK(game.scenario(scenario,error));const auto initial=game.snapshot();
        CHECK(game.cityOutput(10).disorder && !game.cityOutput(20).disorder);turn(game);
        CHECK((game.tradeRates(1)==std::array<int,3>{1,5,4}));
        CHECK((game.tradeRates(2)==std::array<int,3>{3,3,4}));
        CHECK((game.tradeRates(3)==std::array<int,3>{4,4,2})); // No surviving units/cities.
        CHECK((game.tradeRates(4)==std::array<int,3>{0,5,5})); // A civilization without cities still adjusts rates.
        CHECK((game.tradeRates()==std::array<int,3>{0,10,0}));CHECK(game.money(2)==101);
        CHECK(replay.restore(parsed(encoded(game.snapshot())),error));turn(game);turn(replay);
        CHECK(encoded(game.snapshot())==encoded(replay.snapshot()));
        auto robotics=initial;field(robotics,"foreign_knowledge")=parsed(R"([{"owner":1,"known":["robotics"]}])");
        CHECK(game.restore(robotics,error));turn(game);CHECK((game.tradeRates(1)==std::array<int,3>{1,9,0}));

        // A rejected whole turn must roll back new rates as well as income and RNG.
        auto cap=limits;cap.money=0;Game capped(rules,cap);
        auto empty=initial;field(empty,"money")=scrp::Json::uint64Value(0);field(empty,"foreign_treasuries")=parsed("[]");
        CHECK(capped.restore(empty,error));const auto stable=encoded(capped.snapshot());
        CHECK(!capped.apply({Order::EndTurn},error));CHECK(encoded(capped.snapshot())==stable);
        bool failed=false;try {capped.newGame(2,"romans",0);} catch (const std::exception&) {failed=true;}
        CHECK(failed && encoded(capped.snapshot())==stable);

        const auto& p=rules.financePolicy;
        CHECK((rivalBudgetRates(p,{0,5,5},UINT64_MAX,UINT64_MAX,0,false,false,false)==std::array<int,3>{0,5,5}));
        CHECK((rivalBudgetRates(p,{0,5,5},UINT64_MAX-100,UINT64_MAX,0,false,false,false)==std::array<int,3>{0,5,5}));
        CHECK((rivalBudgetRates(p,{0,5,5},UINT64_MAX-101,UINT64_MAX,0,false,false,false)==std::array<int,3>{0,4,6}));
        auto modified=p;modified.luxuryMaximum=10;modified.scienceDivisor=1;modified.wealthScienceBonus=10;
        CHECK((rivalBudgetRates(modified,{9,1,0},0,1000,10,true,false,false)==std::array<int,3>{10,0,0}));

        // Starting money may exceed both DOS and JSON floating-point precision.
        auto config=rules.source;auto& start=field(field(config,"finance_policy"),"initial");
        const uint64_t wealth=(uint64_t(1)<<53)+123;field(start,"human_money_by_difficulty").array[0]=scrp::Json::uint64Value(wealth);
        Rules custom;CHECK(custom.parse(config,error));Game wealthy(custom,limits);wealthy.newGame(1,"romans",0);CHECK(wealthy.money()==wealth);
        Game richReplay(custom,limits);CHECK(richReplay.restore(parsed(encoded(wealthy.snapshot())),error));CHECK(richReplay.money()==wealth);
        config=nativeSource;field(field(field(config,"finance_policy"),"initial"),"rival_money")=scrp::Json::uint64Value(75);
        CHECK(custom.parse(config,error));auto cappedMoney=limits;cappedMoney.money=50;Game rivalCap(custom,cappedMoney);
        rivalCap.newGame(1,"romans",2,{},std::nullopt,1);const auto solo=encoded(rivalCap.snapshot());
        failed=false;try {rivalCap.newGame(1,"romans",2,{},std::nullopt,2);} catch (const std::exception&) {failed=true;}
        CHECK(failed && encoded(rivalCap.snapshot())==solo);
        Game funded(custom,limits);funded.newGame(1,"romans",2,{},std::nullopt,2);
        for (const auto& participant:funded.participants()) if (participant.owner) CHECK(funded.money(participant.owner)==75);
        config=rules.source;field(field(field(config,"finance_policy"),"rival_rates"),"calm_period").number=0;CHECK(!custom.parse(config,error));
        config=rules.source;field(field(field(config,"finance_policy"),"science_bias"),"romans").number=-10;CHECK(!custom.parse(config,error));
        config=rules.source;field(field(field(config,"finance_policy"),"initial"),"human_rates")=parsed("[4,4,4]");CHECK(!custom.parse(config,error));
        config=rules.source;field(field(field(config,"finance_policy"),"rival_rates"),"stop_technology").str="unknown";CHECK(!custom.parse(config,error));
        config=rules.source;erase(config,"finance_policy");CHECK(custom.parse(config,error));
        CHECK(!custom.financePolicy.initialEnabled && !custom.financePolicy.rivalRatesEnabled);
        Game legacy(custom,limits);legacy.newGame(1,"romans",0);CHECK(legacy.money()==0 && legacy.tradeRates()==custom.economy.tradeRates);
        CHECK(legacy.scenario(scenario,error));const auto oldRates=legacy.tradeRates(1);turn(legacy);CHECK(legacy.tradeRates(1)==oldRates);
        auto old=initial;erase(field(old,"rules"),"finance_policy");erase(field(old,"rules"),"rival_research");erase(field(old,"rules"),"building_sale");CHECK(replay.restore(old,error));
        CHECK(encoded(replay.snapshot())==encoded(initial)); // Do not reset saved money or policies to starting values.
        // Version 0.25 mapped names from slot one to personalities from slot zero.
        auto shifted=initial;auto& oldPolicy=field(field(shifted,"rules"),"finance_policy");
        field(oldPolicy,"science_bias")=oldPolicy["legacy_science_bias"];erase(oldPolicy,"legacy_science_bias");
        erase(field(shifted,"rules"),"rival_research");erase(field(shifted,"rules"),"building_sale");erase(shifted,"foreign_research");
        CHECK(replay.restore(shifted,error));CHECK(encoded(replay.snapshot())==encoded(initial));
        auto& customPolicy=field(field(shifted,"rules"),"finance_policy");field(field(customPolicy,"science_bias"),"romans").number=7;
        CHECK(!replay.restore(shifted,error));CHECK(encoded(replay.snapshot())==encoded(initial));
        std::cout<<"Budget policy: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
