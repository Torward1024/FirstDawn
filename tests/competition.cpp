#include "game/Startup.h"
#include "data/Visuals.h"
#include "scrp/Vfs.h"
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
        // Keep the identity/placement oracle independent of subsequent compensation.
        rules.startingBonuses.enabled=false;field(field(rules.source,"starting_bonuses"),"enabled").boolean=false;
        rules.rivalOpening.enabled=false;field(field(rules.source,"rival_opening"),"enabled").boolean=false;
        // Isolated native identity rejection draws and placement, after the polar pass.
        // Public fixtures contain outcomes only; no original executable is required.
        const uint32_t seeds[]={1,42,12345,0,0xffffffff};
        const WorldSettings settings[]={{1,1,1,1},{0,0,0,0},{2,2,2,2},{2,0,2,0},{0,2,0,2}};
        const char* humans[]={"romans","french","english","chinese","indians"};
        const int counts[]={7,3,7,5,7};
        const uint32_t states[]={2825940165u,4091001741u,3564127677u,467098175u,510928291u};
        const char* expected[]={
            "romans:45,39;babylonians:68,37;germans:52,14;egyptians:63,20;americans:57,38;greeks:47,27;mongols:71,18;",
            "romans:22,21;babylonians:21,39;french:61,38;",
            "russians:29,23;babylonians:35,16;germans:66,23;aztecs:47,26;americans:19,12;english:22,32;mongols:8,30;",
            "romans:34,25;zulus:48,32;germans:28,36;aztecs:19,30;chinese:36,15;",
            "russians:60,13;babylonians:41,15;germans:22,29;aztecs:27,21;americans:39,26;greeks:15,9;indians:18,16;"
        };
        for (int i=0;i<5;++i) {
            const auto world=prepareCivilizations(rules,seeds[i],generateWorld(rules,seeds[i],settings[i]),humans[i],counts[i]);
            std::string roster;
            for (const auto& c:world.civilizations) roster+=c.civilization+":"+std::to_string(c.x)+","+std::to_string(c.y)+";";
            CHECK(roster==expected[i]);CHECK(world.randomState==states[i]);
            Game game(rules,limits);game.newGame(seeds[i],humans[i],2,"Player",settings[i],counts[i]);
            CHECK(game.competition()==counts[i] && game.units().size()==size_t(counts[i]));
            CHECK(game.participant(0) && game.participant(0)->civilization==humans[i]);
            CHECK(game.unit(1)->owner==0 && game.unit(1)->x==world.startX && game.unit(1)->y==world.startY);
            CHECK(game.snapshot()["random_state"].number==states[i]);
            for (const auto& unit:game.units()) {
                const auto* p=game.participant(unit.owner);
                CHECK(p && p->x==unit.x && p->y==unit.y);
                CHECK(game.rules().terrains[size_t(game.tile(unit.x,unit.y)->terrain)].land);
            }
            const auto saved=game.snapshot();
            Game loaded(rules,limits);CHECK(loaded.restore(saved,error));CHECK(encode(loaded.snapshot())==encode(saved));
            CHECK(game.apply({Order::EndTurn},error));CHECK(loaded.apply({Order::EndTurn},error));
            CHECK(encode(loaded.snapshot())==encode(game.snapshot()));
        }
        Game game(rules,limits);game.newGame(1);
        const auto before=encode(game.snapshot());
        for (int count:{0,8,-2}) {
            bool failed=false;try {game.newGame(1,"romans",0,"",std::nullopt,count);} catch (const std::exception&) {failed=true;}
            CHECK(failed && encode(game.snapshot())==before);
        }
        bool unavailable=false;try {game.newGame(1,"greeks",0,"",std::nullopt,3);} catch (const std::exception&) {unavailable=true;}
        CHECK(unavailable && encode(game.snapshot())==before);
        for (int i=0;i<8;++i) {
            auto bad=game.snapshot();auto& setup=field(bad,"setup");auto& players=field(setup,"participants");
            if (i==0) field(setup,"competition").number=0;
            if (i==1) field(players.array[1],"owner").number=0;
            if (i==2) field(players.array[0],"civilization").str="russians";
            if (i==3) field(players.array[1],"slot").number=1;
            if (i==4) field(players.array[1],"x").number=80;
            if (i==5) players.array.erase(players.array.begin());
            if (i==6) field(setup,"competition").number=3;
            if (i==7) erase(setup,"participants");
            CHECK(!game.restore(bad,error));CHECK(encode(game.snapshot())==before);
        }
        auto capped=limits;capped.units=1;Game limited(rules,capped);
        limited.newGame(1,"romans",0,"",std::nullopt,1);const auto single=encode(limited.snapshot());
        bool limitedStart=false;try {limited.newGame(1);} catch (const std::exception&) {limitedStart=true;}
        CHECK(limitedStart && encode(limited.snapshot())==single);
        // Migration does not fabricate rivals in an existing 0.14 world.
        auto old=limited.snapshot();erase(field(old,"rules"),"competition");
        erase(field(old,"rules"),"starting_bonuses");
        erase(field(old,"rules"),"rival_opening");
        erase(field(old,"rules"),"city_growth");
        erase(field(old,"rules"),"rival_production");
        erase(field(old,"rules"),"rival_selection");
        erase(field(old,"rules"),"rival_strategy");
        erase(field(old,"rules"),"rival_extended_selection");
        erase(field(old,"rules"),"rival_finances");
        erase(field(old,"rules"),"production_purchase");
        erase(field(old,"rules"),"finance_policy");erase(field(old,"rules"),"rival_research");erase(field(old,"rules"),"building_sale");
        erase(field(old,"setup"),"competition");erase(field(old,"setup"),"participants");
        CHECK(game.restore(old,error));CHECK(game.competition()==1 && game.participants().empty() && game.units().size()==1);
        CHECK(encode(game.snapshot()["tiles"])==encode(old["tiles"]));
        CHECK(game.snapshot()["random_state"].number==old["random_state"].number);
        // Tiny and extended worlds terminate and never place opposing units on one cell.
        for (const auto& size:std::vector<std::pair<int,int>>{{8,8},{120,75},{160,100}}) {
            game.newGame(1,"romans",0,"",WorldSettings{1,1,1,1,size.first,size.second},7);
            CHECK(game.participant(0));
            for (size_t a=0;a<game.units().size();++a) for (size_t b=0;b<a;++b)
                CHECK(game.units()[a].x!=game.units()[b].x || game.units()[a].y!=game.units()[b].y);
        }
        Startup menu;menu.begin(game,false);menu.step=Startup::Step::Competition;
        menu.selected=4;menu.choose(rules,limits);
        CHECK(menu.competition==3 && menu.rows(rules)==6);
        const auto choices=menu.civilizationChoices(rules);
        for (size_t c:choices) CHECK(rules.competition.slot(rules.civilizations[c].id)<=3);
        menu.selected=5;menu.choose(rules,limits);CHECK(menu.leader=="Napoleon");
        menu.back();CHECK(menu.step==Startup::Step::Civilization && menu.selected==5);
        menu.back();CHECK(menu.step==Startup::Step::Competition && menu.selected==4);
        Visuals visuals;CHECK(visuals.load(rules,error));
        CHECK(visuals.civilizationAtlases.size()==rules.civilizations.size()+1 && visuals.civilizationAtlases.count("barbarians"));
        for (const auto& civ:rules.civilizations) {
            CHECK(visuals.selectCivilization(civ.id));
            CHECK(visuals.civilizationAtlases.at(civ.id).count("civ1_units")==1);
        }
        for (int i=0;i<5;++i) {
            auto bad=rules.source;auto& config=field(bad,"competition");
            if (i==0) field(config,"distance_relaxation").number=0;
            if (i==1) field(config,"slots").array[1].array[0].str="romans";
            if (i==2) field(config,"choices").array[0].number=8;
            if (i==3) field(config,"default_count").number=1;
            if (i==4) field(config,"rival_attempts").number=0;
            Rules rejected;CHECK(!rejected.parse(bad,error));
        }
        std::cout<<"FirstDawn competition: "<<checks<<" checks passed\n";
        scrp::Vfs::unmountAll();return 0;
    } catch (const std::exception& e) {scrp::Vfs::unmountAll();std::cerr<<e.what()<<'\n';return 1;}
}
