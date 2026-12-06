#include "game/Game.h"
#include "game/ProductionChoice.h"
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
J& field(J& v,const char* k) {for (auto& p:v.object) if (p.first==k) return p.second;throw std::runtime_error(k);}
std::string encoded(const J& v) {std::string s;CHECK(scrp::Json::stringify(v,s));return s;}
void turn(Game& g) {std::string error;if (!g.apply({Order::EndTurn},error)) throw std::runtime_error(error);++checks;}

int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));useDevelopmentWorld(rules);
        for (const auto* path:{"tests/fixtures/production_choices.json","tests/fixtures/naval_choices.json","tests/fixtures/extended_choices.json"}) {
        std::ifstream input(path);CHECK(bool(input));
        const auto fixtures=parsed(std::string(std::istreambuf_iterator<char>(input),{}));
        for (const auto& row:fixtures.array) {
            auto spec=rules;ProductionContext c;
            auto number=[&](const char* name,int fallback){return row.contains(name) ? row[name].asInt() : fallback;};
            c.population=number("population",1);c.food=number("food",2);c.shields=number("shields",2);
            c.trade=number("trade",0);c.corruption=number("corruption",0);c.personality=number("personality",0);
            c.disorder=row["disorder"].boolean;c.advancedGovernment=number("government",1)>1;
            const int buildings=number("buildings",1);c.palace=buildings&1;c.barracks=buildings&2;c.granary=buildings&4;
            spec.rivalSelection.strategy=number("strategy",0);
            c.continentDefense=number("continent_defense",0);
            c.humanBombers=number("human_bombers",0);c.peaceWithHuman=row["peace"].boolean;
            c.tradeRoutes=number("routes",0);c.diplomatOpportunity=row["opportunity"].boolean;
            c.ownAdvances=number("own_advances",0);c.humanAdvances=number("human_advances",0);
            c.missingKnowledgeGroups.resize(spec.extendedSelection.knowledgeGroups.size());
            for (const auto& group:row["missing_groups"].array) c.missingKnowledgeGroups.at(size_t(group.asInt()))=true;
            for (const auto& id:row["total_queues"].array) ++c.totalQueues[id.asString()];
            for (const auto& pair:row["units"].array) {
                const auto id=pair.at(0).asString();++c.army;++c.units[id];++c.totalUnits[id];
                if (pair.at(1).boolean) {c.occupied=true;if (spec.rivalSelection.roles.at(id)==2) ++c.defenders;}
            }
            std::vector<std::string> candidates;for (const auto& id:row["candidates"].array) candidates.push_back(id.asString());
            std::vector<int> draws;
            const auto result=selectEconomicProduction(spec,c,candidates,[&](int max){draws.push_back(max);return number("roll",0);});
            if (!result || *result!=row["expect"].asString()) throw std::runtime_error("Owned decision mismatch: "+encoded(row)+" got "+result.value_or("none"));
            CHECK(draws.size()==row["draws"].array.size());
            for (size_t n=0;n<draws.size();++n) CHECK(draws[n]==row["draws"].at(n).asInt());
            ++checks;
        }
        }
        std::ifstream strategyInput("tests/fixtures/continent_strategies.json");CHECK(bool(strategyInput));
        for (const auto& row:parsed(std::string(std::istreambuf_iterator<char>(strategyInput),{})).array) {
            ContinentContext state;state.area=row["area"].asInt();state.sites=row["sites"].asInt();
            state.barbarianCities=row["barbarians"].asInt();state.technology=row["map_making"].boolean;
            for (const auto& player:row["players"].array) {
                ContinentForce force;force.attack=player["attack"].asInt();force.defense=player["defense"].asInt();
                force.cities=player["cities"].asInt();const int relation=player["relation"].asInt();
                force.human=state.players.empty();force.peace=relation&2;force.hostile=(relation&3)==1 || (relation&256);
                state.players.push_back(force);
            }
            state.own=state.players[1];
            if (continentStrategy(rules.rivalStrategy,state)!=row["expect"].asInt())
                throw std::runtime_error("Owned strategy mismatch: "+encoded(row));
            ++checks;
        }
        ProductionContext c;c.army=1;c.occupied=true;c.defenders=1;c.units["militia"]=1;c.totalUnits=c.units;c.food=2;
        CHECK(selectEconomicProduction(rules,c,{"settlers","militia"})=="settlers"); // First strict minimum wins ties.
        CHECK(selectEconomicProduction(rules,c,{"militia","settlers"})=="militia");
        CHECK(!selectEconomicProduction(rules,c,{"militia","diplomat"})); // Preserve unresolved candidate sets.
        c.queues["phalanx"]=3;CHECK(selectEconomicProduction(rules,c,{"militia","phalanx"})=="militia");
        c.queues.clear();CHECK(selectEconomicProduction(rules,c,{"militia","phalanx"})=="phalanx");
        c.food=0;c.totalUnits["settlers"]=1;CHECK(selectEconomicProduction(rules,c,{"settlers","militia"})=="militia");
        c.totalUnits["settlers"]=-1;CHECK(selectEconomicProduction(rules,c,{"settlers","militia"})=="militia");
        c.totalUnits.erase("settlers");CHECK(selectEconomicProduction(rules,c,{"settlers","militia"})=="settlers");
        auto capped=rules;capped.rivalSelection.armyThreshold=0;capped.rivalSelection.armyMultiplier=100;
        CHECK(!selectEconomicProduction(capped,c,{"militia"}));capped.rivalSelection.armyThreshold=-1;
        CHECK(selectEconomicProduction(capped,c,{"militia"})=="militia");

        Game g(rules,limits);g.newGame(1,"romans",3);
        CHECK(g.scenario(parsed(R"({"setup":{"default_terrain":"river","explored":false,"units":[],
            "known_technologies":[],"foreign_knowledge":[{"owner":1,"known":["bronze_working"]}],
            "cities":[{"id":10,"x":10,"y":10,"owner":1,"name":"Foreign","population":2,
                "production":"militia","shields":10,"buildings":["palace"]}]},"commands":[]})"),error));
        turn(g);CHECK(g.units().size()==1 && g.units()[0].owner==1);CHECK(g.cities()[0].production=="phalanx");
        CHECK(g.money()==0 && g.research()==0 && g.turnEvents().empty() && !g.tile(10,10)->explored);
        Game replay(rules,limits);CHECK(replay.restore(g.snapshot(),error));turn(g);turn(replay);
        CHECK(encoded(g.snapshot())==encoded(replay.snapshot()));

        // Ordinary buildings complete for their owner and reset shields; a rival
        // replacement palace must never replace the human capital or free advances.
        for (const auto* building:{"granary","city_walls","barracks","palace"}) {
            auto saved=g.snapshot();auto& city=field(saved,"cities").array.front();
            field(city,"buildings")=parsed("[]");field(city,"production").str=building;
            field(city,"shields")=scrp::Json::uint64Value(1000);
            field(saved,"foreign_treasuries")=parsed(R"([{"owner":1,"money":1000}])");
            field(saved,"foreign_knowledge")=parsed(R"([{"owner":1,"known":["pottery","masonry","bronze_working"]}])");
            CHECK(g.restore(saved,error));const auto capital=g.capital();turn(g);
            CHECK(g.cities()[0].buildings.count(building) && !g.cities()[0].shields && g.capital()==capital);
            CHECK(g.turnEvents().empty());if (std::string(building)=="city_walls") CHECK(g.cities()[0].walls);
        }
        auto old=g.snapshot();auto& oldRules=field(old,"rules");
        oldRules.object.erase(std::remove_if(oldRules.object.begin(),oldRules.object.end(),[](const auto& p){return p.first=="rival_selection" || p.first=="rival_strategy" || p.first=="rival_extended_selection" || p.first=="rival_finances" || p.first=="production_purchase" || p.first=="finance_policy" || p.first=="rival_research" || p.first=="building_sale";}),oldRules.object.end());
        CHECK(replay.restore(old,error));CHECK(encoded(replay.snapshot())==encoded(g.snapshot()));

        // Owned size-one founder branches: Chieftain waits; higher difficulties
        // preserve the last city or abandon another city, leaving an unhomed unit.
        for (int d=0;d<5;++d) for (int population:{1,2}) for (int cityCount:{1,2}) {
            Game settlers(rules,limits);settlers.newGame(1,"romans",d);
            auto scenario=parsed(R"({"setup":{"default_terrain":"river","units":[],"known_technologies":[],"foreign_knowledge":[],
                "cities":[{"id":10,"x":10,"y":10,"owner":1,"name":"Origin","production":"settlers",
                    "shields":1000,"buildings":["palace","barracks"]}]},"commands":[]})");
            auto& cities=field(field(scenario,"setup"),"cities");
            cities.array[0].object.emplace_back("population",scrp::Json::uint64Value(population));
            if (cityCount==2) cities.array.push_back(parsed(R"({"id":20,"x":30,"y":10,"owner":1,"name":"Other","production":"militia"})"));
            CHECK(settlers.scenario(scenario,error));const auto income=settlers.cityOutput(10).shields;turn(settlers);
            const bool blocked=population==1 && d==0,abandoned=population==1 && cityCount>1 && !blocked;
            CHECK(settlers.units().size()==size_t(!blocked));
            CHECK(settlers.cities().size()==size_t(cityCount-int(abandoned)));
            if (!abandoned) {
                const auto& city=settlers.cities()[0];CHECK(city.population==uint64_t(population==2 ? 1 : population));
                CHECK(city.shields==1000+income-(blocked ? 0 : 4*(16-2*d)));
            } else {
                CHECK(settlers.cities()[0].id==20 && settlers.units()[0].home==0 && !settlers.units()[0].veteran);
                CHECK(!settlers.tile(10,10)->road && !settlers.tile(10,10)->irrigation);
            }
            if (!blocked) CHECK(settlers.units()[0].type==rules.unit("settlers") && settlers.units()[0].owner==1);
            CHECK(replay.restore(settlers.snapshot(),error));CHECK(encoded(replay.snapshot())==encoded(settlers.snapshot()));
        }

        // Removing an early city must not skip its successor. The second city is
        // now its owner's last city, and a later human city still advances once.
        CHECK(g.scenario(parsed(R"({"setup":{"default_terrain":"river","known_technologies":[],"foreign_knowledge":[],
            "units":[{"id":100,"type":"militia","owner":1,"x":12,"y":10,"home":10}],
            "cities":[{"id":10,"x":10,"y":10,"owner":1,"name":"First","production":"settlers","shields":1000},
                {"id":20,"x":30,"y":10,"owner":1,"name":"Last","production":"settlers","shields":1000},
                {"id":30,"x":50,"y":10,"name":"Human","production":"militia"}]},"commands":[]})"),error));
        const auto humanIncome=g.cityOutput(30).shields;turn(g);
        CHECK(g.cities().size()==2 && g.cities()[0].id==20 && g.cities()[1].id==30);
        CHECK(g.cities()[0].population==1 && g.cities()[1].shields==humanIncome);
        CHECK(g.units().size()==2 && !g.unit(100));
        CHECK(g.units()[0].home==0 && g.units()[1].home==20);
        CHECK(replay.restore(g.snapshot(),error));

        CHECK(g.scenario(parsed(R"({"setup":{"units":[],"cities":[
            {"id":10,"x":10,"y":10,"owner":1,"name":"Workers","population":2,"production":"settlers","shields":1000}]},"commands":[]})"),error));
        auto manual=g.snapshot();field(field(manual,"cities").array[0],"labor")=
            parsed(R"({"mode":"manual","tiles":[[11,10],[10,11]],"specialists":[]})");
        CHECK(g.restore(manual,error));
        turn(g);CHECK(g.cities()[0].population==1 && g.cities()[0].workers.size()==1);
        CHECK(g.cityOutput(10).worked.size()==1);CHECK(replay.restore(g.snapshot(),error));

        // Founding must choose while the founder is still present. Without that
        // unit, the native empty-army shortcut would incorrectly force militia.
        Rules native;CHECK(native.load(error));Game world(native,limits);world.newGame(1);
        auto before=world.snapshot();auto& knowledge=field(before,"foreign_knowledge");knowledge=parsed("[]");
        for (const auto& player:world.participants()) if (player.owner) {
            auto nation=parsed(R"({"owner":1,"known":["bronze_working"]})");field(nation,"owner").number=player.owner;
            knowledge.array.push_back(nation);
        }
        field(before,"starting_knowledge")=parsed("[]");CHECK(world.restore(before,error));turn(world);
        CHECK(!world.cities().empty());
        for (const auto& city:world.cities()) CHECK(city.production!="militia");

        for (const auto* name:{"cost_unit","movement_unit","personality_base","barracks_divisor"}) {
            auto source=rules.source;field(field(field(source,"rival_selection"),"weights"),name).number=0;
            Rules invalid;CHECK(!invalid.parse(source,error));
        }
        auto source=rules.source;field(field(source,"rival_selection"),"enabled").boolean=false;
        Rules disabled;CHECK(disabled.parse(source,error));CHECK(!selectEconomicProduction(disabled,c,{"militia"}));
        c.units["militia"]=INT64_MAX;bool failed=false;
        try {selectEconomicProduction(rules,c,{"militia"});} catch (const std::runtime_error&) {failed=true;}
        CHECK(failed);
        // Strategy arithmetic remains safe for expanded rules instead of inheriting
        // native signed-word overflow or four-bit continent limits.
        ContinentContext huge;huge.own.defense=INT64_MAX;huge.players.push_back(huge.own);failed=false;
        try {continentStrategy(rules.rivalStrategy,huge);} catch (const std::runtime_error&) {failed=true;}
        CHECK(failed);

        // A small coastal empire switches to ships once its continent is defended.
        // Sea units away from land and other owners cannot inflate its defense.
        auto coastal=parsed(R"({"setup":{"default_terrain":"ocean","explored":false,"known_technologies":[],
            "foreign_knowledge":[{"owner":1,"known":["bronze_working","map_making"]}],
            "tiles":[{"x":10,"y":10,"terrain":"river"}],
            "units":[{"id":100,"type":"phalanx","x":10,"y":10,"owner":1},
                {"id":101,"type":"phalanx","x":10,"y":10,"owner":1},
                {"id":102,"type":"phalanx","x":10,"y":10,"owner":1},
                {"id":103,"type":"phalanx","x":10,"y":10,"owner":1}],
            "cities":[{"id":10,"x":10,"y":10,"owner":1,"name":"Port","production":"militia","shields":100}]},"commands":[]})");
        g.newGame(1,"romans",3);
        if (!g.scenario(coastal,error)) throw std::runtime_error(error);
        ++checks;turn(g);
        CHECK(g.cities()[0].production=="trireme");
        CHECK(g.money()==0 && g.research()==0 && g.turnEvents().empty() && !g.tile(10,10)->explored);
        CHECK(replay.restore(g.snapshot(),error));turn(g);turn(replay);
        CHECK(encoded(g.snapshot())==encoded(replay.snapshot()));
        CHECK(std::any_of(g.units().begin(),g.units().end(),[&](const Unit& u){return u.owner==1 && u.type==rules.unit("trireme") && u.home==10;}));
        auto legacy=g.snapshot();auto& legacyRules=field(legacy,"rules");
        legacyRules.object.erase(std::remove_if(legacyRules.object.begin(),legacyRules.object.end(),[](const auto& p){return p.first=="rival_strategy" || p.first=="rival_extended_selection" || p.first=="rival_finances" || p.first=="production_purchase" || p.first=="finance_policy" || p.first=="rival_research" || p.first=="building_sale";}),legacyRules.object.end());
        CHECK(replay.restore(legacy,error));CHECK(encoded(replay.snapshot())==encoded(g.snapshot()));
        auto isolated=coastal;
        field(field(isolated,"setup"),"tiles").array.push_back(parsed(R"({"x":10,"y":11,"terrain":"river"})"));
        field(field(isolated,"setup"),"units")=parsed(R"([
            {"id":100,"type":"phalanx","x":10,"y":10,"owner":1},
            {"id":101,"type":"battleship","x":11,"y":10,"owner":1},
            {"id":102,"type":"mechanized_infantry","x":10,"y":11,"owner":2}])");
        CHECK(g.scenario(isolated,error));turn(g);CHECK(g.cities()[0].production!="trireme");
        Rules nativeSettings;CHECK(nativeSettings.load(error));
        auto configured=nativeSettings.source;field(field(field(configured,"rival_strategy"),"weights"),"naval_minimum_defense").number=1;
        Rules low;CHECK(low.parse(configured,error));useDevelopmentWorld(low);
        Game relaxed(low,limits);relaxed.newGame(1,"romans",3);
        CHECK(relaxed.scenario(isolated,error));turn(relaxed);CHECK(relaxed.cities()[0].production=="trireme");
        configured=nativeSettings.source;field(field(configured,"rival_strategy"),"enabled").boolean=false;
        CHECK(low.parse(configured,error));useDevelopmentWorld(low);
        Game fixed(low,limits);fixed.newGame(1,"romans",3);
        CHECK(fixed.scenario(coastal,error));turn(fixed);CHECK(fixed.cities()[0].production=="militia");
        for (const auto* value:{"0","-1","1.5","10001"}) {
            auto invalid=rules.source;field(field(field(invalid,"rival_strategy"),"weights"),"transport_divisor")=parsed(value);
            Rules bad;CHECK(!bad.parse(invalid,error));
        }
        std::ifstream airInput("tests/scenarios/air_production.json");CHECK(bool(airInput));
        auto air=parsed(std::string(std::istreambuf_iterator<char>(airInput),{}));
        field(air,"commands")=parsed("[]");air.object.erase(std::remove_if(air.object.begin(),air.object.end(),[](const auto& p){return p.first=="expect";}),air.object.end());
        g.newGame(1,"romans",3);CHECK(g.scenario(air,error));
        // One diplomatic sample and one existing human-city pollution roll.
        uint32_t rng=123;turn(g);for (int n=0;n<2;++n) rng=rng*214013u+2531011u;
        if (g.cities()[0].production!="fighter" || uint32_t(g.snapshot()["random_state"].number)!=rng)
            throw std::runtime_error("Air integration: "+g.cities()[0].production+", RNG "+std::to_string(uint32_t(g.snapshot()["random_state"].number))+" expected "+std::to_string(rng));
        ++checks;
        CHECK(replay.restore(g.snapshot(),error));turn(g);turn(replay);for (int n=0;n<2;++n) rng=rng*214013u+2531011u;
        CHECK(encoded(g.snapshot())==encoded(replay.snapshot()));
        CHECK(g.cities()[0].production=="bomber" && uint32_t(g.snapshot()["random_state"].number)==rng);
        turn(g);CHECK(g.turnEvents().empty());
        for (const auto* id:{"fighter","bomber"}) CHECK(std::any_of(g.units().begin(),g.units().end(),[&](const Unit& u){
            return u.owner==1 && u.type==rules.unit(id) && u.home==10 && u.veteran && u.fuel==rules.units[size_t(u.type)].fuel;
        }));
        auto previous=g.snapshot();auto& previousRules=field(previous,"rules");
        previousRules.object.erase(std::remove_if(previousRules.object.begin(),previousRules.object.end(),[](const auto& p){return p.first=="rival_extended_selection" || p.first=="rival_finances" || p.first=="production_purchase" || p.first=="finance_policy" || p.first=="rival_research" || p.first=="building_sale";}),previousRules.object.end());
        CHECK(replay.restore(previous,error));CHECK(encoded(replay.snapshot())==encoded(g.snapshot()));

        // An error after drawing for the first city must also roll its RNG back.
        CHECK(g.scenario(air,error));auto atomic=g.snapshot();auto extra=field(atomic,"cities").array[0];
        field(extra,"id")=scrp::Json::uint64Value(30);field(extra,"x").number=30;
        field(extra,"shields")=scrp::Json::uint64Value(UINT64_MAX);field(extra,"planning_slot")=scrp::Json::uint64Value(2);field(atomic,"cities").array.push_back(extra);
        CHECK(g.restore(atomic,error));const auto stable=encoded(g.snapshot());
        CHECK(!g.apply({Order::EndTurn},error));CHECK(encoded(g.snapshot())==stable);

        configured=nativeSettings.source;field(field(configured,"rival_extended_selection"),"enabled").boolean=false;
        CHECK(low.parse(configured,error));useDevelopmentWorld(low);Game deferred(low,limits);deferred.newGame(1,"romans",3);
        CHECK(deferred.scenario(air,error));turn(deferred);
        CHECK(deferred.cities()[0].production=="militia" && uint32_t(deferred.snapshot()["random_state"].number)==123u*214013u+2531011u);
        configured=nativeSettings.source;
        for (const auto* key:{"caravan_base","caravan_minimum"}) field(field(field(configured,"rival_extended_selection"),"weights"),key).number=1;
        CHECK(low.parse(configured,error));useDevelopmentWorld(low);Game civilian(low,limits);civilian.newGame(1,"romans",3);
        auto peaceful=air;field(field(peaceful,"setup"),"foreign_knowledge")=parsed(R"([{"owner":1,"known":["trade"]}])");
        CHECK(civilian.scenario(peaceful,error));turn(civilian);CHECK(civilian.cities()[0].production=="militia");
        CHECK(uint32_t(civilian.snapshot()["random_state"].number)==123u*214013u+2531011u);
        for (const auto* value:{"0","-1","1.5"}) {
            auto invalid=nativeSettings.source;field(field(field(invalid,"rival_extended_selection"),"weights"),"fighter_ratio")=parsed(value);
            Rules bad;CHECK(!bad.parse(invalid,error));
        }
        ProductionContext sample;sample.army=1;sample.missingKnowledgeGroups.resize(rules.extendedSelection.knowledgeGroups.size());
        int sampled=0;
        CHECK(!selectEconomicProduction(rules,sample,{"diplomat","nuclear"},[&](int){++sampled;return 0;}));
        CHECK(sampled==0);failed=false;
        try {selectEconomicProduction(rules,sample,{"diplomat"},[](int max){return max;});} catch (const std::runtime_error&) {failed=true;}
        CHECK(failed);
        auto duplicate=nativeSettings.source;auto& groups=field(field(duplicate,"rival_extended_selection"),"knowledge_groups");
        groups.array[1].array[0]=groups.array[0].array[0];Rules invalid;CHECK(!invalid.parse(duplicate,error));
        std::cout<<"Production choice: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
