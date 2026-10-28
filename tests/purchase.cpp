#include "game/Game.h"
#include "DevelopmentWorld.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #x);} while(false)
J parsed(const std::string& s) {J v;CHECK(scrp::Json::parse(s,v));return v;}
J& field(J& v,const char* key) {for (auto& p:v.object) if (p.first==key) return p.second;throw std::runtime_error(key);}
std::string encoded(const J& v) {std::string s;CHECK(scrp::Json::stringify(v,s));return s;}
void erase(J& v,const char* key) {v.object.erase(std::remove_if(v.object.begin(),v.object.end(),[&](const auto& p){return p.first==key;}),v.object.end());}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));useDevelopmentWorld(rules);
        const auto base=parsed(R"({"setup":{"default_terrain":"grassland","explored":true,"units":[],"money":1000,
            "known_technologies":["pottery","ceremonial_burial","masonry"],
            "foreign_treasuries":[{"owner":1,"money":456}],
            "cities":[{"id":10,"x":10,"y":10,"name":"Home","population":2,"production":"militia"},
                {"id":20,"x":40,"y":30,"owner":1,"name":"Foreign","population":2,"production":"militia"}]},
            "commands":[{"order":"trade_rates","luxury":0,"tax":10}]})");
        Game game(rules,limits),replay(rules,limits);game.newGame(1,"romans",4);
        CHECK(game.scenario(base,error));const auto initial=game.snapshot();
        std::ifstream input("tests/fixtures/purchase.json");CHECK(bool(input));
        const auto fixtures=parsed(std::string(std::istreambuf_iterator<char>(input),{}));
        for (const auto& row:fixtures.array) {
            const auto& id=row["product"].str;
            const auto cost=productionPurchaseCost(rules,id,uint64_t(row["shields"].asInt()));
            if (cost!=uint64_t(row["price"].asInt())) throw std::runtime_error("Native purchase mismatch: "+encoded(row));
            ++checks;
            if (id!="militia" && id!="granary" && id!="pyramids") continue;
            auto state=initial;auto& city=field(state,"cities").array[0];
            field(city,"production").str=id;field(city,"shields")=row["shields"];
            field(city,"population")=scrp::Json::uint64Value(row["disorder"].boolean ? 8 : 1);
            field(state,"money")=row["money"];CHECK(game.restore(state,error));
            CHECK(game.cityOutput(10).disorder==row["disorder"].boolean);
            const auto quote=game.purchaseQuote(10);CHECK(quote.priced && quote.cost==cost);
            CHECK(quote.allowed()==row["offered"].boolean);
            const auto stable=encoded(game.snapshot());
            if (row["accept"].boolean) CHECK(game.apply({Order::BuyProduction,0,0,0,{},10},error)==quote.allowed());
            if (!row["accept"].boolean || !quote.allowed()) CHECK(stable==encoded(game.snapshot()));
            CHECK(game.money()==uint64_t(row["result_money"].asInt()));
            CHECK(game.cities()[0].shields==uint64_t(row["result_shields"].asInt()));
            CHECK(game.units().empty() && game.cities()[0].buildings.empty());
            CHECK(game.money(1)==456 && game.cities()[1].shields==0);
        }
        CHECK(game.restore(initial,error));const auto stable=encoded(game.snapshot());
        for (const auto id:{EntityId(0),EntityId(20),EntityId(999)}) {
            CHECK(!game.apply({Order::BuyProduction,0,0,0,{},id},error));CHECK(stable==encoded(game.snapshot()));
        }
        // Buying fills the stock, does not create a unit, and persists exactly.
        CHECK(game.scenario(parsed(R"({"commands":[{"order":"buy_production","city":10}],"expect":{"money":950}})"),error));
        CHECK(game.units().empty() && game.cities()[0].shields==10);
        CHECK(game.apply({Order::BuyProduction,0,0,0,{},10},error));CHECK(game.money()==950);
        CHECK(replay.restore(parsed(encoded(game.snapshot())),error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(replay.apply({Order::EndTurn},error));
        CHECK(encoded(game.snapshot())==encoded(replay.snapshot()));CHECK(game.units().size()==1);

        // Funded buildings and units complete during disorder; no new shields accrue.
        for (const auto& id:{std::string("granary"),std::string("militia")}) {
            auto state=initial;auto& city=field(state,"cities").array[0];
            field(city,"population")=scrp::Json::uint64Value(8);field(city,"production").str=id;
            field(city,"shields")=scrp::Json::uint64Value(id=="militia" ? 10 : 0);
            CHECK(game.restore(state,error));CHECK(game.cityOutput(10).disorder);
            if (id=="granary") CHECK(game.apply({Order::BuyProduction,0,0,0,{},10},error));
            CHECK(game.apply({Order::EndTurn},error));
            CHECK(id=="granary" ? game.cities()[0].buildings.count(id)==1 : game.units().size()==1);
        }
        auto state=initial;field(field(state,"cities").array[0],"population")=scrp::Json::uint64Value(8);
        CHECK(game.restore(state,error));CHECK(game.apply({Order::EndTurn},error));CHECK(game.cities()[0].shields==0);

        // Population/unit caps defer completion, not payment. The purchased stock survives.
        auto capped=limits;capped.units=0;Game limited(rules,capped);CHECK(limited.restore(initial,error));
        CHECK(limited.apply({Order::BuyProduction,0,0,0,{},10},error));CHECK(limited.apply({Order::EndTurn},error));
        CHECK(limited.units().empty() && limited.cities()[0].shields==10);
        state=initial;auto& city=field(state,"cities").array[0];field(city,"population")=scrp::Json::uint64Value(1);field(city,"production").str="settlers";
        CHECK(game.restore(state,error));CHECK(game.apply({Order::BuyProduction,0,0,0,{},10},error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.units().empty() && game.cities()[0].shields==40);

        // No DOS money/remaining-shield ceiling, and no overflow from an intermediate square.
        auto config=rules.source;field(field(config,"units").array[size_t(rules.unit("militia"))],"shield_cost")=scrp::Json::uint64Value(10000);
        Rules extended;CHECK(extended.parse(config,error));
        CHECK(productionPurchaseCost(extended,"militia",1)==5018998);
        extended.units[size_t(extended.unit("militia"))].cost=10000000000ull;
        CHECK(productionPurchaseCost(extended,"militia",0)==10000000040000000000ull);
        auto wealthy=initial;const auto wealth=(uint64_t(1)<<53)+123;
        field(wealthy,"money")=scrp::Json::uint64Value(wealth);CHECK(game.restore(wealthy,error));
        CHECK(game.apply({Order::BuyProduction,0,0,0,{},10},error));CHECK(game.money()==wealth-50);
        CHECK(replay.restore(parsed(encoded(game.snapshot())),error));CHECK(replay.money()==wealth-50);
        field(field(config,"units").array[size_t(rules.unit("militia"))],"shield_cost")=scrp::Json::uint64Value(UINT64_MAX);
        CHECK(extended.parse(config,error));Game overflow(extended,limits);overflow.newGame(1,"romans",4);CHECK(overflow.scenario(base,error));
        const auto before=encoded(overflow.snapshot());CHECK(!overflow.apply({Order::BuyProduction,0,0,0,{},10},error));
        CHECK(error=="notice.economy_overflow" && before==encoded(overflow.snapshot()));
        config=rules.source;field(field(config,"production_purchase"),"unit_divisor").number=0;CHECK(!extended.parse(config,error));
        config=rules.source;auto& prices=field(config,"production_purchase");
        field(prices,"unit_linear").number=3;field(prices,"unit_divisor").number=10;
        field(prices,"empty_multiplier").number=3;field(prices,"building_multiplier").number=7;
        field(prices,"block_units_in_disorder").boolean=false;CHECK(extended.parse(config,error));
        CHECK(productionPurchaseCost(extended,"militia",0)==120);
        CHECK(productionPurchaseCost(extended,"temple",0)==840);
        Game modded(extended,limits);modded.newGame(1,"romans",4);
        auto unrest=base;field(field(field(unrest,"setup"),"cities").array[0],"population")=scrp::Json::uint64Value(8);
        CHECK(modded.scenario(unrest,error));CHECK(modded.cityOutput(10).disorder);
        CHECK(modded.apply({Order::BuyProduction,0,0,0,{},10},error));CHECK(modded.money()==880);
        config=rules.source;field(field(config,"production_purchase"),"enabled").boolean=false;CHECK(extended.parse(config,error));
        Game disabled(extended,limits);disabled.newGame(1,"romans",4);CHECK(disabled.scenario(base,error));
        CHECK(!disabled.apply({Order::BuyProduction,0,0,0,{},10},error));CHECK(error=="notice.purchase_disabled");
        config=rules.source;erase(config,"production_purchase");CHECK(extended.parse(config,error));CHECK(!extended.purchase.enabled);
        auto old=initial;erase(field(old,"rules"),"production_purchase");erase(field(old,"rules"),"finance_policy");erase(field(old,"rules"),"rival_research");erase(field(old,"rules"),"building_sale");CHECK(replay.restore(old,error));CHECK(encoded(initial)==encoded(replay.snapshot()));
        std::cout<<"Purchases: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
