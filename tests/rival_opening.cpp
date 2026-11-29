#include "game/Game.h"
#include "game/Settlement.h"
#include "DevelopmentWorld.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #x);} while(false)
J& field(J& value,const std::string& key) {for (auto& p:value.object) if (p.first==key) return p.second;throw std::runtime_error(key);}
std::string encode(const J& v) {std::string s;CHECK(scrp::Json::stringify(v,s));return s;}

int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));
        rules.rivalExpansion.enabled=false;field(field(rules.source,"rival_expansion"),"enabled").boolean=false;
        // Isolate settlement paths from subsequent city growth, tested separately.
        rules.cityGrowth.enabled=false;field(field(rules.source,"city_growth"),"enabled").boolean=false;
        const auto& config=rules.rivalOpening;
        // Results from the owned executable's isolated local-settlement branch.
        // External quality/zone services were supplied; full AI turns were not.
        for (const auto& c:std::vector<std::array<int,4>>{{0,20,0,-1},{7,20,0,-1},{8,6,0,-1},
            {8,7,0,0},{12,2,0,-1},{12,3,0,0},{15,0,0,0},{15,30,1,-1}})
            CHECK(openingSettlementDecision(config,std::vector<int>(9,c[0]),c[1],c[2]!=0)==c[3]);
        for (int d=1;d<=8;++d) {
            std::vector<int> values(9,9);values[size_t(d)]=12;
            CHECK(openingSettlementDecision(config,values,10,false)==d);
        }
        CHECK(openingSettlementDecision(config,{10,12,12,11,10,9,8,7,6},10,false)==1);
        CHECK(openingSettlementDecision(config,{2,14,1,1,1,1,1,1,1},2,false,true)==0);
        CHECK(openingSettlementDecision(config,{2,14,1,1,1,1,1,1,1},2,true,true)==-1);
        CHECK(openingSettlementDecision(config,{0,15,0,0,0,0,0,0,0},20,false)==-1);
        auto altered=config;altered.minimumQuality=14;
        CHECK(openingSettlementDecision(altered,std::vector<int>(9,13),20,false)==-1);
        bool rejected=false;
        try {openingSettlementDecision(config,{15},10,false);} catch (const std::invalid_argument&) {rejected=true;}
        CHECK(rejected);

        // Final local maxima from native branch calls over five native quality maps.
        // These starts remain outside other cities' influence and foreign zones.
        struct Case {uint32_t seed;WorldSettings world;const char* human;int count;std::vector<std::array<int,3>> cities;};
        const Case cases[]={
            {1,{1,1,1,1},"romans",7,{{2,68,37},{3,52,16},{4,63,20},{5,58,36},{6,48,28},{7,71,17}}},
            {42,{0,0,0,0},"french",3,{{1,22,21},{2,21,39}}},
            {12345,{2,2,2,2},"english",7,{{1,30,24},{2,36,15},{3,65,22},{4,47,26},{5,19,12},{7,7,30}}},
            {0,{2,0,2,0},"chinese",5,{{1,35,25},{2,48,32},{3,29,35},{4,21,29}}},
            {0xffffffff,{0,2,0,2},"indians",7,{{1,58,11},{2,40,15},{3,22,29},{4,26,21},{5,39,26},{6,15,9}}}
        };
        for (const auto& test:cases) {
            Game game(rules,limits);game.newGame(test.seed,test.human,2,{},test.world,test.count);
            const auto start=game.snapshot();const auto human=*game.unit(1);
            const auto count=game.units().size()+game.cities().size();
            for (int turn=0;turn<5;++turn) {
                Game resumed(rules,limits);CHECK(resumed.restore(game.snapshot(),error));
                CHECK(game.apply({Order::EndTurn},error));CHECK(resumed.apply({Order::EndTurn},error));
                CHECK(encode(game.snapshot())==encode(resumed.snapshot()));
            }
            CHECK(game.cities().size()==test.cities.size());CHECK(game.units().size()+game.cities().size()==count);
            CHECK(game.unit(1) && game.unit(1)->x==human.x && game.unit(1)->y==human.y);
            CHECK(game.capital()==0);CHECK(game.population().citizens==0);
            for (const auto& expected:test.cities) {
                const auto* c=game.cityAt(expected[1],expected[2]);CHECK(c && c->owner==expected[0]);
                CHECK(c->population==1 && c->food==0 && c->shields==0 && c->buildings.count("palace"));
                const auto* p=game.participant(c->owner);CHECK(p);
                CHECK(c->name==rules.civilizations[size_t(rules.civilization(p->civilization))].cityNames.front());
                CHECK(game.tile(c->x,c->y)->road);CHECK(!game.tile(c->x,c->y)->explored);
            }
            for (size_t i=0;i<game.tiles().size();++i)
                CHECK(game.tiles()[i].explored==(start["tiles"].at(i).at(1).asInt()!=0));
            const auto stable=game.snapshot();
            CHECK(game.apply({Order::EndTurn},error));CHECK(game.cities().size()==test.cities.size());
            CHECK(encode(game.snapshot()["cities"])==encode(stable["cities"]));
            CHECK(game.noticeArguments().empty());
            // Public commands must not gain authority over rival units.
            for (const auto& u:game.units()) if (u.owner) {
                const auto before=encode(game.snapshot());
                CHECK(!game.apply({Order::Move,u.id,1,0},error));CHECK(encode(game.snapshot())==before);break;
            }
        }
        Game limited(rules,limits);limited.newGame(1);
        auto capped=limits;capped.cities=1;Game capGame(rules,capped);capGame.newGame(1);
        for (int n=0;n<5;++n) CHECK(capGame.apply({Order::EndTurn},error));
        CHECK(capGame.cities().size()==1);CHECK(capGame.units().size()+1==limited.units().size());
        Game threatened(rules,limits);threatened.newGame(1);auto threat=threatened.snapshot();
        CHECK(threatened.participant(2));const auto rival=*threatened.participant(2);
        field(field(threat,"units").array.front(),"x").number=rival.x-1;
        field(field(threat,"units").array.front(),"y").number=rival.y;
        CHECK(threatened.restore(threat,error));CHECK(threatened.apply({Order::EndTurn},error));
        CHECK(!threatened.cityAt(rival.x,rival.y));
        // The human still gets a palace after rival capitals already exist.
        CHECK(limited.apply({Order::EndTurn},error));CHECK(!limited.cities().empty());
        CHECK(limited.apply({Order::FoundCity,1,0,0,"Rome"},error));
        CHECK(limited.capital()!=0 && limited.cityAt(limited.participant(0)->x,limited.participant(0)->y)->owner==0);
        auto researchCap=limits;researchCap.research=1;
        Game atomic(rules,researchCap);atomic.newGame(1);
        CHECK(atomic.apply({Order::FoundCity,1,0,0,"Rome"},error));
        CHECK(atomic.apply({Order::TradeRates,0,0,0},error)); // Ensure a science yield regardless of the starting rate split.
        auto beforeTurn=atomic.snapshot();field(beforeTurn,"research")=scrp::Json::uint64Value(1);
        CHECK(atomic.restore(beforeTurn,error));const auto beforeFailure=encode(atomic.snapshot());
        CHECK(!atomic.apply({Order::EndTurn},error));CHECK(error=="notice.research_limit");
        CHECK(encode(atomic.snapshot())==beforeFailure);
        Game solo(rules,limits);solo.newGame(1,"romans",2,{},std::nullopt,1);
        CHECK(solo.apply({Order::EndTurn},error));CHECK(solo.cities().empty());
        auto disabled=rules;disabled.rivalOpening.enabled=false;
        Game frozen(disabled,limits);frozen.newGame(1);CHECK(frozen.apply({Order::EndTurn},error));CHECK(frozen.cities().empty());
        auto development=rules;useDevelopmentWorld(development);
        Game dev(development,limits);dev.newGame(1);CHECK(dev.apply({Order::EndTurn},error));CHECK(dev.cities().empty());

        // Pre-opening saves gain the new rules without regenerating their map.
        Game old(rules,limits);old.newGame(1);auto save=old.snapshot();
        auto& source=field(save,"rules");source.object.erase(std::remove_if(source.object.begin(),source.object.end(),[](const auto& p){return p.first=="rival_opening" || p.first=="city_growth" || p.first=="rival_production" || p.first=="rival_selection" || p.first=="rival_strategy" || p.first=="rival_extended_selection" || p.first=="rival_finances" || p.first=="production_purchase" || p.first=="finance_policy" || p.first=="rival_research" || p.first=="building_sale";}),source.object.end());
        Game migrated(rules,limits);CHECK(migrated.restore(save,error));
        CHECK(encode(migrated.snapshot()["tiles"])==encode(save["tiles"]));
        CHECK(migrated.apply({Order::EndTurn},error));CHECK(!migrated.cities().empty());
        auto bad=rules.source;field(field(bad,"rival_opening"),"minimum_quality").number=0;Rules parsed;
        CHECK(!parsed.parse(bad,error));
        bad=rules.source;auto& directions=field(field(bad,"rival_opening"),"directions");directions.array.push_back(directions.array.front());
        CHECK(!parsed.parse(bad,error));
        std::cout<<"Rival opening checks: "<<checks<<'\n';
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
