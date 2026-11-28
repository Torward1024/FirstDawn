#include "SeaWorld.h"
#include "game/NavalPatrol.h"

using namespace fleettest;
namespace {
using Point=std::pair<int,int>;
void decisions(Rules rules,const J& reference) {
    for (const auto& row:reference["frontier"].array) {
        const auto& rolls=row["rolls"];
        size_t calls=0;
        auto draw=[&](int bound){CHECK(bound==9);return rolls.at(calls++%rolls.size()).asInt();};
        auto freeLand=[&](int x,int y){
            return std::any_of(row["land"].array.begin(),row["land"].array.end(),[&](const J& square){
                return square.at(0).asInt()==x && square.at(1).asInt()==y && !square.at(2).asInt();
            });
        };
        const auto aim=sampleNavalFrontier(rules,row["start"].at(0).asInt(),row["start"].at(1).asInt(),draw,freeLand);
        const auto& expected=row["goal"];
        CHECK(calls==size_t(row["draws"].asInt()) && bool(aim)==(expected.size()==2));
        if (aim) CHECK(*aim==Point(expected.at(0).asInt(),expected.at(1).asInt()));
    }
    for (const auto& row:reference["water_scores"].array) {
        auto n=[&](size_t i){return row.at(i).asInt();};
        SettlementRoam vicinity;
        vicinity.unseen=n(6);vicinity.occupied=n(7);vicinity.emptyAhead=n(8)!=0;
        if (n(2)) vicinity.friendlyPenalty=n(4);
        const bool seaOrObserved=n(0) || n(1);
        CHECK((seaOrObserved ? rules.rivalLand.randomBound : rules.rivalLand.unseenRandomBound)==n(11));
        CHECK(navalPatrolScore(rules.rivalLand,vicinity,seaOrObserved,n(2)!=0,n(3),n(5),n(9),n(10))==n(12));
    }
    rules.width=200;rules.height=120;rules.navalPatrol.firstRadius=rules.navalPatrol.lastRadius=5;
    const auto east=[](int bound){CHECK(bound==9);return 3;};
    const auto freeLand=[](int x,int y){return x==2 && y==110;};
    CHECK(sampleNavalFrontier(rules,197,110,east,freeLand)==Point(2,110));
    rules.wrapX=false;
    CHECK(!sampleNavalFrontier(rules,197,110,east,freeLand));
}

void cruises(const Rules& rules,const Limits& limits,const J& reference) {
    auto scene=json(R"({"setup":{"turn":10,"default_terrain":"ocean","foreign_exploration":[],"cities":[],
        "units":[{"id":1,"type":"sail","x":45,"y":30,"activity":"sentry"},
                 {"id":2,"type":"cruiser","owner":2,"x":20,"y":20}]},"commands":[]})");
    auto& setup=field(scene,"setup");
    for (const auto& row:reference["open_water"].array) {
        auto terrain=json("[]");
        for (const auto& xy:row["land"].array) {
            auto cell=json(R"({"terrain":"grassland"})");field(cell,"x")=xy.at(0);field(cell,"y")=xy.at(1);
            terrain.array.push_back(std::move(cell));
        }
        field(setup,"tiles")=std::move(terrain);
        field(setup,"random_state")=row["seed"];
        field(actor(setup,2),"x")=row["start"].at(0);field(actor(setup,2),"y")=row["start"].at(1);
        auto game=start(rules,limits,scene);advance(game);
        size_t count=0;
        for (const auto& action:game.worldActions()) if (action.actor==2) {
            const auto& step=row["steps"].at(count++);
            if (action.kind!=WorldActionKind::Move || action.x!=step.at(0).asInt() || action.y!=step.at(1).asInt())
                throw std::runtime_error("Patrol seed "+encode(row["seed"])+" step "+std::to_string(count)+": got "+
                    std::to_string(action.x)+","+std::to_string(action.y)+" expected "+encode(step));
        }
        CHECK(count==row["steps"].size());
        const auto& final=row["steps"].at(count-1);
        CHECK(game.unit(2)->patrolHeading==final.at(2).asInt());
        CHECK(encode(game.snapshot()["random_state"])==encode(final.at(3)));
    }
}

