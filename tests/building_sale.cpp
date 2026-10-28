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
void erase(J& v,const char* key) {v.object.erase(std::remove_if(v.object.begin(),v.object.end(),[&](const auto& p){return p.first==key;}),v.object.end());}
void turn(Game& g) {std::string error;if (!g.apply({Order::EndTurn},error)) throw std::runtime_error(error);++checks;}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));useDevelopmentWorld(rules);
        const auto setup=parsed(R"({"setup":{"default_terrain":"river","explored":true,"units":[],"money":1000,"known_technologies":["masonry","writing"],
            "cities":[{"id":10,"x":10,"y":10,"name":"Home","population":2,"production":"settlers","buildings":["palace","library","temple","city_walls"]},
            {"id":20,"x":15,"y":10,"name":"Other","population":2,"production":"settlers","buildings":["temple"]},
            {"id":30,"x":40,"y":30,"owner":1,"name":"Foreign","production":"settlers","buildings":["temple"]}],"capital":10},"commands":[]})");
        Game game(rules,limits),replay(rules,limits);game.newGame(1,"romans",4);CHECK(game.scenario(setup,error));const auto initial=game.snapshot();
        std::ifstream input("tests/fixtures/building_sale.json");CHECK(bool(input));const auto fixtures=parsed(std::string(std::istreambuf_iterator<char>(input),{}));
        for (const auto& row:fixtures.array) {
            const auto& id=row["building"].str;auto saved=initial;auto& city=field(saved,"cities").array[0];
            field(city,"buildings")=parsed("[]");if (row["present"].boolean) field(city,"buildings").array.push_back(parsed("\""+id+"\""));
            field(city,"walls").boolean=id=="city_walls" && row["present"].boolean;
            field(saved,"capital")=scrp::Json::uint64Value(id=="palace" && row["present"].boolean ? 10 : 0);
            field(saved,"money")=row["money"];field(city,"population")=scrp::Json::uint64Value(row["disorder"].boolean ? 8 : 1);
            field(city,"sold_turn")=scrp::Json::uint64Value(row["already"].boolean ? 0 : UINT64_MAX);field(city,"has_sold_building").boolean=row["already"].boolean;
            CHECK(game.restore(saved,error));
            const auto quote=game.saleQuote(10,id);CHECK(quote.allowed()==row["offered"].boolean);
            if (quote.allowed()) CHECK(quote.proceeds==uint64_t(row["price"].asInt()));
            if (row["accept"].boolean) CHECK(game.apply({Order::SellBuilding,0,0,0,id,10},error)==quote.allowed());
            CHECK(game.money()==uint64_t(row["result_money"].asInt()));
            CHECK(bool(game.cities()[0].buildings.count(id))==row["result_present"].boolean);
            CHECK(game.cities()[0].hasSoldBuilding==row["result_sold"].boolean);
            CHECK(game.cities()[1].buildings.count("temple") && game.cities()[2].buildings.count("temple"));
        }
        CHECK(game.restore(initial,error));const auto stable=encoded(game.snapshot());
        for (const auto city:{EntityId(0),EntityId(30),EntityId(999)}) {
            CHECK(!game.apply({Order::SellBuilding,0,0,0,"temple",city},error));CHECK(encoded(game.snapshot())==stable);
        }
        for (const auto* id:{"unknown","militia","granary","ss_component"}) {
            CHECK(!game.apply({Order::SellBuilding,0,0,0,id,10},error));CHECK(encoded(game.snapshot())==stable);
        }
        auto wonder=initial;field(field(wonder,"cities").array[0],"buildings").array.push_back(parsed("\"pyramids\""));
        CHECK(game.restore(wonder,error));const auto protectedState=encoded(game.snapshot());
        CHECK(!game.apply({Order::SellBuilding,0,0,0,"pyramids",10},error));CHECK(error=="notice.sale_protected" && encoded(game.snapshot())==protectedState);

        CHECK(game.restore(initial,error));const auto before=game.cityOutput(10);const auto upkeep=game.budget().upkeep;
        CHECK(game.apply({Order::SellBuilding,0,0,0,"library",10},error));CHECK(game.money()==1080 && game.budget().upkeep+1==upkeep);
        CHECK(game.cityOutput(10).science<before.science && game.cities()[0].production=="settlers");
        CHECK(!game.apply({Order::SellBuilding,0,0,0,"temple",10},error));CHECK(error=="notice.sale_used");
        CHECK(game.apply({Order::SellBuilding,0,0,0,"temple",20},error));CHECK(game.money()==1120);
        CHECK(replay.restore(parsed(encoded(game.snapshot())),error));CHECK(!replay.saleQuote(10,"city_walls").allowed());
        turn(game);turn(replay);CHECK(encoded(game.snapshot())==encoded(replay.snapshot()));
        CHECK(game.apply({Order::SellBuilding,0,0,0,"city_walls",10},error));CHECK(!game.cities()[0].walls);
        turn(game);CHECK(game.apply({Order::SellBuilding,0,0,0,"palace",10},error));CHECK(game.snapshot()["capital"].asInt()==0);
        CHECK(replay.restore(game.snapshot(),error));CHECK(game.canProduce(10,"palace"));

        // The last representable turn still records its sale, rather than looking unsold.
        auto maximum=initial;field(maximum,"turn")=scrp::Json::uint64Value(UINT64_MAX);
        CHECK(game.restore(maximum,error));CHECK(game.apply({Order::SellBuilding,0,0,0,"temple",10},error));
        CHECK(!game.saleQuote(10,"library").allowed());CHECK(replay.restore(game.snapshot(),error));CHECK(!replay.saleQuote(10,"library").allowed());
        auto legacy=game.snapshot();field(legacy,"turn")=scrp::Json::uint64Value(1);auto& city=field(legacy,"cities").array[0];
        field(city,"sold_turn")=scrp::Json::uint64Value(1);erase(city,"has_sold_building");
        CHECK(replay.restore(legacy,error));CHECK(!replay.saleQuote(10,"library").allowed());
        auto old=initial;erase(field(old,"rules"),"building_sale");for (auto& c:field(old,"cities").array) erase(c,"has_sold_building");
        CHECK(replay.restore(old,error));CHECK(encoded(replay.snapshot())==encoded(initial));
        const auto restored=encoded(replay.snapshot());
        for (int invalid=0;invalid<3;++invalid) {
            auto broken=initial;auto& savedCity=field(broken,"cities").array[0];
            if (!invalid) field(savedCity,"has_sold_building")=parsed("\"true\"");
            else {
                field(savedCity,"sold_turn")=scrp::Json::uint64Value(1);
                field(savedCity,"has_sold_building").boolean=invalid==1;
            }
            CHECK(!replay.restore(broken,error));CHECK(encoded(replay.snapshot())==restored);
        }

        auto wide=initial;field(wide,"money")=scrp::Json::uint64Value(9007199254740993ULL);
        CHECK(game.restore(wide,error));CHECK(game.apply({Order::SellBuilding,0,0,0,"library",10},error));CHECK(game.money()==9007199254741073ULL);
        CHECK(replay.restore(parsed(encoded(game.snapshot())),error));CHECK(replay.money()==game.money());
        field(wide,"money")=scrp::Json::uint64Value(UINT64_MAX-79);CHECK(game.restore(wide,error));const auto overflow=encoded(game.snapshot());
        CHECK(!game.apply({Order::SellBuilding,0,0,0,"library",10},error));CHECK(error=="notice.sale_overflow" && encoded(game.snapshot())==overflow);
        auto caps=limits;caps.money=1079;Game capped(rules,caps);CHECK(capped.restore(initial,error));
        CHECK(!capped.apply({Order::SellBuilding,0,0,0,"library",10},error));CHECK(error=="notice.money_limit" && encoded(capped.snapshot())==encoded(initial));

        // Optional policy and modded prices/rate limits remain separate from upkeep liquidation.
        auto source=rules.source;field(field(source,"building_sale"),"once_per_city_per_turn").boolean=false;
        field(field(source,"building_sale"),"refund_percent").number=50;Rules mod;CHECK(mod.parse(source,error));
        Game modified(mod,limits);modified.newGame(1,"romans",4);CHECK(modified.scenario(setup,error));
        CHECK(modified.apply({Order::SellBuilding,0,0,0,"library",10},error));CHECK(modified.money()==1040);
        CHECK(modified.apply({Order::SellBuilding,0,0,0,"temple",10},error));CHECK(modified.money()==1060);
        mod.buildings[size_t(mod.building("library"))].cost=UINT64_MAX;mod.buildingSale.refundPercent=100;
        CHECK(buildingSaleValue(mod,"library")==UINT64_MAX);
        source=rules.source;field(field(source,"building_sale"),"refund_percent").number=-1;CHECK(!mod.parse(source,error));
        source=rules.source;field(field(source,"building_sale"),"categories")=parsed("[\"unknown\"]");CHECK(!mod.parse(source,error));
        source=rules.source;erase(source,"building_sale");CHECK(mod.parse(source,error));
        Game disabled(mod,limits);disabled.newGame(1,"romans",4);CHECK(disabled.scenario(setup,error));CHECK(!disabled.saleQuote(10,"library").allowed());
        std::cout<<"Building sales: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
