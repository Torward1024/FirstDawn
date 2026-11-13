#include "game/Game.h"
#include "game/Settlement.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(x) do {++checks;if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)
J parsed(const std::string& s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J& field(J& j,const std::string& key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
size_t towns(const Game& g,int owner){return size_t(std::count_if(g.cities().begin(),g.cities().end(),[&](const City& c){return c.owner==owner;}));}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error));CHECK(limits.load(error));
    // Isolated settlement fixtures intentionally omit a viable human civilization.
    rules.civilizationLifecycle.humanDefeat=false;field(field(rules.source,"civilization_lifecycle"),"human_defeat").boolean=false;
    rules.rivalLand.enabled=false;field(field(rules.source,"rival_land"),"enabled").boolean=false;
    std::ifstream file("tests/fixtures/settlement_roaming.json");CHECK(bool(file));
    const auto oracle=parsed(std::string(std::istreambuf_iterator<char>(file),{}));
    for(const auto& row:oracle.array){SettlementRoam c;c.friendlyPenalty=row.at(2).asInt();
        c.unseen=row.at(3).asInt();c.food=row.at(4).asInt();c.occupied=row.at(5).asInt();c.emptyAhead=row.at(6).asInt()!=0;
        CHECK(settlementRoamScore(rules.rivalExpansion,c,row.at(7).asInt(),row.at(8).asInt())==row.at(9).asInt());}
    Game game(rules,limits);game.newGame(1);
    CHECK(game.scenario(parsed(R"({"setup":{"default_terrain":"grassland","explored":false,"foreign_exploration":[],
        "units":[{"id":1,"type":"militia","x":1,"y":1}],"cities":[
        {"id":20,"name":"Rival A","owner":2,"x":10,"y":20,"population":3,"production":"settlers","shields":4000,"buildings":["palace"]},
        {"id":30,"name":"Rival B","owner":3,"x":40,"y":20,"population":3,"production":"settlers","shields":4000,"buildings":["palace"]}]
    },"commands":[]})"),error));
    const auto start=game.snapshot();bool heading=false;size_t maximum=game.units().size();
    for(int turn=0;turn<100;++turn){
        Game resumed(rules,limits);CHECK(resumed.restore(game.snapshot(),error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(resumed.apply({Order::EndTurn},error));
        CHECK(encoded(game.snapshot())==encoded(resumed.snapshot()));
        maximum=std::max(maximum,game.units().size());
        for(const auto& u:game.units())if(u.owner && u.settlementHeading>=0)heading=true;
    }
    std::cout<<"Expansion towns: "<<towns(game,2)<<", "<<towns(game,3)<<" units peak "<<maximum<<'\n';
    CHECK(towns(game,2)>=3 && towns(game,3)>=3);CHECK(heading && maximum>1);
    for(size_t i=0;i<game.tiles().size();++i)CHECK(game.tiles()[i].explored==(start["tiles"].at(i).at(1).asInt()!=0));
    CHECK(game.capital()==0 && game.noticeArguments().empty());
    CHECK(!game.snapshot()["foreign_exploration"].array.empty());
    // Human map knowledge must not steer rivals or alter their own memory.
    Game fogged(rules,limits),revealed(rules,limits);CHECK(fogged.restore(start,error));auto visible=start;
    for(auto& t:field(visible,"tiles").array)t.array[1].number=1;
    CHECK(revealed.restore(visible,error));
    for(int t=0;t<12;++t){CHECK(fogged.apply({Order::EndTurn},error));CHECK(revealed.apply({Order::EndTurn},error));}
    CHECK(encoded(fogged.snapshot()["cities"])==encoded(revealed.snapshot()["cities"]));
    CHECK(encoded(fogged.snapshot()["units"])==encoded(revealed.snapshot()["units"]));
    CHECK(encoded(fogged.snapshot()["foreign_exploration"])==encoded(revealed.snapshot()["foreign_exploration"]));
    auto legacy=start;auto& source=field(legacy,"rules");source.object.erase(std::remove_if(source.object.begin(),source.object.end(),[](const auto& p){return p.first=="rival_expansion";}),source.object.end());
    legacy.object.erase(std::remove_if(legacy.object.begin(),legacy.object.end(),[](const auto& p){return p.first=="foreign_exploration";}),legacy.object.end());
    CHECK(fogged.restore(legacy,error));CHECK(towns(fogged,2)==1 && towns(fogged,3)==1);
    const auto stable=encoded(fogged.snapshot());
    auto bad=fogged.snapshot();field(bad,"foreign_exploration")=parsed(R"([{"owner":2,"cells":[999999]}])");
    CHECK(!fogged.restore(bad,error));CHECK(encoded(fogged.snapshot())==stable);
    for(const auto* invalid:{R"([{"owner":0,"cells":[]}])",R"([{"owner":2,"cells":[]},{"owner":2,"cells":[]}])",R"([{"owner":2,"cells":[],"unknown":1}])"}) {
        bad=fogged.snapshot();field(bad,"foreign_exploration")=parsed(invalid);CHECK(!fogged.restore(bad,error));CHECK(encoded(fogged.snapshot())==stable);
    }
    auto disabledRules=rules;disabledRules.rivalExpansion.enabled=false;field(field(disabledRules.source,"rival_expansion"),"enabled").boolean=false;
    Game disabled(disabledRules,limits);auto disabledState=start;field(field(disabledState,"rules"),"rival_expansion")=disabledRules.source["rival_expansion"];
    CHECK(disabled.restore(disabledState,error));
    for(int t=0;t<12;++t)CHECK(disabled.apply({Order::EndTurn},error));
    CHECK(towns(disabled,2)==1 && towns(disabled,3)==1);
    auto capped=limits;capped.cities=2;Game full(rules,capped);CHECK(full.restore(start,error));
    for(int t=0;t<8;++t)CHECK(full.apply({Order::EndTurn},error));CHECK(full.cities().size()==2);
    // Free rail movement cannot spin forever when all founding decisions are rejected.
    auto railRules=rules;railRules.rivalOpening.distanceThreshold=1000;field(field(railRules.source,"rival_opening"),"distance_threshold").number=1000;
    Game rail(railRules,limits);auto railState=start;field(railState,"rules")=railRules.source;
    for(auto& t:field(railState,"tiles").array){t.array[2].number=1;t.array[6].number=1;}
    CHECK(rail.restore(railState,error));CHECK(rail.apply({Order::EndTurn},error));CHECK(rail.cities().size()==2);
    bad=fogged.snapshot();field(bad,"foreign_exploration")=parsed(R"([{"owner":2,"cells":[1,1]}])");
    CHECK(!fogged.restore(bad,error));CHECK(encoded(fogged.snapshot())==stable);
    for(const auto* key:{"lookahead","sector","stack_limit"}) {
        auto badRules=rules.source;field(field(badRules,"rival_expansion"),key).number=0;Rules rejected;CHECK(!rejected.parse(badRules,error));
    }
    // Native ahead-domain service rejects unwrapped x=-4 at the world seam.
    // On explored grassland, N and W then tie at 16; strict ordering picks N.
    Game seam(rules,limits);seam.newGame(1);
    CHECK(seam.scenario(parsed(R"({"setup":{"default_terrain":"grassland","explored":false,"foreign_exploration":[],
        "units":[{"id":1,"type":"settlers","owner":2,"x":0,"y":20}],
        "cities":[{"id":20,"name":"Seam","owner":2,"x":0,"y":20,"production":"militia","buildings":["palace"]}]},"commands":[]})"),error));
    auto seamState=seam.snapshot();field(seamState,"units").array.front().object.emplace_back("settlement_heading",parsed("6"));
    auto memory=parsed(R"([{"owner":2,"cells":[]}])");
    for(size_t i=0;i<seam.tiles().size();++i)field(memory.array.front(),"cells").array.push_back(scrp::Json::uint64Value(i));
    field(seamState,"foreign_exploration")=std::move(memory);CHECK(seam.restore(seamState,error));
    CHECK(seam.apply({Order::EndTurn},error));CHECK(seam.unit(1) && seam.unit(1)->x==0 && seam.unit(1)->y==19);
    Game natural(rules,limits);natural.newGame(1);
    CHECK(natural.apply({Order::FoundCity,1,0,0,"Rome"},error));
    for(int turn=0;turn<100;++turn) {
        if (natural.researchTarget().empty()) {const auto choices=natural.researchChoices();if (!choices.empty()) CHECK(natural.apply({Order::Research,0,0,0,rules.technologies[choices.front()].id},error));}
        if (turn%10==0) {
            Game loaded(rules,limits);CHECK(loaded.restore(natural.snapshot(),error));
            CHECK(loaded.apply({Order::EndTurn},error));CHECK(natural.apply({Order::EndTurn},error));
            CHECK(encoded(loaded.snapshot())==encoded(natural.snapshot()));
        } else CHECK(natural.apply({Order::EndTurn},error));
    }
    size_t expanded=0;for(const auto& p:natural.participants())if(p.owner && towns(natural,p.owner)>1)++expanded;
    std::cout<<"Normal world: "<<natural.cities().size()<<" cities, "<<expanded<<" expanding rivals\n";CHECK(expanded==natural.participants().size()-1);
    bad=fogged.snapshot();field(bad,"units").array.front().object.emplace_back("settlement_heading",parsed("8"));
    CHECK(!fogged.restore(bad,error));CHECK(encoded(fogged.snapshot())==stable);
    std::cout<<"Rival expansion checks: "<<checks<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<"Expansion failure: "<<e.what()<<'\n';return 1;}}
