#include "game/Game.h"
#include "game/Research.h"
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
std::set<std::string> known(const J& node) {std::set<std::string> result;for (const auto& id:node.array) result.insert(id.str);return result;}
void turn(Game& g) {std::string error;if (!g.apply({Order::EndTurn},error)) throw std::runtime_error(error);++checks;}
void counter(J& saved,uint64_t progress,uint64_t future=0) {
    field(saved,"foreign_research")=parsed("[{\"owner\":1,\"progress\":0,\"future_technologies\":0}]");
    auto& nation=field(saved,"foreign_research").array[0];
    field(nation,"progress")=scrp::Json::uint64Value(progress);field(nation,"future_technologies")=scrp::Json::uint64Value(future);
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));
        CHECK(rules.rivalResearch.personalities==rules.startingBonuses.personalities);
        CHECK(rules.rivalResearch.personalities==rules.financePolicy.scienceBias);
        std::ifstream input("tests/fixtures/rival_research.json");CHECK(bool(input));
        const auto fixture=parsed(std::string(std::istreambuf_iterator<char>(input),{}));
        for (const auto& row:fixture["science"].array) {
            const auto cost=rivalResearchCost(rules.rivalResearch,row["count"].asInt(),row["difficulty"].asInt(),row["catchup"].asInt(),row["year"].asInt());
            const auto actual=collectRivalScience(row["progress"].asInt(),row["science"].asInt(),row["seti"].boolean ? 50 : 0,row["anarchy"].boolean,cost);
            CHECK(actual.progress==uint64_t(row["result"].asInt()));CHECK(actual.attempted==row["attempted"].boolean);
        }
        for (const auto& row:fixture["selection"].array) {
            uint32_t state=uint32_t(row["seed"].number);
            const auto index=selectRivalAdvance(rules,known(row["known"]),known(row["human"]),rules.rivalResearch.personalities.at(row["civilization"].str),row["difficulty"].asInt(),row["turn"].asInt(),state);
            const auto actual=index<0 ? "" : rules.technologies[size_t(index)].id;
            if (actual!=row["result"].str || state!=uint32_t(row["state"].number)) throw std::runtime_error("Native research mismatch: "+encoded(row));
            checks+=2;
        }
        // Zero-weight candidates still consume draws and retain the first tie.
        auto zero=rules;for (auto& weight:zero.rivalResearch.advanceWeights) weight.second={0,0};
        uint32_t state=1;const int first=selectRivalAdvance(zero,{}, {},0,4,1,state);
        CHECK(first>=0 && state!=1);
        const auto wide=collectRivalScience(9007199254740993ULL,7,50,false,UINT64_MAX);
        CHECK(wide.progress==9007199254741003ULL && !wide.attempted);
        bool overflow=false;try {collectRivalScience(UINT64_MAX,1,0,false,UINT64_MAX);} catch (const std::exception&) {overflow=true;}CHECK(overflow);
        overflow=false;try {rivalResearchCost(rules.rivalResearch,UINT64_MAX,0,0,-1);} catch (const std::exception&) {overflow=true;}CHECK(overflow);

        Game world(rules,limits);world.newGame(1,"romans",4);
        for (int n=0;n<20;++n) turn(world);
        bool advanced=false;for (const auto& player:world.participants()) if (player.owner)
            advanced=advanced || world.researchAdvanceCount(player.owner)>rules.research.initialCount;
        CHECK(advanced && world.research()==0);
        Game continued(rules,limits);CHECK(continued.restore(parsed(encoded(world.snapshot())),error));
        turn(world);turn(continued);CHECK(encoded(world.snapshot())==encoded(continued.snapshot()));

        useDevelopmentWorld(rules);rules.rivalResearch.enabled=true;
        field(field(rules.source,"rival_research"),"enabled").boolean=true;
        const auto setup=parsed(R"({"setup":{"default_terrain":"river","explored":true,"known_technologies":[],"foreign_knowledge":[],"units":[],
            "foreign_economies":[{"owner":1,"government":"despotism","trade_rates":[0,0,10]}],
            "cities":[{"id":10,"x":10,"y":10,"owner":1,"name":"Rival","population":2,"production":"settlers","buildings":["palace"]},
                {"id":20,"x":60,"y":30,"name":"Home","population":2,"production":"settlers"}]},"commands":[]})");
        Game game(rules,limits),replay(rules,limits);game.newGame(1,"romans",4);
        CHECK(game.scenario(setup,error));auto initial=game.snapshot();
        CHECK(game.research(1)==0 && game.researchAdvanceCount(1)==1 && game.researchCost(1)==11);
        const auto science=game.cityOutput(10).science;CHECK(science>0 && science<11);
        turn(game);CHECK(game.research(1)==science && game.researchAdvanceCount(1)==1);
        auto ready=initial;counter(ready,11-science);CHECK(game.restore(ready,error));turn(game);
        CHECK(game.research(1)==0 && game.researchAdvanceCount(1)==2);
        CHECK(game.researchAdvanceCount()==1 && game.researchTarget().empty());
        CHECK(!game.snapshot()["foreign_knowledge"].array.empty());
        for (const auto& event:game.turnEvents()) CHECK(event.key!="notice.technology_discovered");
        CHECK(replay.restore(parsed(encoded(game.snapshot())),error));turn(game);turn(replay);
        CHECK(encoded(game.snapshot())==encoded(replay.snapshot()));
        auto granted=initial;
        field(granted,"foreign_knowledge")=parsed("[{\"owner\":1,\"known\":[\"alphabet\"]}]");
        field(granted,"starting_knowledge")=parsed("[{\"owner\":1,\"known\":[\"alphabet\"]}]");
        CHECK(game.restore(granted,error));CHECK(game.researchAdvanceCount(1)==1 && game.researchCost(1)==11);
        auto era=initial;field(era,"year").number=-20;counter(era,1);
        CHECK(game.restore(era,error));turn(game);
        CHECK(game.year()==1 && game.research(1)==2*(1+science) && game.researchCost(1)==22);

        // Science is settled per city. A second city can complete a second advance.
        auto cheap=rules;cheap.rivalResearch.costFactors.fill(1);
        field(field(cheap.source,"rival_research"),"cost_factors")=parsed("[1,1,1,1,1]");
        auto many=initial;field(many,"rules")=cheap.source;
        auto& second=field(many,"cities").array[1];field(second,"owner").number=1;
        field(second,"buildings").array.push_back(parsed("\"library\""));
        field(second,"buildings").array.push_back(parsed("\"university\""));
        field(second,"x").number=15;field(second,"y").number=10;
        counter(many,2);Game cities(cheap,limits);CHECK(cities.restore(many,error));
        CHECK(cities.cityOutput(20).science>=3);turn(cities);
        CHECK(cities.researchAdvanceCount(1)==3 && cities.research(1)==0);

        // Anarchy stops new science, but a previously funded discovery is still attempted.
        auto anarchy=initial;field(field(anarchy,"foreign_economies").array[0],"government").str="anarchy";
        CHECK(game.restore(anarchy,error));turn(game);CHECK(game.research(1)==0 && game.researchAdvanceCount(1)==1);
        counter(anarchy,11);CHECK(game.restore(anarchy,error));turn(game);CHECK(game.researchAdvanceCount(1)==2);
        auto seti=initial;field(field(seti,"cities").array[0],"buildings").array.push_back(parsed("\"seti_program\""));
        CHECK(game.restore(seti,error));const auto setiScience=game.cityOutput(10).science;turn(game);
        CHECK(game.research(1)==setiScience+setiScience/2);

        // A discovery unlocks products, clears only its owner's obsolete barracks,
        // and propagates through a foreign Great Library without prerequisites.
        const auto gunKnowledge=parsed("[\"invention\",\"iron_working\"]");
        auto gunpowder=initial;
        field(gunpowder,"foreign_knowledge")=parsed("[{\"owner\":1,\"known\":[]},{\"owner\":2,\"known\":[\"gunpowder\"]}]");
        field(field(gunpowder,"foreign_knowledge").array[0],"known")=gunKnowledge;
        for (auto& city:field(gunpowder,"cities").array) field(city,"buildings").array.push_back(parsed("\"barracks\""));
        uint32_t selectedSeed=1;
        for (;;++selectedSeed) {
            auto rng=selectedSeed;
            if (selectRivalAdvance(rules,known(gunKnowledge),{},0,4,0,rng)==rules.technology("gunpowder")) break;
            CHECK(selectedSeed<10000);
        }
        field(gunpowder,"random_state").number=selectedSeed;
        counter(gunpowder,10000);CHECK(game.restore(gunpowder,error));CHECK(!game.canProduce(10,"musketeers"));turn(game);
        CHECK(game.knows("gunpowder",1) && game.canProduce(10,"musketeers"));
        CHECK(!game.cities()[0].buildings.count("barracks") && game.cities()[1].buildings.count("barracks"));

        auto shared=initial;
        field(shared,"foreign_knowledge")=parsed("[{\"owner\":1,\"known\":[]},{\"owner\":2,\"known\":[]}]");
        // Use only early advances so the shared wonder remains active.
        field(field(shared,"foreign_knowledge").array[1],"known")=parsed("[\"alphabet\",\"bronze_working\",\"masonry\",\"pottery\",\"the_wheel\",\"ceremonial_burial\",\"horseback_riding\"]");
        field(field(shared,"cities").array[1],"buildings").array.push_back(parsed("\"great_library\""));counter(shared,10000);
        CHECK(game.restore(shared,error));turn(game);
        const auto sharedResult=game.snapshot();
        for (const auto& id:sharedResult["foreign_knowledge"].array[0]["known"].array) CHECK(game.knows(id.str));
        auto rivalLibrary=shared;field(field(rivalLibrary,"cities").array[1],"owner").number=3;
        CHECK(game.restore(rivalLibrary,error));turn(game);const auto inherited=game.snapshot();
        for (const auto& id:inherited["foreign_knowledge"].array[0]["known"].array) CHECK(game.knows(id.str,3) && !game.knows(id.str));

        auto future=initial;auto all=parsed("[]");
        for (const auto& tech:rules.technologies) all.array.push_back(parsed("\""+tech.id+"\""));
        field(future,"foreign_knowledge")=parsed("[{\"owner\":1,\"known\":[]}]");
        field(field(future,"foreign_knowledge").array[0],"known")=all;counter(future,10000);
        CHECK(game.restore(future,error));const auto before=game.researchAdvanceCount(1);turn(game);
        CHECK(game.researchAdvanceCount(1)==before && game.research(1)==0); // Native rivals cannot select Future Tech.
        auto expanded=rules;expanded.rivalResearch.excluded.clear();field(field(expanded.source,"rival_research"),"excluded_technologies").array.clear();
        field(future,"rules")=expanded.source;Game unlimited(expanded,limits);CHECK(unlimited.restore(future,error));turn(unlimited);
        CHECK(unlimited.researchAdvanceCount(1)==before+1 && unlimited.research(1)==0);
        auto again=unlimited.snapshot();counter(again,10000,1);CHECK(unlimited.restore(again,error));turn(unlimited);CHECK(unlimited.researchAdvanceCount(1)==before+2);

        // Failed counters and malformed saves preserve the complete state, including RNG.
        auto cappedLimits=limits;cappedLimits.research=0;Game capped(rules,cappedLimits);
        CHECK(capped.restore(initial,error));const auto stable=encoded(capped.snapshot());
        CHECK(!capped.apply({Order::EndTurn},error));CHECK(encoded(capped.snapshot())==stable);
        CHECK(error=="notice.research_limit");
        Game cheapCapped(cheap,cappedLimits);auto capStart=initial;field(capStart,"rules")=cheap.source;
        CHECK(cheapCapped.restore(capStart,error));const auto capStable=encoded(cheapCapped.snapshot());
        CHECK(!cheapCapped.apply({Order::EndTurn},error));CHECK(error=="notice.research_limit" && encoded(cheapCapped.snapshot())==capStable);
        for (const auto* bad:{"null","{}","[{\"owner\":0,\"progress\":0,\"future_technologies\":0}]",
            "[{\"owner\":1,\"progress\":-1,\"future_technologies\":0}]","[{\"owner\":1,\"progress\":0}]",
            "[{\"owner\":1,\"progress\":0,\"future_technologies\":0,\"target\":\"alphabet\"}]",
            "[{\"owner\":1,\"progress\":0,\"future_technologies\":0},{\"owner\":1,\"progress\":0,\"future_technologies\":0}]"}) {
            auto invalid=initial;field(invalid,"foreign_research")=parsed(bad);CHECK(!capped.restore(invalid,error));CHECK(encoded(capped.snapshot())==stable);
        }
        auto wideSave=initial;counter(wideSave,9007199254740993ULL,9007199254740993ULL);
        CHECK(game.restore(parsed(encoded(wideSave)),error));CHECK(game.research(1)==9007199254740993ULL && game.researchAdvanceCount(1)==9007199254740994ULL);
        auto old=initial;erase(field(old,"rules"),"rival_research");erase(field(old,"rules"),"building_sale");erase(old,"foreign_research");
        CHECK(game.restore(old,error));CHECK(encoded(game.snapshot())==encoded(initial));
        auto modified=rules.source;field(field(modified,"rival_research"),"cost_factors").array[0].number=0;
        Rules custom;CHECK(!custom.parse(modified,error));
        modified=rules.source;erase(field(field(modified,"rival_research"),"advance_weights"),"alphabet");CHECK(!custom.parse(modified,error));
        modified=rules.source;erase(modified,"rival_research");CHECK(!custom.parse(modified,error));erase(modified,"rival_occupation");CHECK(custom.parse(modified,error));CHECK(!custom.rivalResearch.enabled);
        Game disabled(custom,limits);disabled.newGame(1,"romans",4);CHECK(disabled.scenario(setup,error));turn(disabled);CHECK(disabled.research(1)==0);
        game.newGame(2,"romans",4);CHECK(game.research(1)==0 && game.snapshot()["foreign_research"].array.empty());
        std::cout<<"Rival research: "<<checks<<" checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
