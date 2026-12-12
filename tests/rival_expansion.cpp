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
J fixture(const char* path) {
    std::ifstream file(path);CHECK(bool(file));return parsed(std::string(std::istreambuf_iterator<char>(file),{}));
}
J engineeringTile(int x,int y,const J& terrain,int flags) {
    auto tile=parsed(R"({"x":0,"y":0,"terrain":"","irrigation":false,"mine":false,"road":false,"railroad":false,"pollution":false})");
    field(tile,"x").number=x;field(tile,"y").number=y;field(tile,"terrain")=terrain;
    for (const auto& entry:std::initializer_list<std::pair<const char*,int>>{
            {"irrigation",2},{"mine",4},{"road",8},{"railroad",16},{"pollution",64}})
        field(tile,entry.first).boolean=(flags&entry.second)!=0;
    return tile;
}
void nativeEngineering(Rules rules,const Limits& limits) {
    // As in the DOS probes, keep the city size and strategic posture fixed.
    rules.cityGrowth.enabled=false;field(field(rules.source,"city_growth"),"enabled").boolean=false;
    rules.rivalStrategy.enabled=false;field(field(rules.source,"rival_strategy"),"enabled").boolean=false;
    CHECK(rules.rivalSelection.strategy!=5);
    std::string error;
    const auto cases=fixture("tests/fixtures/rival_engineering.json");
    for (const auto& c:cases.array) {
        try {
            rules.rivalSelection.strategy=c["posture"].asInt();
            field(field(field(rules.source,"rival_selection"),"weights"),"strategy").number=rules.rivalSelection.strategy;
            Game game(rules,limits);
            game.newGame(c.contains("seed") ? c["seed"].asInt() : 1,"romans",-1,{},std::nullopt,3);
            auto script=parsed(R"({"setup":{"turn":10,"year":-3500,"default_terrain":"tundra",
                "tiles":[],"units":[{"id":1,"type":"settlers","owner":2,"x":20,"y":20},{"id":2,"type":"settlers","x":2,"y":4}],
                "cities":[{"id":20,"name":"Ur","owner":2,"x":19,"y":20,"population":3,"production":"barracks"},
                {"id":30,"name":"Outpost","owner":2,"x":45,"y":32,"production":"barracks"}],
                "foreign_knowledge":[{"owner":2,"known":[]}]},"commands":[]})");
            auto& setup=field(script,"setup");auto& tiles=field(setup,"tiles").array;auto& town=field(setup,"cities").array.front();
            if (c.contains("turn")) field(setup,"turn")=c["turn"];
            const int cx=20+c["city"].at(0).asInt(),cy=20+c["city"].at(1).asInt();
            field(town,"x").number=cx;field(town,"y").number=cy;
            if (c.contains("population")) field(town,"population")=c["population"];
            if (c.contains("city_owner")) field(town,"owner")=c["city_owner"];
            bool cityTile=false;
            for (const auto& t:c["tiles"].array) {
                const int x=20+t.at(0).asInt(),y=20+t.at(1).asInt();
                const bool center=x==cx && y==cy;cityTile|=center;
                tiles.push_back(engineeringTile(x,y,t.at(2),t.at(3).asInt()|(center ? 8 : 0)));
            }
            if (!cityTile) tiles.push_back(engineeringTile(cx,cy,setup["default_terrain"],8));
            const std::map<int,std::string> technologies{{5,"monarchy"},{19,"bridge_building"},{49,"rail_road"}};
            for (const auto& t:c["techs"].array) {
                auto id=parsed(R"("")");id.str=technologies.at(t.asInt());field(field(setup,"foreign_knowledge").array.front(),"known").array.push_back(id);
            }
            for (const auto& p:c["occupied"].array) {
                auto unit=parsed(R"({"id":3,"owner":2,"type":"militia","activity":"fortified","x":0,"y":0})");
                field(unit,"x").number=20+p.at(0).asInt();field(unit,"y").number=20+p.at(1).asInt();
                field(setup,"units").array.push_back(unit);
            }
            if (!game.scenario(script,error)) throw std::runtime_error(error);
            for (const auto& step:c["trace"].array) {
                if (!game.apply({Order::EndTurn},error)) throw std::runtime_error(error);
                const auto* u=game.unit(1);CHECK(u);const auto command=step.at(0).asString();
                if (command=="pass") {CHECK(u->activity!=Activity::Working);continue;}
                CHECK(u->x==20+step.at(1).asInt() && u->y==20+step.at(2).asInt());
                if (command=="move") {CHECK(u->activity==Activity::Active);continue;}
                const auto& t=*game.tile(u->x,u->y);const auto& terrain=rules.terrains[size_t(t.terrain)];
                const int flags=(game.cityAt(u->x,u->y) ? 1 : 0)+2*t.irrigation+4*t.mine+8*t.road+16*t.railroad+64*t.pollution;
                CHECK(flags==step.at(4).asInt());
                CHECK(u->moves==step.at(5).asInt());
                const auto count=step.at(3).asInt();
                if (!count) {CHECK(u->activity==Activity::Active && u->work==Work::None);continue;}
                const auto work=command=="i" ? Work::Irrigation : command=="m" ? Work::Mine :
                    command=="p" ? Work::Pollution : t.road ? Work::Railroad : Work::Road;
                const auto duration=work==Work::Pollution ? rules.improvements.pollutionCleanup.turns :
                    work==Work::Railroad ? rules.improvements.railroad.turns*terrain.movement : terrain.work[size_t(work)-1].turns;
                CHECK(u->activity==Activity::Working && u->work==work && u->workRemaining+count==duration);
                // The next turn is played from the saved state, including the worker counter.
                const auto saved=game.snapshot();if (!game.restore(saved,error)) throw std::runtime_error(error);
            }
        } catch (const std::exception& e) {throw std::runtime_error(c["name"].str+": "+e.what());}
    }
    const auto yields=fixture("tests/fixtures/tile_shields.json");
    for (int seed:{1,8}) {
        Game game(rules,limits);game.newGame(seed,"romans");
        for (const auto& row:yields.array) if (row.at(1).asInt()==seed) {
            const int x=row.at(2).asInt(),y=row.at(3).asInt();
            auto script=parsed(R"({"setup":{"tiles":[],"cities":[],"units":[]},"commands":[]})");
            field(field(script,"setup"),"tiles").array.push_back(engineeringTile(x,y,row.at(0),row.at(4).asInt()));
            if (!game.scenario(script,error)) throw std::runtime_error(error);
            if (game.tileYield(x,y)[1]!=uint64_t(row.at(5).asInt())) throw std::runtime_error("Shield yield: "+encoded(row));
        }
    }
}
void engineeringCheckpoint(const Rules& rules,const Limits& limits) {
    auto erase=[](J& node,const char* key) {
        node.object.erase(std::remove_if(node.object.begin(),node.object.end(),[&](const auto& f){return f.first==key;}),node.object.end());
    };
    auto script=fixture("tests/scenarios/rival_engineering.json");field(script,"commands")=parsed("[]");erase(script,"expect");
    auto& units=field(field(script,"setup"),"units").array;
    units.front().object.emplace_back("roster_slot",parsed("1"));
    units.push_back(parsed(R"({"id":3,"owner":2,"type":"militia","activity":"fortified","x":10,"y":4,"roster_slot":0})"));
    for (int guardSlot:{0,2}) {
        field(units.back(),"roster_slot").number=guardSlot;
        Game game(rules,limits),loaded(rules,limits);std::string error;
        game.newGame(1,"romans",-1,{},std::nullopt,3);CHECK(game.scenario(script,error));
        auto old=game.snapshot();auto& oldRules=field(old,"rules");erase(field(oldRules,"rival_expansion"),"engineering");
        for (auto& t:field(oldRules,"terrains").array) {erase(t,"special_shields");erase(t,"shield_mask_excludes");}
        CHECK(loaded.restore(old,error));CHECK(encoded(loaded.snapshot())==encoded(game.snapshot()));
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.unit(1)->workRemaining==4);
        auto position=game.snapshot();CHECK(game.unit(3));
        for (auto& node:field(position,"units").array) if (node["id"].str=="2") {
            field(node,"x").number=game.unit(3)->x-1;field(node,"y").number=game.unit(3)->y;
        }
        CHECK(game.restore(position,error));CHECK(game.unit(2)->x==game.unit(3)->x-1 && game.unit(2)->y==game.unit(3)->y);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.audience().owner==2);
        const auto paused=game.snapshot();
        const auto* worker=game.unit(1);CHECK(worker->workRemaining==(guardSlot==0 ? 4u : 3u));
        CHECK(worker->moves==(guardSlot==0 ? game.unitMovement(*worker) : 0));
        if (!loaded.restore(paused,error)) throw std::runtime_error(error);
        auto invalid=paused;
        for (auto& node:field(invalid,"units").array) if (node["id"].str=="1") field(node,"moves").number=1;
        CHECK(!loaded.restore(invalid,error));CHECK(encoded(loaded.snapshot())==encoded(paused));
        for (auto* path:{&game,&loaded}) {
            CHECK(path->apply({Order::Audience,0,2,0,"decline"},error));
            CHECK(path->unit(1)->workRemaining==3 && path->unit(1)->moves==0);
        }
        CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    }
    auto invalid=rules.source;field(field(field(invalid,"rival_expansion"),"engineering"),"search_distance").number=3;
    Rules rejected;std::string error;CHECK(!rejected.parse(invalid,error));
}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error));CHECK(limits.load(error));
    nativeEngineering(rules,limits);
    engineeringCheckpoint(rules,limits);
    // Isolated settlement fixtures intentionally omit a viable human civilization.
    rules.civilizationLifecycle.humanDefeat=false;field(field(rules.source,"civilization_lifecycle"),"human_defeat").boolean=false;
    std::ifstream file("tests/fixtures/settlement_roaming.json");CHECK(bool(file));
    const auto oracle=parsed(std::string(std::istreambuf_iterator<char>(file),{}));
    for(const auto& row:oracle.array){SettlementRoam c;c.friendlyPenalty=row.at(2).asInt();
        c.unseen=row.at(3).asInt();c.food=row.at(4).asInt();c.occupied=row.at(5).asInt();c.emptyAhead=row.at(6).asInt()!=0;
        CHECK(settlementRoamScore(rules.rivalExpansion,c,row.at(7).asInt(),row.at(8).asInt())==row.at(9).asInt());}
    Game founder(rules,limits);founder.newGame(1);
    CHECK(founder.scenario(parsed(R"({"setup":{"default_terrain":"grassland","units":[
        {"id":1,"type":"militia","x":2,"y":2},{"id":2,"type":"settlers","owner":2,"x":30,"y":20}],
        "cities":[{"id":10,"name":"Home","owner":2,"x":10,"y":20,"population":2}]},"commands":[]})"),error));
    auto directed=founder.snapshot();
    for (auto& unit:field(directed,"units").array) if (unit["owner"].asInt()==2)
        unit.object.emplace_back("land_destination",parsed(R"({"field":true,"x":50,"y":20})"));
    Game marching(rules,limits);CHECK(marching.restore(directed,error));
    CHECK(founder.apply({Order::EndTurn},error));CHECK(marching.apply({Order::EndTurn},error));
    CHECK(founder.cityAt(30,20) && marching.cityAt(30,20) && marching.cityAt(30,20)->owner==2);
    rules.rivalLand.enabled=false;field(field(rules.source,"rival_land"),"enabled").boolean=false;
    Game game(rules,limits);game.newGame(1);
    CHECK(game.scenario(parsed(R"({"setup":{"default_terrain":"grassland","explored":false,"foreign_exploration":[],
        "tiles":[{"x":11,"y":20,"terrain":"grassland","road":true,"irrigation":true},
                 {"x":40,"y":20,"terrain":"grassland","road":true,"irrigation":true}],
        "units":[{"id":1,"type":"militia","x":1,"y":1}],"cities":[
        {"id":20,"name":"Rival A","owner":2,"x":11,"y":20,"population":3,"production":"settlers","shields":4000,"buildings":["palace"]},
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
    for(int t=0;t<8;++t) CHECK(full.apply({Order::EndTurn},error));
    CHECK(full.cities().size()==2);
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
    // A mercenary can grow the roster while the rival settler is still moving.
    auto village=seamState;village.object.emplace_back("tribal_huts",parsed("[1520]"));
    field(village,"random_state")=parsed("1");CHECK(seam.restore(village,error));
    CHECK(seam.hasHut(0,19) && seam.apply({Order::EndTurn},error) && !seam.hasHut(0,19));
    CHECK(seam.unit(1)->x==0 && seam.unit(1)->y==19 && seam.unit(1)->settlementHeading==0);
    CHECK(seam.units().size()==2 && seam.units().back().owner==2 && seam.units().back().home==20);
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