bool attacked(const Game& game,int x,int y) {
    return std::any_of(game.worldActions().begin(),game.worldActions().end(),[&](const WorldAction& action){
        return action.kind==WorldActionKind::Battle && action.actor==3 && action.x==x && action.y==y;
    });
}
void contacts(const Rules& rules,const Limits& limits,const J& reference) {
    const auto sector=json(R"({"setup":{"turn":10,"default_terrain":"ocean","cities":[],"tiles":[],
        "units":[{"id":1,"type":"sail","x":50,"y":35,"activity":"sentry"},
                 {"id":2,"owner":2,"type":"cruiser","x":20,"y":20},
                 {"id":3,"type":"sail","owner":3,"x":21,"y":20,"activity":"sentry"}]},"commands":[]})");
    for (const auto& row:reference["contacts"].array) {
        auto scene=sector;auto& setup=field(scene,"setup");
        auto n=[&](size_t i){return row.at(i).asInt();};
        auto patch=[&](int x,int y) {
            auto square=json(R"({"terrain":"grassland"})");
            field(square,"x")=number(x);field(square,"y")=number(y);field(setup,"tiles").array.push_back(square);
        };
        field(actor(setup,2),"x")=number(n(0));field(actor(setup,2),"y")=number(n(1));
        if (n(2)) {
            patch(n(0),n(1));auto port=json(R"({"id":10,"owner":2,"name":"Ur","production":"barracks"})");
            field(port,"x")=number(n(0));field(port,"y")=number(n(1));field(setup,"cities").array.push_back(port);
        }
        auto& ship=actor(setup,3);field(ship,"x")=number(n(3));field(ship,"y")=number(n(4));field(ship,"owner")=number(n(6));
        if (n(5)) {patch(n(3),n(4));field(ship,"type")=json("\"militia\"");}
        const auto game=start(rules,limits,scene,true);
        const bool danger=adjacentNavalContact(game,*game.unit(2));
        CHECK(danger==bool(n(7)) && (danger && !game.cityAt(n(0),n(1)))==bool(n(8)));
    }
}
void passage(const Rules& rules,const Limits& limits) {
    const auto scene=read("tests/scenarios/frontier_patrol.json");
    auto game=start(rules,limits,scene,true);Game restored(rules,limits);std::string error;
    auto legacy=game.snapshot();erase(field(legacy,"rules"),"naval_patrol");
    CHECK(restored.restore(legacy,error) && encode(restored.snapshot())==encode(game.snapshot()));
    advance(game);
    CHECK(game.unit(3)->patrolStation==Point(31,20) && game.unit(3)->x==24 && game.unit(3)->patrolHeading==2);
    const auto halfway=game.snapshot();CHECK(restored.restore(halfway,error));
    for (auto* branch:{&game,&restored}) {
        advance(*branch);CHECK(attacked(*branch,28,20) && !branch->unit(1) && !branch->unit(2));
        advance(*branch);CHECK(attacked(*branch,31,21) && !branch->unit(4) && !branch->unit(6));
        CHECK(!branch->unit(3)->patrolStation && !branch->unit(3)->navalStation);
    }
    CHECK(encode(game.snapshot())==encode(restored.snapshot()));
    auto bad=halfway;field(field(actor(bad,3),"patrol_station"),"x")=number(32);rejects(game,bad);
    bad=halfway;field(actor(bad,3),"patrol_heading")=number(8);rejects(game,bad);
    bad=halfway;field(actor(bad,3),"naval_station")=json(R"({"x":25,"y":20})");rejects(game,bad);
    bad=halfway;field(actor(bad,1),"patrol_heading")=number(3);rejects(game,bad);

    game=start(rules,limits,scene,true);
    CHECK(game.apply({Order::GoTo,1,31,16},error));advance(game);
    CHECK(game.unit(1)->x==31 && game.unit(1)->y==16 && game.unit(2)->transport==1);
    CHECK(game.apply({Order::Unload,1},error));CHECK(game.apply({Order::Move,2,1,0},error));
    CHECK(!game.unit(2)->transport && restored.restore(game.snapshot(),error));
    for (auto* branch:{&game,&restored}) {
        advance(*branch);CHECK(branch->apply({Order::FoundCity,2,0,0,"Ostia"},error));
        advance(*branch);CHECK(attacked(*branch,31,21) && !branch->unit(4) && !branch->unit(6));
        CHECK(branch->unit(1) && branch->cityAt(32,16) && branch->cityAt(32,16)->owner==0);
    }
    CHECK(encode(game.snapshot())==encode(restored.snapshot()));
}

void destinations(const Rules& rules,const Limits& limits) {
    auto scene=read("tests/scenarios/frontier_expedition.json");
    auto east=start(rules,limits,scene,true);advance(east);
    CHECK(east.unit(2)->voyage && east.unit(2)->voyage->x==29 && east.unit(2)->x==23);
    field(field(scene,"setup"),"random_state")=number(1);
    auto west=start(rules,limits,scene,true);advance(west);advance(west);
    CHECK(west.cityAt(17,20) && west.cityAt(17,20)->owner==2);
    auto classic=rules;classic.improvedRivalRoutes=false;
    classic.navalPatrol.firstRadius=classic.navalPatrol.lastRadius=1;
    auto missed=start(classic,limits,scene,true);advance(missed);
    CHECK(missed.unit(2)->x==20 && !missed.unit(2)->voyage && missed.unit(4)->transport==2);
    classic.improvedRivalRoutes=true;
    auto fallback=start(classic,limits,scene,true);advance(fallback);
    CHECK(fallback.unit(2)->x==18 && fallback.unit(3)->transport==0);
}
}

void testCoastalSight(const Rules&,const Limits&);
void testSentryWatch(const Rules&,const Limits&);
int main(int argc,char** argv) {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    if (argc==2 && std::string(argv[1])=="--watch") {
        testSentryWatch(rules,limits);std::cout<<"Sentry watches and mixed stack display passed\n";return 0;
    }
    if (argc==2 && std::string(argv[1])=="--sight") {
        testCoastalSight(rules,limits);std::cout<<"Coastal sighting and last reported positions passed\n";return 0;
    }
    const auto reference=read("tests/fixtures/naval_patrol.json");
    decisions(rules,reference);cruises(rules,limits,reference);contacts(rules,limits,reference);
    passage(rules,limits);destinations(rules,limits);
    std::cout<<"Naval patrol, frontier expeditions and saved passage passed\n";return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
