#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #x);} while(false)
J& field(J& v,const std::string& key) {for (auto& f:v.object) if (f.first==key) return f.second;throw std::runtime_error(key);}
void erase(J& v,const std::string& key) {v.object.erase(std::remove_if(v.object.begin(),v.object.end(),[&](const auto& f){return f.first==key;}),v.object.end());}
std::string encode(const J& v) {std::string s;CHECK(scrp::Json::stringify(v,s));return s;}

int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));
        // Measure the generated packages before settlers in earlier slots can act.
        rules.rivalOpening.enabled=false;field(field(rules.source,"rival_opening"),"enabled").boolean=false;
        // Outcomes of isolated native compensation and weighted-grant routines.
        // No executable bytes or resource files are needed by these fixtures.
        const uint32_t seeds[]={1,42,12345,0,0xffffffff};
        const WorldSettings settings[]={{1,1,1,1},{0,0,0,0},{2,2,2,2},{2,0,2,0},{0,2,0,2}};
        const char* humans[]={"romans","french","english","chinese","indians"};
        const int counts[]={7,3,7,5,7};
        const uint32_t states[]={4287138596u,3227031354u,30397576u,2975669488u,246874616u};
        const char* outcomes[]={
            "3/1:42,;3/1:16,;4/1:;2/1:25,0,;3/1:16,;3/1:17,;3/1:0,;",
            "4/1:42,31,25,;7/1:;4/1:42,0,7,;",
            "3/1:25,33,;4/1:42,;5/1:;4/1:42,;4/1:0,;3/1:31,42,;3/1:33,31,;",
            "4/2:0,;8/1:;3/2:42,31,;2/2:42,0,7,;5/1:0,17,2,;",
            "6/1:;5/1:0,;3/1:25,16,42,;2/2:0,;3/1:0,42,7,;1/2:42,33,;1/2:0,7,;"
        };
        for (int i=0;i<5;++i) {
            const auto world=prepareCivilizations(rules,seeds[i],generateWorld(rules,seeds[i],settings[i]),humans[i],counts[i]);
            const auto bonuses=evaluateStartingBonuses(rules,world);
            CHECK(bonuses.randomState==states[i]);CHECK(bonuses.packages.size()==size_t(counts[i]));
            std::string summary;size_t total=0;
            Game game(rules,limits);game.newGame(seeds[i],humans[i],2,"Player",settings[i],counts[i]);
            const auto saved=game.snapshot();
            for (const auto& package:bonuses.packages) {
                summary+=std::to_string(package.score)+"/"+std::to_string(package.settlers)+":";
                for (const auto& id:package.technologies) {
                    const auto native=std::find(rules.research.offerOrder.begin(),rules.research.offerOrder.end(),rules.technology(id));
                    summary+=std::to_string(native-rules.research.offerOrder.begin())+",";
                }
                summary+=';';total+=size_t(package.settlers);
                const auto* participant=game.participant(package.owner);CHECK(participant);
                int units=0;
                for (const auto& unit:game.units()) if (unit.owner==package.owner) {
                    ++units;CHECK(unit.x==participant->x && unit.y==participant->y);
                }
                CHECK(units==package.settlers);
                std::set<std::string> known;
                if (!package.owner) known=game.knownTechnologies();
                else for (const auto& nation:saved["foreign_knowledge"].array) if (nation["owner"].asInt()==package.owner)
                    for (const auto& id:nation["known"].array) known.insert(id.str);
                CHECK(known==std::set<std::string>(package.technologies.begin(),package.technologies.end()));
                CHECK(game.researchAdvanceCount(package.owner)==rules.research.initialCount);
            }
            CHECK(summary==outcomes[i]);CHECK(game.units().size()==total);
            CHECK(saved["random_state"].number==states[i]);CHECK(game.unit(1)->owner==0);
            CHECK(game.researchCost()==11); // Starting gifts do not raise the first research cost.
            Game loaded(rules,limits);CHECK(loaded.restore(saved,error));CHECK(encode(loaded.snapshot())==encode(saved));
            CHECK(game.apply({Order::EndTurn},error));CHECK(loaded.apply({Order::EndTurn},error));
            CHECK(encode(game.snapshot())==encode(loaded.snapshot()));
        }
        Game game(rules,limits);game.newGame(1,"",0,"",std::nullopt,1);
        CHECK(game.knownTechnologies().empty() && game.units().size()==1);
        // Unit caps include the extra settlers and reject before changing the session.
        auto capped=limits;capped.units=5;Game limited(rules,capped);
        limited.newGame(1,"",0,"",std::nullopt,1);const auto before=encode(limited.snapshot());
        bool rejected=false;try {limited.newGame(0,"chinese",0,"",settings[3],5);} catch (const std::exception&) {rejected=true;}
        CHECK(rejected && encode(limited.snapshot())==before);
        // A 0.15 save remains unchanged: compensation is never retroactively awarded.
        auto oldRules=rules;oldRules.startingBonuses.enabled=false;erase(oldRules.source,"starting_bonuses");
        erase(oldRules.source,"rival_opening");oldRules.rivalOpening.enabled=false;
        erase(oldRules.source,"city_growth");oldRules.cityGrowth.enabled=false;
        erase(oldRules.source,"rival_production");oldRules.rivalProduction.enabled=false;
        erase(oldRules.source,"rival_selection");oldRules.rivalSelection.enabled=false;
        erase(oldRules.source,"rival_strategy");oldRules.rivalStrategy.enabled=false;
        erase(oldRules.source,"rival_extended_selection");
        erase(oldRules.source,"rival_finances");
        erase(oldRules.source,"production_purchase");
        erase(oldRules.source,"finance_policy");erase(oldRules.source,"rival_research");erase(oldRules.source,"building_sale");
        Game old(oldRules,limits);old.newGame(42,"french",0,"",settings[1],3);
        auto oldSave=old.snapshot();field(oldSave,"schema_version").number=2;erase(oldSave,"starting_knowledge");
        CHECK(game.restore(oldSave,error));
        CHECK(game.units().size()==3 && game.knownTechnologies().empty());
        CHECK(game.snapshot()["random_state"].number==oldSave["random_state"].number);
        auto migrated=game.snapshot();erase(field(migrated,"rules"),"starting_bonuses");
        erase(field(migrated,"rules"),"rival_opening");
        erase(field(migrated,"rules"),"city_growth");
        erase(field(migrated,"rules"),"rival_production");
        erase(field(migrated,"rules"),"rival_selection");
        erase(field(migrated,"rules"),"rival_strategy");
        erase(field(migrated,"rules"),"rival_extended_selection");
        erase(field(migrated,"rules"),"rival_finances");
        erase(field(migrated,"rules"),"production_purchase");
        erase(field(migrated,"rules"),"finance_policy");erase(field(migrated,"rules"),"rival_research");erase(field(migrated,"rules"),"building_sale");
        erase(migrated,"starting_knowledge");field(migrated,"schema_version").number=2;CHECK(encode(migrated)==encode(oldSave));
        // A subsequent discovery counts normally, while malformed provenance rejects atomically.
        game.newGame(1);auto saved=game.snapshot();const auto unchanged=encode(saved);
        for (int i=0;i<5;++i) {
            auto bad=saved;auto& initial=field(bad,"starting_knowledge");
            if (i==0) erase(bad,"starting_knowledge");
            if (i==1) initial.array.push_back(initial.array.front());
            if (i==2) field(initial.array.front(),"known").array.front().str="fusion_power";
            if (i==3) field(initial.array.front(),"owner").number=-1;
            if (i==4) erase(bad,"setup");
            CHECK(!game.restore(bad,error));CHECK(encode(game.snapshot())==unchanged);
        }
        const auto choice=game.researchChoices().front();
        field(field(saved,"knowledge"),"target").str=rules.technologies[choice].id;
        field(saved,"research")=scrp::Json::uint64Value(game.researchCost());
        CHECK(game.restore(saved,error));CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.researchAdvanceCount()==rules.research.initialCount+1);
        // Synthetic score boundaries isolate distance wrapping and the river/grass priority.
        auto small=rules;small.width=small.height=8;small.startingBonuses.areaScores={0};
        small.startingBonuses.distances={3,6};
        GeneratedWorld fixture;fixture.randomState=99;
        fixture.terrain.assign(64,rules.terrain("plains"));fixture.regions.assign(64,0);fixture.regionSizes={64};
        fixture.civilizations={{0,1,0,3,"romans"},{2,2,6,3,"babylonians"}};
        auto score=[&](){return evaluateStartingBonuses(small,fixture).packages[0].score;};
        CHECK(score()==0);small.wrapX=false;CHECK(score()==2);
        fixture.civilizations[1].x=3;CHECK(score()==1);
        fixture.civilizations.resize(1);fixture.civilizations[0].x=3;CHECK(score()==4);
        for (int x=2;x<=4;++x) fixture.terrain[size_t(2*8+x)]=rules.terrain("grassland");
        CHECK(score()==5);
        fixture.terrain[3*8+2]=fixture.terrain[3*8+4]=rules.terrain("river");CHECK(score()==6);
        // Invalid mod settings cannot create overflow or incomplete identity tables.
        for (int i=0;i<7;++i) {
            auto bad=rules.source;auto& b=field(bad,"starting_bonuses");
            if (i==0) field(b,"area_divisor").number=0;
            if (i==1) field(b,"distances").array[1].number=5;
            if (i==2) field(b,"settler_compensation").number=5;
            if (i==3) erase(field(b,"personalities"),"romans");
            if (i==4) field(field(b,"advance_weights"),"alphabet").array[0].number=-1;
            if (i==5) field(b,"random_multiplier").number=2147483647;
            if (i==6) field(b,"area_scores").array.clear();
            Rules invalid;CHECK(!invalid.parse(bad,error));
        }
        std::cout<<"FirstDawn starting bonuses: "<<checks<<" checks passed\n";
        scrp::Vfs::unmountAll();return 0;
    } catch (const std::exception& e) {scrp::Vfs::unmountAll();std::cerr<<e.what()<<'\n';return 1;}
}
