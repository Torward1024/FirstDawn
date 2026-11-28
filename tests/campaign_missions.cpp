#include "SeaWorld.h"

using namespace fleettest;
namespace {
void accepted(Game& game,const Command& order,const std::string& expected) {
    std::string message;
    if (!game.apply(order,message) || message!=expected)
        throw std::runtime_error("Expected "+expected+", got "+message);
}
void refused(Game& game,const Command& order,const std::string& expected) {
    auto previous=encode(game.snapshot());std::string message;
    CHECK(!game.apply(order,message) && message==expected);
    CHECK(encode(game.snapshot())==previous);
}
void persisted(const Game& game) {
    auto copy=game;std::string error;
    const auto saved=game.snapshot();
    if (!copy.restore(saved,error)) throw std::runtime_error(error);
    CHECK(encode(copy.snapshot())==encode(saved));
}
void orders(const Rules& rules,const Limits& limits) {
    const auto board=json(R"({"setup":{"default_terrain":"grassland","explored":true,"units":[
        {"id":1,"type":"phalanx","x":2,"y":8},{"id":2,"type":"phalanx","x":79,"y":10},
        {"id":3,"type":"militia","owner":2,"x":0,"y":9},{"id":4,"type":"diplomat","x":79,"y":10}],
        "cities":[{"id":20,"name":"Home","x":2,"y":8,"production":"militia","shields":7}]},"commands":[]})");
    auto isolated=rules;
    isolated.diplomacy.enabled=false;field(field(isolated.source,"diplomacy"),"enabled").boolean=false;
    auto game=start(isolated,limits,board,true);
    const int movement=game.unit(1)->moves;
    accepted(game,{Order::HomeCity,1},"notice.home_changed");
    CHECK(game.unit(1)->home==20 && game.unit(1)->moves==movement);
    refused(game,{Order::HomeCity,2},"notice.home_city_required");
    std::string notice;
    CHECK(!game.apply({Order::Move,2,1,0},notice) && notice=="notice.zone_of_control");
    CHECK(game.unit(2)->x==79 && game.unit(2)->moves==3 && game.unit(3)->seenBy.count(0));
    accepted(game,{Order::Move,4,1,0},"terrain.grassland");
    accepted(game,{Order::Move,2,1,0},"terrain.grassland"); // Friendly stack in a controlled square.
    accepted(game,{Order::Disband,1},"notice.unit_disbanded");
    CHECK(!game.unit(1) && game.cityAt(2,8)->shields==7);
    persisted(game);
}
void missions(const Rules& rules,const Limits& limits) {
    auto board=json(R"({"setup":{"default_terrain":"grassland","explored":true,"money":1000,
        "known_technologies":[],"foreign_knowledge":[{"owner":2,"known":["alphabet"]}],
        "foreign_treasuries":[{"owner":2,"money":186}],"cities":[
        {"id":20,"name":"Home","x":5,"y":5,"production":"militia"},
        {"id":21,"name":"Partner","owner":2,"x":15,"y":5,"production":"militia","shields":12}],
        "units":[{"id":1,"type":"caravan","x":14,"y":5,"home":20},
        {"id":2,"type":"caravan","x":14,"y":5,"home":20},
        {"id":3,"type":"diplomat","x":14,"y":5},{"id":4,"type":"diplomat","x":14,"y":5},
        {"id":5,"type":"diplomat","x":14,"y":5},{"id":6,"type":"diplomat","x":14,"y":5},
        {"id":7,"type":"diplomat","x":22,"y":5},{"id":8,"type":"militia","owner":2,"x":23,"y":5},
        {"id":9,"type":"diplomat","x":14,"y":5}]},"commands":[]})");
    auto game=start(rules,limits,board,true);
    accepted(game,{Order::Embassy,3,1,0},"notice.embassy_established");
    CHECK(game.embassies().count(2) && !game.unit(3));
    refused(game,{Order::Embassy,4,1,0},"notice.mission_unavailable");
    accepted(game,{Order::Investigate,4,1,0},"notice.city_investigated");CHECK(!game.unit(4));
    accepted(game,{Order::StealTechnology,5,1,0},"notice.technology_stolen");
    CHECK(game.knows("alphabet") && game.cityAt(15,5)->technologyStolen && !game.unit(5));
    refused(game,{Order::StealTechnology,6,1,0},"notice.mission_unavailable");
    accepted(game,{Order::Sabotage,6,1,0},"notice.sabotaged_production");
    CHECK(game.cityAt(15,5)->shields==0 && !game.unit(6));
    const auto options=game.missionsAt(*game.unit(7),23,5);
    CHECK(options.size()==1 && options[0].enabled && options[0].price==26);
    accepted(game,{Order::Bribe,7,1,0},"notice.unit_bribed");
    CHECK(game.money()==974 && game.unit(7) && !game.unit(8));
    const auto previousGold=game.money(),previousScience=game.research();
    std::string result;
    CHECK(game.apply({Order::Move,1,1,0},result));
    const auto payment=game.money()-previousGold;
    CHECK(game.research()-previousScience==payment && !game.unit(1));
    CHECK(game.cityAt(5,5)->tradeRoutes==std::vector<EntityId>{21} && game.cityAt(15,5)->tradeRoutes.empty());
    CHECK(game.cityOutput(20).routeIncome.size()==1);
    CHECK(game.apply({Order::Trade,2,1,0},result) && !game.unit(2));
    CHECK(game.money()==previousGold+2*payment && game.cityAt(5,5)->tradeRoutes.size()==1);
    persisted(game);
    accepted(game,{Order::Incite,9,1,0},"notice.city_revolted");
    CHECK(!game.unit(9) && !game.cityAt(15,5)->owner && game.cityAt(15,5)->population==1);
    persisted(game);
    auto& setup=field(board,"setup");
    field(setup,"known_technologies")=json(R"(["masonry"])");
    auto& dest=field(setup,"cities").array[1];field(dest,"owner")=number(0);
    field(dest,"production")=json(R"("pyramids")");
    auto wonder=start(rules,limits,board,true);
    accepted(wonder,{Order::HelpWonder,1,1,0},"notice.wonder_helped");
    CHECK(wonder.cityAt(15,5)->shields==62 && !wonder.unit(1));
}
void climate(const Rules& rules,const Limits& limits) {
    auto board=json(R"({"setup":{"default_terrain":"grassland","explored":true,"tiles":[],
        "units":[{"id":1,"type":"settlers","x":4,"y":4}],
        "cities":[{"id":20,"name":"Test","x":5,"y":6,"production":"militia"}]},"commands":[]})");
    auto& tiles=field(field(board,"setup"),"tiles").array;
    for (int i=0;i<12;++i) {
        auto tile=json(R"({"y":15,"terrain":"plains","pollution":true})");
        field(tile,"x")=number(i);tiles.push_back(tile);
    }
    for (int y=7;y<=9;++y) for (int x=7;x<=9;++x) {
        auto t=json(R"({"terrain":"ocean"})");
        if (x==8 && y==8) {field(t,"terrain")=json(R"("forest")");field(t,"road")=json("true");}
        field(t,"x")=number(x);field(t,"y")=number(y);tiles.push_back(t);
    }
    auto game=start(rules,limits,board,true);
    auto state=game.snapshot();field(state,"climate_pressure")=number(16);
    std::string error;CHECK(game.restore(state,error));advance(game);
    CHECK(game.tile(8,8)->terrain==rules.terrain("jungle") && game.tile(8,8)->road);
    CHECK(game.tile(16,16)->terrain==rules.terrain("plains"));
    uint64_t warmings=0;CHECK(scrp::Json::readUInt64(game.snapshot()["warming_events"],warmings) && warmings==1);
    CHECK(std::any_of(game.turnEvents().begin(),game.turnEvents().end(),[](const TurnEvent& e){return e.key=="world.global_warming";}));
    persisted(game);
    auto missileBoard=json(R"({"setup":{"default_terrain":"grassland","explored":true,"random_state":1,
        "cities":[{"id":20,"name":"Protected","owner":2,"x":0,"y":10,"population":5,
        "production":"militia","buildings":["sdi_defense"]}],
        "units":[{"id":1,"type":"nuclear","x":79,"y":10},{"id":2,"type":"militia","owner":2,"x":0,"y":10},
        {"id":3,"type":"militia","x":79,"y":9},{"id":4,"type":"militia","owner":2,"x":1,"y":11}]},"commands":[]})");
    game=start(rules,limits,missileBoard,true);
    accepted(game,{Order::Move,1,1,0},"world.nuclear_strike");
    CHECK(game.unit(2) && !game.unit(1) && !game.unit(3) && !game.unit(4));
    CHECK(game.cityAt(0,10)->population==3 && !game.tile(0,10)->pollution);
    CHECK(game.cityAt(0,10)->buildings.count("sdi_defense"));
    persisted(game);
}
void huts(const Rules& rules,const Limits& limits) {
    auto board=json(R"({"setup":{"default_terrain":"grassland","explored":true,"turn":10,"year":-3800,"money":2,
        "known_technologies":[],"huts":[{"x":16,"y":16}],
        "cities":[{"id":20,"name":"Home","x":7,"y":8,"production":"militia"}],
        "units":[{"id":1,"type":"cavalry","x":15,"y":16,"moves":3}]},"commands":[]})");
    auto& setup=field(board,"setup");
    field(setup,"random_state")=number(5006);
    auto game=start(rules,limits,board,true);
    CHECK(game.hasHut(16,16));persisted(game);
    accepted(game,{Order::Move,1,1,0},"world.hut_gold");
    CHECK(game.money()==52 && !game.hasHut(16,16));persisted(game);
    field(setup,"random_state")=number(2497);
    game=start(rules,limits,board,true);
    accepted(game,{Order::Move,1,1,0},"world.hut_scrolls");
    CHECK(game.knownTechnologies().size()==1 && !game.hasHut(16,16));persisted(game);
    field(setup,"random_state")=number(7514);
    game=start(rules,limits,board,true);
    accepted(game,{Order::Move,1,1,0},"world.hut_raiders");
    CHECK(std::count_if(game.units().begin(),game.units().end(),[&](const Unit& u){return u.owner==game.barbarianOwner();})==3);
    persisted(game);
    field(setup,"random_state")=number(0);
    game=start(rules,limits,board,true);
    auto fertile=game.snapshot();
    field(field(fertile,"replacement_sites"),"cells").array[16u*game.rules().width+16].array[0]=number(6);
    std::string error;CHECK(game.restore(fertile,error));
    accepted(game,{Order::Move,1,1,0},"world.hut_town");
    CHECK(game.pendingTribe()==1 && !game.cityAt(16,16));persisted(game);
    accepted(game,{Order::FoundCity,1,0,0,"New Town"},"notice.city_founded");
    CHECK(game.cityAt(16,16) && game.cityAt(16,16)->owner==0 && game.unit(1) && !game.hasHut(16,16));
    persisted(game);
    field(setup,"random_state")=number(7514);
    field(field(setup,"cities").array[0],"x")=number(18);field(field(setup,"cities").array[0],"y")=number(17);
    game=start(rules,limits,board,true);
    std::string message;CHECK(game.apply({Order::GoTo,1,16,16},message));
    CHECK(game.units().size()==2 && !game.hasHut(16,16) && game.unit(1)->x==16);
    persisted(game);
}
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error) && limits.load(error));
        orders(rules,limits);missions(rules,limits);climate(rules,limits);huts(rules,limits);
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
