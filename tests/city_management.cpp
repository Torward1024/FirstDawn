#include "game/CityLabor.h"
#include "game/CityPanorama.h"
#include "game/Game.h"
#include "scrp/Vfs.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
namespace {
void check(bool ok,const std::string& subject) {
    if (!ok) throw std::runtime_error("City comparison failed: "+subject);
}
J readFixture(const std::string& path) {
    std::ifstream in(path);J value;
    check(in.good() && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(in),{}),value),path);
    return value;
}
J parse(const std::string& text) {
    J value;check(scrp::Json::parse(text,value),"scenario syntax");return value;
}
J& field(J& object,const std::string& key) {
    for (auto& entry:object.object) if (entry.first==key) return entry.second;
    throw std::runtime_error("Missing fixture field: "+key);
}
void industry(const Rules& rules,const Limits& limits) {
    const auto samples=readFixture("tests/fixtures/city_industry.json");
    for (const auto& row:samples.array) {
        const int hoover=row["hoover"].asInt();
        auto setup=parse(R"({"commands":[],"setup":{"units":[],"default_terrain":"ocean","terrain_rectangles":[{"x":2,"y":8,"width":10,"height":5,"terrain":"grassland"},{"x":24,"y":8,"width":3,"height":5,"terrain":"grassland"}],"cities":[{"id":10,"name":"Rome","x":3,"y":10,"production":"militia","buildings":["palace"]},{"id":20,"name":"Veii","x":10,"y":10,"production":"militia","buildings":[]}]}})");
        auto& towns=field(field(setup,"setup"),"cities").array;
        for (int bit=14;bit<=20;++bit) if (row["mask"].asInt()&(1<<bit)) {
            J item;item.type=J::Type::String;item.str=rules.buildings.at(size_t(bit)).id;
            field(towns[0],"buildings").array.push_back(item);
        }
        if (hoover) field(towns[1],"buildings")=parse(R"(["hoover_dam"])");
        if (hoover==2) field(towns[1],"x").number=25;
        Game game(rules,limits);game.newGame(13);std::string error;check(game.scenario(setup,error),error);
        const auto& city=game.cities().front();
        check(std::max(1,game.cityEffect(city,"pollution_divisor"))==row["divisor"].asInt(),"pollution divisor");
        for (size_t i=0;i<row["shields"].size();++i)
            check(game.industrialShields(city,i)==uint64_t(row["shields"].at(i).asInt()),"industrial shields "+std::to_string(row["mask"].asInt()));
    }
}
void buildChoices(const Rules& rules,const Limits& limits) {
    const auto samples=readFixture("tests/fixtures/city_build_choices.json");
    for (const auto& sample:samples.array) {
        auto script=parse(R"({"commands":[],"setup":{"units":[],"default_terrain":"grassland","known_technologies":[],"tiles":[{"x":11,"y":10,"terrain":"grassland"}],"cities":[{"id":10,"name":"Rome","x":10,"y":10,"production":"settlers","buildings":[]},{"id":20,"name":"Veii","x":22,"y":10,"production":"settlers","buildings":[]}]}})");
        auto& setup=field(script,"setup");
        auto id=[](const std::string& key){J item;item.type=J::Type::String;item.str=key;return item;};
        auto& towns=field(setup,"cities").array;
        const int owned=sample["owned"].asInt(),available=sample["available"].asInt();
        for (size_t i=0;i<21;++i) if (owned&(1<<i)) field(towns[0],"buildings").array.push_back(id(rules.buildings[i].id));
        if (sample["hoover"].boolean) field(towns[1],"buildings").array.push_back(id("hoover_dam"));
        if (sample["river"].boolean) field(field(setup,"tiles").array[0],"terrain")=id("river");
        const auto& known=sample["knowledge"].str;
        for (const auto& tech:rules.technologies) if (!tech.repeatable && known!="none" &&
            (known!="skip_base" || (tech.id!="currency" && tech.id!="writing"))) field(setup,"known_technologies").array.push_back(id(tech.id));
        Game game(rules,limits);game.newGame(1);std::string error;check(game.scenario(script,error),error);
        for (size_t i=0;i<21;++i) check(game.canProduce(10,rules.buildings[i].id)==bool(available&(1<<i)),
            rules.buildings[i].id+" availability, owned "+std::to_string(owned)+", knowledge "+known);
    }
}
void answerResearch(Game& game) {
    std::string error;
    while (game.researchPhasePaused()) {
        const auto offers=game.researchChoices();check(!offers.empty(),"research interruption offers choices");
        check(game.apply({Order::Research,0,0,0,game.rules().technologies.at(offers.front()).id},error),error);
    }
}
void cityRound(const Rules& rules,const Limits& limits) {
    auto script=readFixture("tests/scenarios/city_round.json");std::string error;
    Game game(rules,limits);game.newGame(13,"romans",1);
    Game replay=game;check(replay.scenario(script,error),error);
    check(game.scenario(script,error,true),error);
    const auto initial=game.cityOutput(10);
    const auto inspected=game.snapshot();
    check(initial.displayRouteIncome.at(0)==(initial.localTrade+64+4)/16,"partner trade from its preceding city phase");
    Game preview(rules,limits);check(preview.restore(inspected,error),error);
    const auto partner=preview.inspectCityOutput(20);
    check(partner.localTrade!=64 && preview.cityOutput(10).displayRouteIncome.at(0)==(initial.localTrade+partner.localTrade+4)/16,"inspecting the partner refreshes its trade record");
    check(!initial.routeIncome.empty() && !initial.displayRouteIncome.empty() && !initial.worked.empty(),"domestic route and labor");
    check(game.apply({Order::EndTurn},error),error);answerResearch(game);
    check(game.cities()[0].buildings.count("granary") && game.needsProductionChoice(10),"completed granary requests a new order");
    check(game.cities()[1].population==1 && !game.cities()[1].foodDeficit,"famine resolves on the city turn");
    check(!game.cities()[0].workers.empty(),"automatic workers retained for the new turn");
    Game restored(rules,limits);check(restored.restore(game.snapshot(),error),error);
    for (Game* g:{&game,&restored}) {
        answerResearch(*g);
        check(g->apply({Order::Production,0,0,0,"militia",10},error),error);
        check(g->apply({Order::AutoProduction,0,0,0,{},10},error),error);
        check(g->apply({Order::EndTurn},error),error);
    }
    std::string a,b;check(scrp::Json::stringify(game.snapshot(),a) && scrp::Json::stringify(restored.snapshot(),b) && a==b,"two city turns across save/load");
}
void support(const Rules& rules,const Limits& limits) {
    const auto fixture=readFixture("tests/fixtures/city_support.json");
    for (const auto& sample:fixture.array) {
        auto script=parse(R"({"commands":[],"setup":{"campaign_turns":true,"default_terrain":"desert","explored":true,"government":"monarchy","capital":10,"units":[],"cities":[{"id":10,"name":"Rome","x":10,"y":10,"population":1,"production":"militia","buildings":["palace"],"labor":{"mode":"manual","tiles":[],"specialists":[]}},{"id":20,"name":"Veii","x":30,"y":10,"population":1,"production":"militia","buildings":[]}]}})");
        auto& units=field(field(script,"setup"),"units").array;
        for (size_t i=0;i<sample["units"].size();++i) {
            const auto& position=sample["units"].at(i);
            auto unit=parse(R"({"id":0,"type":"militia","x":0,"y":0,"home":10})");
            field(unit,"id").number=double(100+i);field(unit,"x")=position.at(0);field(unit,"y")=position.at(1);
            if (position.at(2).asInt()==26) field(unit,"type").str="diplomat";
            if (position.at(3).asInt()) field(unit,"home").number=20;
            units.push_back(unit);
        }
        Game game(rules,limits);game.newGame(13,"romans",1);std::string error;check(game.scenario(script,error),error);
        const auto output=game.cityOutput(10);check(output.support>output.grossShields,"shortage before settlement");
        check(game.apply({Order::EndTurn},error),error);
        size_t lost=0;
        for (const auto& event:game.turnEvents()) if (event.key=="notice.unsupported_unit" && event.focus==std::make_pair(10,10))
            for (const auto& arg:event.arguments) if (arg.first=="unit") {
                check(arg.second==std::to_string(100+sample["removed"].at(lost).asInt()),"original disband order");++lost;
            }
        check(lost==output.support-output.grossShields,"support balance after losses");
        for (size_t i=0;i<sample["units"].size();++i) {
            const auto& unit=sample["units"].at(i);
            if (unit.at(2).asInt()==26 || unit.at(3).asInt())
                check(game.unit(100+i)!=nullptr,"protected unit remains");
        }
    }
}
void spaceProduction(const Rules& rules,const Limits& limits) {
    for (int kind=0;kind<3;++kind) {
        const char* projects[]={"ss_structural","ss_component","ss_module"};
        const int variants[][2]={{0,0},{1,2},{3,5}};
        const std::string project=projects[kind];
        auto script=parse(R"({"commands":[],"setup":{"units":[],"capital":10,"explored":true,"default_terrain":"river","known_technologies":["space_flight","plastics","robotics"],"cities":[{"id":10,"name":"Rome","x":10,"y":10,"production":"militia","population":2,"shields":320,"buildings":["palace"]}]}})");
        Game game(rules,limits);game.newGame(13,"romans",1);std::string error;
        check(game.scenario(script,error),error);
        check(!game.canProduce(10,project),"space part before Apollo");
        auto& town=field(field(script,"setup"),"cities").array.front();
        field(town,"buildings")=parse(R"(["palace","apollo_program"])");field(town,"production").str=project;
        check(game.scenario(script,error),error);check(game.canProduce(10,project),"space part after Apollo");
        check(game.apply({Order::EndTurn},error),error);
        check(game.unfittedParts()[kind]==1 && !game.cities().front().buildings.count(project),"city delivers one part");
        for (int slot=variants[kind][0];slot<=variants[kind][1];++slot) {
            Game resumed(rules,limits);check(resumed.restore(game.snapshot(),error),error);
            check(resumed.apply({Order::ShipPart,0,slot},error) && resumed.spaceship()[slot]==1 && !resumed.unfittedParts()[kind],"fitting after load");
            check(!resumed.apply({Order::ShipPart,0,slot},error),"part fitted twice");
        }
    }
}
std::array<uint64_t,3> yields(const J& row) {
    return {uint64_t(row.at(0).asInt()),uint64_t(row.at(1).asInt()),uint64_t(row.at(2).asInt())};
}
void panoramas() {
    std::vector<bool> visited(64000);uint16_t state=1;
    for (size_t n=0;n<visited.size();++n) {
        const auto pixel=nextPanoramaPixel(state);check(pixel<visited.size() && !visited[pixel],"VGA transition pixel");visited[pixel]=true;
    }
    const auto fixture=readFixture("tests/fixtures/city_panoramas.json");
    for (const auto& c:fixture.array) {
        PanoramaTown t;t.name=c["name"].str;t.slot=c["slot"].asInt();
        t.population=c["population"].asInt();t.discoveries=c["discoveries"].asInt();
        for (size_t k=0;k<t.improvements.size();++k) t.improvements[k]=(c["buildings"].asInt()>>k)&1;
        for (const auto& w:c["wonders"].array) t.wonders.at(size_t(w.asInt()))=true;
        const auto tiles=arrangePanorama(t);uint32_t hash=2166136261u;
        for (const auto& tile:tiles) for (int v:{int(tile.layer),tile.x,tile.y,tile.style,tile.era})
            hash=(hash^uint32_t(v))*16777619u;
        check(tiles.size()==size_t(c["layers"].asInt()) && hash==uint32_t(c["checksum"].number),t.name);
    }
}
}
int main() {
    try {
        Rules rules;Limits limits;std::string error;
        check(scrp::Vfs::mountDir("assets") && rules.load(error) && limits.load(error),error);
        panoramas();buildChoices(rules,limits);industry(rules,limits);support(rules,limits);cityRound(rules,limits);spaceProduction(rules,limits);
        const auto fixture=readFixture("tests/fixtures/city_management.json");
        for (const auto& c:fixture["labor"].array) {
            std::vector<LaborTile> tiles;
            for (const auto& y:c["tiles"].array) tiles.push_back({int(tiles.size()),0,yields(y)});
            auto selected=allocateCityLabor(tiles,yields(c["center"]),c["population"].asInt(),c["food"].asInt(),c["support"].asInt(),rules.economy.scarcityWeights);
            const auto& indices=c["selected"];
            check(selected.size()==indices.size(),"worker count");
            for (size_t i=0;i<selected.size();++i) check(selected[i].x==indices.at(i).asInt(),"worker selection");
        }
        const std::vector<LaborTile> pasture={{1,0,{4,1,0}},{2,0,{4,1,0}},{3,0,{4,1,0}},{4,0,{4,1,0}}};
        const auto staffing=[&](uint64_t food,uint64_t specialists,bool disorder) {
            return allocateCityLabor(pasture,{2,1,0},4,food,0,rules.economy.scarcityWeights,{},specialists,disorder).size();
        };
        check(staffing(8,0,false)==4,"orderly city uses its whole workforce");
        check(staffing(8,1,true)==2,"disorder retains a specialist and adds an entertainer after food allocation");
        check(staffing(20,1,true)==3,"urgent food allocation precedes the additional entertainer");
        const std::array<std::string,6> governments={"anarchy","despotism","monarchy","communism","republic","democracy"};
        for (const auto& c:fixture["celebration"].array) {
            const int regime=c["government"].asInt();Game game(rules,limits);game.newGame(1);
            auto setup=parse(R"({"setup":{"units":[],"government":"despotism","default_terrain":"river","cities":[{"id":10,"name":"Rome","x":10,"y":10,"production":"militia","population":1,"buildings":["palace"]}]},"commands":[]})");
            auto& position=field(setup,"setup");auto& town=field(position,"cities").array.front();
            field(town,"population")=c["population"];
            field(position,"government").str=governments.at(size_t(regime));
            if (c["aqueduct"].asInt()) field(town,"buildings")=parse(R"(["palace","aqueduct"])");
            check(game.scenario(setup,error),error);
            const auto& city=game.cities().front();
            const auto after=city.population+game.festivalGrowth(city,c["food"].asInt(),city.population*2+2*c["settlers"].asInt());
            check(after==uint64_t(c["after"].asInt()),"festival growth in "+governments[size_t(regime)]);
        }
        const auto& nations=rules.economy.nationNameOrder;
        for (const auto& c:fixture["names"].array) {
            auto nameAt=[&](int slot)->const std::string& {
                if (slot>=224) return rules.economy.overflowNames.at(size_t(slot-224));
                return rules.civilizations.at(size_t(rules.civilization(nations.at(size_t(slot/16))))).cityNames.at(size_t(slot%16));
            };
            const int first=c["first"].asInt();Game game(rules,limits);game.newGame(13,nations.at(size_t(first/16)),1);
            for (int i=0;i<16;++i) {check(game.suggestedCityName()==nameAt(first+i),"national name");game.cancelCityNaming();}
            check(game.suggestedCityName()==nameAt(c["after16"].asInt()),"shared names");
            for (int i=0;i<32;++i) game.cancelCityNaming();
            check(game.suggestedCityName()==nameAt(c["after48"].asInt()),"next national list");
            Game resumed(rules,limits);check(resumed.restore(game.snapshot(),error),error);
            check(resumed.suggestedCityName()==game.suggestedCityName(),"reserved name after load");
        }
        std::cout<<"35 worker rosters, 72 celebration branches, 14 national name pools, 2,268 building choices, 936 industrial outputs and 299 panorama layers passed\n";
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
