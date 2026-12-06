#include "DevelopmentWorld.h"
#include "game/Game.h"
#include "LegacyRules.h"
#include "game/CityMapView.h"
#include "game/CitizenRoster.h"
#include "game/TurnFlow.h"
#include "data/Visuals.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <unordered_set>

namespace {
using namespace firstdawn;using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do { ++checks;if (!(x)) throw std::runtime_error(#x); } while(false)
J& field(J& node,const char* name) {
    for (auto& item:node.object) if (item.first==name) return item.second;
    throw std::runtime_error(name);
}
void erase(J& node,const char* name) {
    node.object.erase(std::remove_if(node.object.begin(),node.object.end(),[&](const auto& item){return item.first==name;}),node.object.end());
}
void preResearch(J& save) {
    auto& rules=field(save,"rules");legacyEngineering(rules);
    erase(rules,"civilizations");erase(rules,"default_civilization");erase(save,"civilization");
    erase(rules,"technologies");erase(rules,"research");erase(rules,"buildings");
    for (const auto* key:{"governments","default_government","policies","calendar","combat","capture"}) erase(rules,key);
    for (auto& t:field(rules,"terrains").array) {
        erase(t,"defense_percent");erase(t,"shield_pattern");
        if (t["id"].asString()=="grassland" || t["id"].asString()=="river")
            { auto& value=field(field(t,"yield"),"shields");value.type=J::Type::Number;value.number=0; }
    }
    for (const auto* key:{"railroad_turns","fortress_turns","bridge_technology","railroad_technology","fortress_technology"}) erase(field(rules,"improvements"),key);
    for (const auto* key:{"capital","government","year","random_state","future_technologies","research_catchup","spaceship","built_wonders","foreign_knowledge"}) erase(save,key);
    auto& units=field(rules,"units").array;
    units.erase(std::remove_if(units.begin(),units.end(),[](const J& u){return u["id"].asString()!="settlers" && u["id"].asString()!="militia";}),units.end());
    for (auto& u:units) for (const auto* key:{"requires","obsolete_by","domain","attack","defense","fuel_turns","transport_capacity","ability","requires_wonders","military_support","ignores_walls","submarine","carrier","trireme","intercepts_air","attack_exhausts_movement"}) erase(u,key);
    erase(field(field(rules,"cities"),"economy"),"trade_rates");
    erase(save,"knowledge");erase(save,"trade_rates");
    for (auto& c:field(save,"cities").array) erase(c,"buildings");
}
J parsed(const std::string& text) { J value;CHECK(scrp::Json::parse(text,value));return value; }
std::string encoded(const J& value) { std::string text;CHECK(scrp::Json::stringify(value,text));return text; }
J fixture(Game& game,const Rules&,uint64_t population=1) {
    std::string error;game.newGame(1);CHECK(game.apply({Order::FoundCity,1,0,0,"Rome"},error));auto save=game.snapshot();
    for (auto& t:field(save,"tiles").array) { t.array[0].str="grassland";t.array[1].number=1;for(size_t i=2;i<5;++i)t.array[i].number=0; }
    field(field(save,"cities").array[0],"population")=scrp::Json::uint64Value(population);
    CHECK(game.restore(save,error));CHECK(game.population().citizens==population);return save;
}
void removeWorkers(Game& game,const Rules& rules,EntityId city=2) {
    std::string error;const auto output=game.cityOutput(city);const auto& c=*std::find_if(game.cities().begin(),game.cities().end(),[&](const City& c){return c.id==city;});
    for (const auto& p:output.worked) {
        int dx=p.first-c.x;if (rules.wrapX && dx>rules.width/2)dx-=rules.width;
        if (rules.wrapX && dx<-rules.width/2)dx+=rules.width;
        CHECK(game.apply({Order::WorkTile,0,dx,p.second-c.y,{},city},error));
    }
}
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;Visuals visuals;std::string error;
        CHECK(rules.load(error));useDevelopmentWorld(rules);auto specialistRules=rules.source;
        field(field(field(field(specialistRules,"cities"),"economy"),"center_minimum"),"trade")=scrp::Json::uint64Value(0);
        CHECK(limits.load(error));CHECK(rules.parse(specialistRules,error));
        {
            Game classic(rules,limits);fixture(classic,rules,10);removeWorkers(classic,rules);
            const auto output=classic.cityOutput(2);
            CHECK(output.specialists[0]==8 && output.specialists[1]==2 && output.luxuries==16 && output.taxes==0);
            CHECK(!classic.apply({Order::CycleSpecialist,0,0,0,{},2,8},error));
        }
        field(field(field(specialistRules,"cities"),"economy"),"productive_specialist_slots").number=0;
        CHECK(rules.parse(specialistRules,error));CHECK(visuals.load(rules,error));
        CHECK(!limits.research && rules.economy.populationPerStep==10000);
        CHECK(visuals.specialists[0].source.x==64 && visuals.citizens[0].source.x==16);
        Game game(rules,limits),restored(rules,limits);CHECK(game.population().citizens==0 && game.population().inhabitants==0);
        auto save=fixture(game,rules);CHECK(game.population().inhabitants==10000);
        const auto automatic=game.cityOutput(2);CHECK(automatic.worked.size()==1 && automatic.specialists[0]==0);
        const auto initial=encoded(game.snapshot());
        CHECK(!game.apply({Order::WorkTile,0,0,0,{},2},error));CHECK(error=="notice.tile_unavailable");
        CHECK(!game.apply({Order::WorkTile,0,2,2,{},2},error));CHECK(initial==encoded(game.snapshot()));
        CHECK(!game.apply({Order::WorkTile,0,1,0,{},2},error));CHECK(error=="notice.no_free_citizen");
        CHECK(initial==encoded(game.snapshot()));removeWorkers(game,rules);
        auto output=game.cityOutput(2);CHECK(output.worked.empty() && output.specialists[0]==1 && output.luxuries==2);
        CHECK(output.food==2 && output.consumption==2);
        const auto small=encoded(game.snapshot());CHECK(!game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));
        CHECK(error=="notice.specialist_size" && small==encoded(game.snapshot()));
        TurnFlow flow;CHECK(flow.configure(parsed("{\"confirm_end_of_turn\":false}"),error));
        flow.observe(Order::WorkTile,true,false,game);flow.observe(Order::CycleSpecialist,true,false,game);
        CHECK(!flow.shouldAdvance(game,false));
        CHECK(game.apply({Order::WorkTile,0,1,0,{},2},error));CHECK(game.cityOutput(2).food==4);
        CHECK(game.cities()[0].manualWorkers && game.turn()==0);
        CHECK(game.apply({Order::AutoWorkers,0,0,0,{},2},error));CHECK(!game.cities()[0].manualWorkers);

        save=fixture(game,rules,5);CHECK(game.population().inhabitants==150000);
        const auto p=game.cityOutput(2).worked.front();CHECK(game.apply({Order::WorkTile,0,p.first-rules.startX,p.second-rules.startY,{},2},error));
        CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));output=game.cityOutput(2);
        CHECK(output.specialists[1]==1 && output.taxes==2 && output.luxuries==0);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.money()==2 && game.research()==0 && game.population().citizens==5);
        CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));output=game.cityOutput(2);
        CHECK(output.specialists[2]==1 && output.science==2 && output.taxes==0);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.money()==2 && game.research()==2);
        CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));CHECK(game.cities()[0].specialistRoles.empty());
        CHECK(game.cityOutput(2).specialists[0]==1);
        CHECK(!game.apply({Order::CycleSpecialist,0,0,0,{},2,1},error));CHECK(error=="notice.not_specialist");

        // Two cities share a radius, but cannot double-harvest a tile or steal a manual assignment.
        save=fixture(game,rules,2);auto second=field(save,"cities").array[0];field(second,"id")=scrp::Json::uint64Value(3);
        field(second,"x").number=rules.startX+3;field(second,"planning_slot")=scrp::Json::uint64Value(1);field(save,"cities").array.push_back(second);field(save,"next_id")=scrp::Json::uint64Value(4);
        CHECK(game.restore(save,error));CHECK(game.population().citizens==4 && game.population().inhabitants==60000);
        removeWorkers(game,rules);CHECK(game.apply({Order::WorkTile,0,1,0,{},2},error));
        CHECK(!game.apply({Order::WorkTile,0,-2,0,{},3},error));CHECK(error=="notice.tile_unavailable");
        auto a=game.cityOutput(2),b=game.cityOutput(3);
        for(const auto& tile:a.worked) CHECK(std::find(b.worked.begin(),b.worked.end(),tile)==b.worked.end());
        CHECK(game.population().workers==a.worked.size()+b.worked.size());
        CHECK(restored.restore(game.snapshot(),error));CHECK(encoded(game.snapshot())==encoded(restored.snapshot()));
        auto shared=game.snapshot();auto& otherLabor=field(field(shared,"cities").array[1],"labor");
        field(otherLabor,"mode").str="manual";field(otherLabor,"tiles")=parsed("[[17,25]]");
        CHECK(!restored.restore(shared,error));CHECK(encoded(game.snapshot())==encoded(restored.snapshot()));

        // Growth adds one worker while retaining existing manual locations.
        save=fixture(game,rules);removeWorkers(game,rules);CHECK(game.apply({Order::WorkTile,0,1,0,{},2},error));
        save=game.snapshot();field(field(save,"cities").array[0],"food")=scrp::Json::uint64Value(20);CHECK(game.restore(save,error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.population().citizens==2 && game.population().inhabitants==30000);
        CHECK(game.cities()[0].workers.size()==2 && game.cities()[0].workers[0]==std::make_pair(rules.startX+1,rules.startY));
        // Settler production decreases size and repairs allocations, without duplicating citizens.
        save=game.snapshot();auto& city=field(save,"cities").array[0];field(city,"production").str="settlers";
        field(city,"shields")=scrp::Json::uint64Value(39);field(city,"food")=scrp::Json::uint64Value(0);CHECK(game.restore(save,error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.population().citizens==1 && game.cities()[0].workers.size()==1);

        // Starvation demotes roles that require a larger population.
        save=fixture(game,rules,5);removeWorkers(game,rules);CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));
        CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,1},error));CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,1},error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.population().citizens==5 && game.cities()[0].foodDeficit==8);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.population().citizens==4 && game.cities()[0].specialistRoles.empty());
        CHECK(game.cityOutput(2).specialists[0]==4 && game.population().inhabitants==100000);

        save=fixture(game,rules,5);removeWorkers(game,rules);CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));
        const auto working=game.snapshot();CHECK(restored.restore(working,error));const auto unchanged=encoded(restored.snapshot());
        for(int corruption=0;corruption<7;++corruption) {
            auto broken=working;auto& labor=field(field(broken,"cities").array[0],"labor");
            if(corruption==0) field(labor,"tiles")=parsed("[[16,25]]");
            if(corruption==1) field(labor,"tiles")=parsed("[[17,25],[17,25]]");
            if(corruption==2) field(labor,"tiles")=parsed("[[20,25]]");
            if(corruption==3) field(labor,"mode").str="automatic";
            if(corruption==4) field(field(labor,"specialists").array[0],"index")=scrp::Json::uint64Value(5);
            if(corruption==5) field(field(labor,"specialists").array[0],"type").str="unknown";
            if(corruption==6) field(labor,"specialists").array.push_back(field(labor,"specialists").array[0]);
            CHECK(!restored.restore(broken,error));CHECK(unchanged==encoded(restored.snapshot()));
        }
        Limits caps=limits;caps.money=0;Game bounded(rules,caps);CHECK(bounded.restore(working,error));
        const auto before=encoded(bounded.snapshot());CHECK(!bounded.apply({Order::EndTurn},error));CHECK(error=="notice.money_limit");CHECK(before==encoded(bounded.snapshot()));
        CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));caps=limits;caps.research=0;Game researchCap(rules,caps);
        CHECK(researchCap.restore(game.snapshot(),error));const auto researchBefore=encoded(researchCap.snapshot());
        CHECK(!researchCap.apply({Order::EndTurn},error));CHECK(error=="notice.research_limit");CHECK(researchBefore==encoded(researchCap.snapshot()));
        save=game.snapshot();field(save,"research")=scrp::Json::uint64Value(UINT64_MAX);CHECK(game.restore(save,error));
        const auto fullResearch=encoded(game.snapshot());CHECK(!game.apply({Order::EndTurn},error));
        CHECK(error=="notice.economy_overflow" && fullResearch==encoded(game.snapshot()));

        // Exact large counters and sparse roles avoid allocating an object for every resident.
        const uint64_t huge=900000000000000001ULL;save=fixture(game,rules,huge);removeWorkers(game,rules);
        CHECK(game.apply({Order::CycleSpecialist,0,0,0,{},2,huge-1},error));CHECK(game.cities()[0].specialistRoles.size()==1);
        CHECK(game.population().citizens==huge && !game.population().inhabitants);
        J roundTrip=parsed(encoded(game.snapshot()));CHECK(restored.restore(roundTrip,error));CHECK(restored.cities()[0].specialistRoles.count(huge-1));
        save=game.snapshot();field(field(save,"cities").array[0],"population")=scrp::Json::uint64Value(UINT64_MAX);
        CHECK(game.restore(save,error));CHECK(game.population().citizens==UINT64_MAX && !game.population().inhabitants);
        CHECK(game.cityOutput(2,false).specialists[0]==UINT64_MAX-1);
        const auto largest=encoded(game.snapshot());CHECK(!game.apply({Order::EndTurn},error));
        CHECK(error=="notice.economy_overflow" && largest==encoded(game.snapshot()));
        CitizenRoster roster{UINT64_MAX-10,18};roster.clamp(UINT64_MAX);CHECK(roster.visible(UINT64_MAX)>0);
        roster.page(1,UINT64_MAX);CHECK(roster.first<=UINT64_MAX-1);roster.clamp(5);CHECK(roster.first==0 && roster.visible(5)==5);

        // The preview can reach a modded radius beyond the original 5x5 area.
        auto changed=rules.source;field(field(field(changed,"cities"),"economy"),"radius").array.push_back(parsed("[5,0]"));
        Rules wide;CHECK(wide.parse(changed,error));CityMapView view(224,42,80,80,16,wide.economy.radius);
        CHECK(view.point(224,42)==std::make_pair(-2,-2));CHECK(!view.point(223,42) && !view.point(304,122));
        view.scroll(100,0);CHECK(view.point(303,74)==std::make_pair(5,0));view.scroll(-100,0);CHECK(view.point(224,42)==std::make_pair(-2,-2));
        Game hidden(wide,limits);auto hiddenSave=fixture(hidden,wide);
        field(hiddenSave,"tiles").array[size_t(wide.startY)*wide.width+wide.startX+5].array[1].number=0;
        CHECK(hidden.restore(hiddenSave,error));CHECK(!hidden.apply({Order::WorkTile,0,5,0,{},2},error));CHECK(error=="notice.tile_unavailable");

        // Matching 0.5 saves migrate; unrelated changes still reject the whole restore.
        save=fixture(game,rules);auto old=save;preResearch(old);auto& economy=field(field(field(old,"rules"),"cities"),"economy");
        for(const auto* key:{"specialists","specialist_cycle","population_per_step","productive_specialist_slots"}) erase(economy,key);
        for(auto& node:field(old,"cities").array) erase(node,"labor");
        erase(old,"research");
        erase(field(field(old,"rules"),"improvements"),"pollution_cleanup_turns");
        erase(field(field(old,"rules"),"improvements"),"pollution_yield_divisor");
        if (!restored.restore(old,error)) throw std::runtime_error(error);
        CHECK(!restored.cities()[0].manualWorkers && restored.research()==0);
        field(economy,"food_per_citizen")=scrp::Json::uint64Value(3);CHECK(!restored.restore(old,error));
        changed=rules.source;auto& cycle=field(field(field(changed,"cities"),"economy"),"specialist_cycle");cycle=parsed("[\"entertainer\",\"scientist\",\"taxman\"]");
        Rules alternate;CHECK(alternate.parse(changed,error));Game swapped(alternate,limits);fixture(swapped,alternate,5);removeWorkers(swapped,alternate);
        CHECK(swapped.apply({Order::CycleSpecialist,0,0,0,{},2,0},error));CHECK(swapped.cityOutput(2).science==2);
        cycle=parsed("[\"entertainer\",\"entertainer\",\"scientist\"]");CHECK(!alternate.parse(changed,error));
        // Numeric expectations captured from the owned executable; no assets needed.
        std::ifstream casesFile("tests/fixtures/happiness_normalization.json");CHECK(bool(casesFile));
        const auto cases=parsed(std::string(std::istreambuf_iterator<char>(casesFile),{}));
        for (const auto& row:cases.array) {
            const auto mood=normalizeMood({uint64_t(row.at(2).asInt()),uint64_t(row.at(3).asInt())},uint64_t(row.at(0).asInt()),uint64_t(row.at(1).asInt()));
            CHECK(mood.happy==uint64_t(row.at(4).asInt()) && mood.unhappy==uint64_t(row.at(5).asInt()));
        }
        const auto hugeMood=normalizeMood({UINT64_MAX,UINT64_MAX},UINT64_MAX,0);
        CHECK(hugeMood.happy==UINT64_MAX/2 && hugeMood.unhappy==UINT64_MAX/2);
        CHECK(normalizeMood({0,UINT64_MAX},UINT64_MAX,UINT64_MAX-1).unhappy==1);
        CHECK(normalizeMood({UINT64_MAX,0},UINT64_MAX,UINT64_MAX).happy==0);
        {
            Game moods(rules,limits);auto state=fixture(moods,rules,13);auto& city=field(state,"cities").array.front();
            field(state,"government").str="despotism";field(field(state,"setup"),"difficulty").number=4;
            field(city,"buildings")=parsed(R"(["palace","temple","cathedral","colosseum"])");
            field(field(state,"knowledge"),"known")=parsed(R"(["ceremonial_burial","mysticism","religion","construction"])");
            CHECK(moods.restore(state,error));const auto before=encoded(moods.snapshot());auto out=moods.cityOutput(2);
            CHECK(out.happiness[0].mood.happy==0 && out.happiness[0].mood.unhappy==11);
            CHECK(out.happiness[0].visible && !out.happiness[1].visible && out.happiness[2].visible && out.happiness[3].visible && !out.happiness[4].visible);
            CHECK(out.happiness[2].mood.unhappy==2 && out.happiness[3].mood.unhappy==2);
            CHECK(out.happy==out.happiness[4].mood.happy && out.unhappy==out.happiness[4].mood.unhappy);
            CHECK(encoded(moods.snapshot())==before);
            auto chapel=state;auto& chapelBuildings=field(field(chapel,"cities").array.front(),"buildings");
            chapelBuildings.array.push_back(parsed("\"michelangelos_chapel\""));
            CHECK(moods.restore(chapel,error));CHECK(moods.cityOutput(2).happiness[2].mood.unhappy==0);
            auto luxury=state;auto& labor=field(field(luxury,"cities").array.front(),"labor");
            field(labor,"mode").str="manual";field(labor,"tiles").array.clear();
            for (size_t i=0;i<10;++i) field(labor,"tiles").array.push_back(parsed("["+std::to_string(out.worked[i].first)+","+std::to_string(out.worked[i].second)+"]"));
            CHECK(moods.restore(luxury,error));const auto withLuxury=moods.cityOutput(2);
            CHECK(withLuxury.specialists[0]==3 && withLuxury.happiness[1].visible);
            for (const auto& step:withLuxury.happiness) CHECK(step.mood.happy+step.mood.unhappy<=10);
            field(field(luxury,"cities").array.front(),"buildings").array.push_back(parsed("\"hanging_gardens\""));
            CHECK(moods.restore(luxury,error));CHECK(moods.cityOutput(2).happiness[4].visible);
            auto oldState=state;erase(field(field(oldState,"rules"),"policies"),"rival_initial_content");
            CHECK(moods.restore(oldState,error));CHECK(encoded(moods.snapshot())==before);
            field(city,"owner").number=1;field(state,"capital")=scrp::Json::uint64Value(0);
            CHECK(moods.restore(state,error));CHECK(moods.cityOutput(2).happiness[0].mood.unhappy==10);
        }
        {
            Game captured(rules,limits);auto state=fixture(captured,rules,13);
            field(field(state,"setup"),"difficulty").number=4;
            field(state,"foreign_knowledge")=parsed("[]");
            auto& known=field(field(state,"knowledge"),"known");
            auto& buildings=field(field(state,"cities").array.front(),"buildings");
            std::ifstream file("tests/fixtures/happiness_buildings.json");CHECK(bool(file));
            const auto cases=parsed(std::string(std::istreambuf_iterator<char>(file),{}));
            for (const auto& row:cases.array) {
                const int mask=row.at(0).asInt(),knowledge=row.at(1).asInt();
                known=parsed("[]");buildings=parsed("[\"palace\"]");
                const char* technologies[]={"ceremonial_burial","mysticism","religion"};
                const char* names[]={"temple","cathedral","colosseum"};
                for (int i=0;i<3;++i) {
                    if (knowledge&(1<<i)) known.array.push_back(parsed("\""+std::string(technologies[i])+"\""));
                    if (mask&(1<<i)) buildings.array.push_back(parsed("\""+std::string(names[i])+"\""));
                }
                if (row.at(2).asInt()) buildings.array.push_back(parsed("\"oracle\""));
                if (row.at(3).asInt()) buildings.array.push_back(parsed("\"michelangelos_chapel\""));
                CHECK(captured.restore(state,error));const auto out=captured.cityOutput(2);int icons=0;
                CHECK(out.happiness[2].mood.unhappy==uint64_t(row.at(4).asInt()));
                CHECK(out.happiness[2].visible==bool(mask));
                for (const auto& id:out.happinessBuildings) for (int i=0;i<3;++i) if (id==names[i]) icons|=1<<i;
                CHECK(icons==row.at(5).asInt());
            }
            const auto modern=captured.snapshot();auto legacy=modern;
            for (auto& b:field(field(legacy,"rules"),"buildings").array) erase(b,"content_requires_knowledge");
            CHECK(captured.restore(legacy,error));CHECK(encoded(captured.snapshot())==encoded(modern));
            // A captured city's effects use its owner's discoveries, including later discoveries.
            field(field(state,"cities").array.front(),"owner").number=1;field(state,"capital")=scrp::Json::uint64Value(0);
            buildings=parsed("[\"temple\",\"cathedral\"]");known=parsed("[\"mysticism\",\"religion\"]");
            CHECK(captured.restore(state,error));CHECK(captured.cityOutput(2).happiness[2].mood.unhappy==10);
            field(state,"foreign_knowledge")=parsed(R"([{"owner":1,"known":["ceremonial_burial","mysticism","religion"]}])");
            CHECK(captured.restore(state,error));CHECK(captured.cityOutput(2).happiness[2].mood.unhappy==4);
            auto mod=rules.source;
            for (auto& b:field(mod,"buildings").array) if (b.contains("content_requires_knowledge")) field(b,"content_requires_knowledge").boolean=false;
            Rules ungated;CHECK(ungated.parse(mod,error));Game custom(ungated,limits);auto customState=fixture(custom,ungated,13);
            field(field(customState,"setup"),"difficulty").number=4;field(field(customState,"knowledge"),"known")=parsed("[]");
            field(field(customState,"cities").array.front(),"buildings")=parsed("[\"temple\",\"cathedral\"]");field(customState,"capital")=scrp::Json::uint64Value(0);
            CHECK(custom.restore(customState,error));CHECK(custom.cityOutput(2).happiness[2].mood.unhappy==6);
            auto absent=mod;for (auto& b:field(absent,"buildings").array) erase(b,"content_requires_knowledge");
            Rules optional;CHECK(optional.parse(absent,error));Game withoutFlag(optional,limits);auto optionalState=fixture(withoutFlag,optional,13);
            CHECK(withoutFlag.restore(optionalState,error));
            for (auto& b:field(mod,"buildings").array) if (b.contains("content_requires_knowledge")) field(b,"content_requires_knowledge")=parsed("1");
            CHECK(!ungated.parse(mod,error));
        }
        std::cout<<"FirstDawn population: "<<checks<<" checks passed\n";scrp::Vfs::unmountAll();return 0;
    } catch(const std::exception& e) {scrp::Vfs::unmountAll();std::cerr<<"Population test failure: "<<e.what()<<'\n';return 1;}
}
