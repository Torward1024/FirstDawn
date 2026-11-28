#include "DevelopmentWorld.h"
#include "game/Game.h"
#include "data/Visuals.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace firstdawn;using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do { ++checks;if (!(x)) throw std::runtime_error(std::string(#x)+" at line "+std::to_string(__LINE__)); } while(false)
J& field(J& node,const char* name) { for(auto& p:node.object) if(p.first==name)return p.second;throw std::runtime_error(name); }
J parsed(const std::string& text) { J value;CHECK(scrp::Json::parse(text,value));return value; }
std::string encoded(const J& value) { std::string text;CHECK(scrp::Json::stringify(value,text));return text; }
J fixture(Game& game) {
    std::string error;game.newGame(1);CHECK(game.apply({Order::FoundCity,1,0,0,"Rome"},error));auto save=game.snapshot();
    for(auto& t:field(save,"tiles").array) {t.array[0].str="grassland";t.array[1].number=1;for(size_t i=2;i<t.size();++i)t.array[i].number=0;}
    const auto& capital=game.cities().front();
    field(save,"tiles").array.at(size_t(capital.y)*game.rules().width+capital.x).array[2].number=1;
    field(field(save,"knowledge"),"known")=parsed("[]");CHECK(game.restore(save,error));return save;
}
void known(J& save,const std::string& ids) {field(field(save,"knowledge"),"known")=parsed(ids);}
}
void globalWonders(const Rules& rules,const Limits& limits,const J& baseline) {
    std::ifstream file("tests/fixtures/global_events.json");J reference;
    CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),reference));
    std::string error;Game model(rules,limits);
    size_t index=0;
    for (const auto& b:rules.buildings) if (b.category=="wonder") {
        const auto& row=reference["wonders"].at(index++);
        CHECK(row.at(0).str==b.obsolete);
        const auto active=std::find_if(b.effects.begin(),b.effects.end(),[](const auto& p){return p.second>0;});
        CHECK(active!=b.effects.end());
        for (int sample=0;sample<8;++sample) {
            auto state=baseline;auto& town=field(state,"cities").array.front();
            field(town,"production").str="settlers";
            auto& buildings=field(town,"buildings").array;
            const auto text=[](const std::string& id){J v;v.type=J::Type::String;v.str=id;return v;};
            if (sample!=2 && sample!=3) buildings.push_back(text(b.id));
            if (sample==3) field(state,"built_wonders").array.push_back(text(b.id));
            if (sample>=5 && !b.obsolete.empty()) {
                if (sample==5) field(field(state,"knowledge"),"known").array.push_back(text(b.obsolete));
                else field(state,"foreign_knowledge")=parsed("[{\"owner\":"+std::to_string(sample==6 ? 2 : 7)+",\"known\":[\""+b.obsolete+"\"]}]");
            }
            // Slot zero in DOS has no advances. The save format admits only civilized owners in foreign knowledge.
            if (!model.restore(state,error)) throw std::runtime_error(b.id+" case "+std::to_string(sample)+": "+error);
            City site=model.cities().front();if (sample==1) site.owner=2;
            const bool applies=model.cityEffect(site,active->first)>0;
            const bool world=b.scope=="world" && active->first!="reveal_cities";
            if (sample==1 && world) CHECK(applies && !model.hasWonder(b.id,site.owner));
            else CHECK(applies==bool(row.at(size_t(sample+1)).asInt()));
            if (sample==3) CHECK(!model.canProduce(site.id,b.id));
        }
    }
    CHECK(index==reference["wonders"].size());
    auto remembered=baseline;
    field(remembered,"discovery_origins")=parsed(R"([{"technology":"communism","owner":1}])");
    if (!model.restore(remembered,error)) throw std::runtime_error("Historical wonder marker: "+error);
    CHECK(model.markedWonder("pyramids") && !model.markedWonder("magellans_expedition") && !model.markedWonder("settlers"));
    auto naval=baseline;
    auto& sites=field(field(naval,"cities").array.front(),"buildings").array;
    sites.push_back(parsed("\"lighthouse\""));
    Unit ship;ship.type=rules.unit("trireme");
    CHECK(model.restore(naval,error));const auto single=model.unitMovement(ship);
    sites.push_back(parsed("\"magellans_expedition\""));CHECK(model.restore(naval,error));
    CHECK(single==rules.units[size_t(ship.type)].movement+3 && model.unitMovement(ship)==single);

    auto destroyed=baseline;auto& city=field(destroyed,"cities").array.front();
    field(city,"production").str="settlers";
    field(field(destroyed,"knowledge"),"known")=parsed("[\"rocketry\",\"nuclear_fission\",\"space_flight\"]");
    field(destroyed,"built_wonders")=parsed("[\"manhattan_project\",\"apollo_program\"]");
    CHECK(model.restore(destroyed,error));
    CHECK(!model.hasWonder("manhattan_project") && !model.hasWonder("apollo_program"));
    CHECK(model.canProduce(model.cities().front().id,"nuclear") && model.canProduce(model.cities().front().id,"ss_structural"));
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;Visuals visuals;std::string error;
        CHECK(rules.load(error));useDevelopmentWorld(rules);CHECK(limits.load(error));CHECK(visuals.load(rules,error));
        CHECK(rules.technologies.size()==68 && rules.civilizations.size()==14);
        Game game(rules,limits),restored(rules,limits);auto save=fixture(game);
        globalWonders(rules,limits,save);
        CHECK(game.researchCost()==11 && game.canResearch("pottery") && !game.canResearch("writing"));
        auto offered=[&](const Game& state,const std::string& id) {
            const auto choices=state.researchChoices();
            return std::find(choices.begin(),choices.end(),size_t(rules.technology(id)))!=choices.end();
        };
        CHECK(offered(game,"pottery") && !offered(game,"writing") && !offered(game,"future_tech"));
        for (int difficulty=0;difficulty<5;++difficulty) {
            auto source=rules.source;field(field(source,"research"),"difficulty").number=difficulty;
            Rules level;CHECK(level.parse(source,error));Game selection(level,limits);
            auto initialSelection=fixture(selection);const auto choices=selection.researchChoices();
            std::vector<std::string> names;for (auto index:choices) names.push_back(level.technologies[index].id);
            const std::vector<std::string> expected=difficulty==0
                ? std::vector<std::string>{"alphabet","masonry","bronze_working","ceremonial_burial","horseback_riding","the_wheel","pottery"}
                : std::vector<std::string>{"alphabet","masonry","bronze_working","the_wheel","pottery"};
            CHECK(names==expected);
            if (difficulty) {
                const auto before=encoded(selection.snapshot());
                CHECK(!selection.apply({Order::Research,0,0,0,"ceremonial_burial"},error));
                CHECK(encoded(selection.snapshot())==before);
                known(initialSelection,"[\"alphabet\"]");CHECK(selection.restore(initialSelection,error));
                CHECK(offered(selection,"ceremonial_burial") && !offered(selection,"bronze_working"));
                field(initialSelection,"free_advances")=scrp::Json::uint64Value(1);
                CHECK(selection.restore(initialSelection,error));
                CHECK(!selection.apply({Order::Research,0,0,0,"bronze_working"},error));
                CHECK(selection.apply({Order::Research,0,0,0,"ceremonial_burial"},error));
            }
        }
        for (int malformed=0;malformed<2;++malformed) {
            auto source=rules.source;auto& order=field(field(field(source,"research"),"offer_selection"),"order").array;
            if (malformed==0) order.pop_back();else order.push_back(order.front());
            Rules invalid;CHECK(!invalid.parse(source,error));
        }
        auto withAlphabet=save;known(withAlphabet,"[\"alphabet\"]");CHECK(restored.restore(withAlphabet,error));
        CHECK(offered(restored,"writing") && !offered(restored,"alphabet") && !offered(restored,"literacy"));
        CHECK(restored.apply({Order::Research,0,0,0,"writing"},error));CHECK(offered(restored,"writing"));
        CHECK(!game.canProduce(2,"phalanx") && !game.canProduce(2,"granary"));
        const auto initial=encoded(game.snapshot());
        CHECK(!game.apply({Order::Research,0,0,0,"writing"},error));CHECK(initial==encoded(game.snapshot()));
        CHECK(!game.apply({Order::Production,0,0,0,"phalanx",2},error));CHECK(initial==encoded(game.snapshot()));
        CHECK(game.apply({Order::Research,0,0,0,"pottery"},error));
        CHECK(!game.apply({Order::Research,0,0,0,"masonry"},error));CHECK(error=="notice.research_committed");
        for(int i=0;i<10;++i) CHECK(game.apply({Order::EndTurn},error));
        CHECK(!game.knows("pottery") && game.research()==10);
        CHECK(restored.restore(game.snapshot(),error));CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
        CHECK(restored.apply({Order::EndTurn},error));CHECK(restored.knows("pottery") && restored.researchTarget().empty() && restored.research()==0);
        CHECK(restored.canProduce(2,"granary") && !restored.canProduce(2,"library"));
        CHECK(restored.turnEvents().back().key=="notice.technology_discovered");
        CHECK(!offered(restored,"pottery") && offered(restored,"masonry"));
        // City trade works before specialists, and every point is allocated once.
        save=fixture(game);CHECK(game.cityOutput(2).science==1 && game.cityOutput(2).taxes==0);
        CHECK(game.apply({Order::TradeRates,0,0,10},error));CHECK(game.cityOutput(2).science==0 && game.cityOutput(2).taxes==1);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.money()==1 && game.research()==0);
        const auto rates=encoded(game.snapshot());CHECK(!game.apply({Order::TradeRates,0,4,7},error));CHECK(rates==encoded(game.snapshot()));
        CHECK(!game.apply({Order::TradeRates,0,-1,0},error));CHECK(rates==encoded(game.snapshot()));
        // Building completion, duplicate prevention, food retention and maintenance.
        save=fixture(game);known(save,"[\"pottery\"]");auto& city=field(save,"cities").array[0];
        field(city,"production").str="granary";field(city,"shields")=scrp::Json::uint64Value(59);field(save,"money")=scrp::Json::uint64Value(10);
        CHECK(game.restore(save,error));CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.cities()[0].buildings.count("granary") && game.cities()[0].production=="granary");
        CHECK(game.needsProductionChoice(2));
        CHECK(!game.canProduce(2,"granary") && !game.apply({Order::Production,0,0,0,"granary",2},error));
        save=game.snapshot();field(field(save,"cities").array[0],"food")=scrp::Json::uint64Value(20);
        CHECK(game.restore(save,error));CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.cities()[0].population==2 && game.cities()[0].food==17 && game.money()==8);
        CHECK(restored.restore(game.snapshot(),error));CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
        // Science buildings also multiply scientist contributions.
        save=fixture(game);known(save,"[\"alphabet\",\"writing\"]");
        field(field(save,"cities").array[0],"buildings")=parsed("[\"palace\",\"library\"]");
        field(field(save,"cities").array[0],"population")=scrp::Json::uint64Value(5);
        field(save,"trade_rates")=parsed("[0,0,10]");
        for(auto& t:field(save,"tiles").array)t.array[2].number=1;
        CHECK(game.restore(save,error));CHECK(game.cityOutput(2).trade==6 && game.cityOutput(2).science==9);
        const auto worked=game.cityOutput(2).worked;
        CHECK(worked.size()==5);
        CHECK(game.apply({Order::WorkTile,0,worked.front().first-game.cities()[0].x,worked.front().second-game.cities()[0].y,{},2},error));
        CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));
        CHECK(game.cityOutput(2).science==10); // 5 trade + 2 specialist + floor(7/2).
        // Treasury shortages remove a paid building without underflowing gold.
        save=fixture(game);known(save,"[\"pottery\"]");field(field(save,"cities").array[0],"buildings")=parsed("[\"palace\",\"granary\"]");
        CHECK(game.restore(save,error));CHECK(game.apply({Order::EndTurn},error));CHECK(game.cities()[0].buildings==std::set<std::string>{"palace"} && game.money()==60);
        // Rules and corrupt saves reject atomically.
        save=fixture(game);const auto unchanged=encoded(game.snapshot());
        for(int n=0;n<6;++n) {
            auto broken=save;
            if(n==0)known(broken,"[\"unknown_advance\"]");
            if(n==1)known(broken,"[\"pottery\",\"pottery\"]");
            if(n==2)field(field(broken,"knowledge"),"target").str="writing";
            if(n==3)field(broken,"trade_rates")=parsed("[0,4,7]");
            if(n==4)field(field(broken,"cities").array[0],"buildings")=parsed("[\"missing\"]");
            if(n==5)field(broken,"civilization").str="unknown";
            CHECK(!game.restore(broken,error));CHECK(unchanged==encoded(game.snapshot()));
        }
        for(int n=0;n<4;++n) {
            auto bad=rules.source;
            if(n==0)field(field(bad,"technologies").array[0],"requires")=parsed("[\"unknown\"]");
            if(n==1)field(field(bad,"technologies").array[0],"requires")=parsed("[\"advanced_flight\"]");
            if(n==2)field(field(bad,"units").array[0],"requires")=parsed("[\"pottery\"]");
            if(n==3)field(field(bad,"research"),"starting_technologies")=parsed("[\"writing\"]");
            Rules invalid;CHECK(!invalid.parse(bad,error));
        }
        for(const auto& c:rules.civilizations) {
            game.newGame(321,c.id);CHECK(game.civilization()==c.id && game.suggestedCityName()==c.cityNames.front());
            CHECK(game.knownTechnologies().empty());CHECK(restored.restore(game.snapshot(),error));
            CHECK(encoded(game.snapshot())==encoded(restored.snapshot()));
            CHECK(visuals.selectCivilization(c.id));
        }
        CHECK(visuals.selectCivilization("romans"));CHECK(visuals.city.background.front().palette==15);
        // Independent fixtures exercise catalog dependencies and native city formulas.
        CHECK(rules.units.size()==28 && rules.buildings.size()==45);
        save=fixture(game);J all;all.type=J::Type::Array;
        for (const auto& t:rules.technologies) if (!t.repeatable) {J id;id.type=J::Type::String;id.str=t.id;all.array.push_back(id);}
        field(field(save,"knowledge"),"known")=all;
        field(field(save,"cities").array[0],"production").str="settlers";
        field(field(save,"cities").array[0],"population")=scrp::Json::uint64Value(5);
        field(save,"money")=scrp::Json::uint64Value(10000);
        field(save,"trade_rates")=parsed("[0,0,10]");
        for (auto& t:field(save,"tiles").array) t.array[2].number=1;
        CHECK(game.restore(save,error));CHECK(game.researchCost()==409);
        CHECK(!game.canProduce(2,"militia") && game.canProduce(2,"riflemen"));
        CHECK(!game.canProduce(2,"ss_structural") && game.canResearch("future_tech"));
        CHECK(game.researchChoices()==std::vector<size_t>{size_t(rules.technology("future_tech"))});
        CHECK(!game.canProduce(2,"university") && !game.canProduce(2,"bank"));
        field(field(save,"cities").array[0],"buildings")=parsed("[\"palace\",\"library\",\"university\",\"isaac_newtons_college\",\"copernicus_observatory\",\"seti_program\"]");
        CHECK(game.restore(save,error));CHECK(game.cityOutput(2).science==24);
        CHECK(game.cityEffect(game.cities()[0],"library_bonus_divisor")==0); // Nuclear Fission expires Newton.
        known(save,"[]"); // Owned buildings may survive conquest without the owner's prerequisites.
        CHECK(game.restore(save,error));CHECK(game.cityOutput(2).science==32);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.research()==48);
        CHECK(game.cityEffect(game.cities()[0],"science_multiplier")==2); // Copernicus never expires in this executable.
        field(field(save,"knowledge"),"known")=all;
        field(field(save,"cities").array[0],"buildings")=parsed("[\"palace\"]");
        CHECK(game.restore(save,error));const auto baseShields=game.cityOutput(2).shields;
        field(field(save,"cities").array[0],"buildings")=parsed("[\"palace\",\"factory\",\"power_plant\"]");
        CHECK(game.restore(save,error));CHECK(game.cityOutput(2).shields==baseShields+2*(baseShields/2));
        field(field(save,"cities").array[0],"buildings")=parsed("[\"palace\",\"factory\",\"manufacturing_plant\",\"power_plant\"]");
        CHECK(game.restore(save,error));CHECK(game.cityOutput(2).shields==baseShields*2+baseShields/2);
        field(field(save,"cities").array[0],"buildings")=parsed("[\"palace\",\"power_plant\"]");
        CHECK(game.restore(save,error));CHECK(game.cityOutput(2).shields==baseShields);
        // Future Tech remains repeatable; Darwin's advances are selected, not automatic.
        field(save,"free_advances")=scrp::Json::uint64Value(2);
        CHECK(game.restore(save,error));CHECK(game.apply({Order::Research,0,0,0,"future_tech"},error));
        CHECK(game.futureTechnologies()==1 && game.freeAdvances()==1);
        CHECK(restored.restore(game.snapshot(),error));CHECK(restored.apply({Order::Research,0,0,0,"future_tech"},error));
        CHECK(restored.futureTechnologies()==2 && restored.freeAdvances()==0);
        CHECK(offered(restored,"future_tech"));
        // A ruleset without repeatable advances may exhaust its research catalogue.
        auto finiteSource=rules.source;
        for (auto& technology:field(finiteSource,"technologies").array) field(technology,"repeatable").boolean=false;
        Rules finite;CHECK(finite.parse(finiteSource,error));
        auto finishedSave=restored.snapshot();field(finishedSave,"rules")=finiteSource;
        Game finished(finite,limits);CHECK(finished.restore(finishedSave,error));
        CHECK(finished.researchChoices().empty());
        std::ifstream replay("tests/scenarios/research_choices_replay.json",std::ios::binary);CHECK(bool(replay));
        J script;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(replay),{}),script));
        game.newGame(1);CHECK(game.scenario(script,error));
        CHECK(game.research()>0 && game.researchTarget().empty());
        CHECK(offered(game,"writing") && !offered(game,"alphabet") && !offered(game,"literacy"));
        // Grassland shields follow the executable's coordinate pattern; pollution rounds upward.
        save=fixture(game);CHECK(game.tileYield(16,25)[1]==0 && game.tileYield(16,27)[1]==1);
        auto& dirty=field(save,"tiles").array[size_t(27)*rules.width+16];dirty.array[5].number=1;
        CHECK(game.restore(save,error));CHECK(game.tileYield(16,27)==(std::array<uint64_t,3>{1,1,0}));
        std::cout<<"FirstDawn research: "<<checks<<" checks passed\n";scrp::Vfs::unmountAll();return 0;
    } catch(const std::exception& e) {scrp::Vfs::unmountAll();std::cerr<<"Research test failure: "<<e.what()<<'\n';return 1;}
}
