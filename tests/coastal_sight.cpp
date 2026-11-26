#include "SeaWorld.h"
#include "game/CoastalSight.h"

using namespace fleettest;
namespace {
void decisions(const Rules& rules,const J& reference) {
    auto square=[](const J& name){return CoastSquare{name.str=="water",name.str=="port"};};
    for (const auto& row:reference["contacts"].array) {
        const auto& mover=rules.units.at(size_t(rules.unit(row.at(0).str)));
        const auto& other=rules.units.at(size_t(rules.unit(row.at(1).str)));
        const int dx=row.at(2).asInt(),dy=row.at(3).asInt(),distance=std::max(std::abs(dx),std::abs(dy));
        const auto from=square(row.at(4)),to=square(row.at(5));
        const auto contact=coastalContact(mover,from,other,to,distance,row.at(6).boolean);
        const bool city=to.city && coastalCitySees(mover,distance,row.at(7).asInt()==3,true);
        CHECK(contact.seesOther==row.at(8).boolean && (city || contact.seenByOther)==row.at(9).boolean);
        const auto& reports=row.at(10);
        CHECK(reports.size()==size_t(contact.reportOther)+size_t(contact.reportMover));
        for (const auto& message:reports.array) {
            const bool outbound=message.at(0).asInt()==2;
            CHECK(outbound ? contact.reportOther : contact.reportMover);
            CHECK(message.at(1).asInt()==(outbound ? (dx+80)%80 : 0));
            CHECK(message.at(2).asInt()==(outbound ? 20+dy : 20));
            CHECK(message.at(3).asInt()==rules.coastalSight.reportPriority);
        }
    }
    for (const auto& row:reference["orders"].array) {
        const auto& u=row.at(0);std::vector<LandMission> tasks;
        for (const auto& v:row.at(1).array) tasks.push_back({v.at(0).asInt(),v.at(1).asInt(),v.at(2).asInt(),v.at(3).asInt(),v.at(4).asInt(),uint64_t(v.at(5).asInt())});
        CHECK(selectLandMission(rules.rivalMissions,tasks,u.at(0).asInt(),80,true,u.at(1).asInt(),u.at(2).asInt(),
            u.at(3).asInt(),u.at(4).asInt(),u.at(5).asInt()!=0,u.at(6).asInt()!=0)==row.at(2).asInt());
    }
}

void crossing(const Rules& rules,const Limits& limits,const J& reference) {
    const auto scene=read("tests/scenarios/coastal_lookout.json");auto game=start(rules,limits,scene,true);
    Game restored(rules,limits);std::string error;
    auto legacy=game.snapshot();erase(field(legacy,"rules"),"coastal_sight");
    for (auto& u:field(legacy,"units").array) erase(u,"seen_by");
    CHECK(restored.restore(legacy,error) && encode(restored.snapshot())==encode(game.snapshot()));
    CHECK(!game.seesUnit(2,*game.unit(1)) && !game.seesUnit(0,*game.unit(3)));
    for (const auto& row:reference["crossing"].array) {
        const auto* ship=game.unit(1);const int x=row.at(0).asInt(),y=row.at(1).asInt();
        CHECK(game.apply({Order::Move,1,x-ship->x,y-ship->y},error));
        for (auto [id,column]:{std::pair{1,2},std::pair{3,3},std::pair{4,4}}) {
            int mask=0;for (int owner:game.unit(id)->seenBy) mask|=1<<(owner ? owner : 1);
            CHECK(mask==row.at(column).asInt());
        }
        const auto saved=game.snapshot();const auto& requests=saved["garrison_requests"];
        CHECK(requests.size()==row.at(5).size()+row.at(6).size());
        const auto& task=requests.at(0);const auto& original=row.at(5).at(0);
        CHECK(task["owner"].asInt()==2 && task["sighting"].boolean && task["x"].asInt()==original.at(0).asInt() &&
            task["y"].asInt()==original.at(1).asInt() && task["role"].asInt()==original.at(2).asInt() && task["priority"].asInt()==original.at(3).asInt());
        CHECK(!game.seesUnit(2,*game.unit(2)) && restored.restore(saved,error));
        CHECK(encode(restored.snapshot())==encode(saved));
    }
    CHECK(game.seesUnit(3,*game.unit(1)) && !game.seesUnit(2,*game.unit(1)));
    auto bad=game.snapshot();field(actor(bad,1),"seen_by")=json("[2,2]");rejects(restored,bad);
    field(actor(bad,1),"seen_by")=json("[0]");rejects(restored,bad);
    field(actor(bad,1),"seen_by")=json("[999]");rejects(restored,bad);
    bad=game.snapshot();field(actor(bad,2),"seen_by")=json("[0]");rejects(restored,bad);
    bad=game.snapshot();field(actor(bad,5),"following_report")=json("true");rejects(restored,bad);
    bad=game.snapshot();field(field(bad,"garrison_requests").array.front(),"sighting")=json("false");rejects(restored,bad);
    advance(game);advance(restored);CHECK(encode(restored.snapshot())==encode(game.snapshot()));
    const auto* cruiser=game.unit(5);
    CHECK(cruiser->x==26 && cruiser->y==22 && cruiser->followingReport && cruiser->navalStation==std::make_pair(32,22));
    CHECK(restored.restore(game.snapshot(),error));advance(game);advance(restored);
    CHECK(game.unit(5)->x==32 && game.unit(5)->y==22 && !game.seesUnit(2,*game.unit(1)) && game.unit(2)->transport==1);
    CHECK(encode(game.snapshot())==encode(restored.snapshot()));

    game=start(rules,limits,scene,true);CHECK(game.apply({Order::Move,1,0,-1},error));advance(game);
    CHECK(!game.unit(1) && !game.unit(2) && game.unit(3) && !game.unit(5)->followingReport);
    CHECK(std::any_of(game.worldActions().begin(),game.worldActions().end(),[](const WorldAction& a){
        return a.kind==WorldActionKind::Battle && a.actor==3 && a.x==32 && a.y==22 && a.visible;
    }));

    auto classic=rules;classic.improvedRivalRoutes=false;
    auto battle=start(classic,limits,scene,true);CHECK(battle.apply({Order::Move,1,0,-1},error));advance(battle);
    CHECK(!battle.unit(1) && battle.unit(5)->followingReport && battle.unit(5)->navalStation==std::make_pair(32,22));
}

void stationary(const Rules& rules,const Limits& limits) {
    auto scene=json(R"({"setup":{"default_terrain":"ocean","cities":[],"units":[
        {"id":1,"type":"cruiser","x":10,"y":20},{"id":2,"owner":2,"type":"sail","x":12,"y":20,"activity":"sentry"}]},"commands":[]})");
    auto game=start(rules,limits,scene,true);std::string error;
    CHECK(game.seesUnit(0,*game.unit(2)));
    for (int i=0;i<3;++i) CHECK(game.apply({Order::Move,1,-1,0},error));
    CHECK(!game.tile(12,20)->visible && game.seesUnit(0,*game.unit(2)));
    Game copy(rules,limits);CHECK(copy.restore(game.snapshot(),error) && copy.seesUnit(0,*copy.unit(2)));
    auto& target=actor(field(scene,"setup"),2);field(target,"type")=json("\"submarine\"");
    game=start(rules,limits,scene,true);CHECK(game.tile(12,20)->visible && !game.seesUnit(0,*game.unit(2)));
    CHECK(game.apply({Order::Move,1,1,0},error) && game.seesUnit(0,*game.unit(2)));
}

void harborAudience(const Rules& rules,const Limits& limits) {
    auto scene=json(R"({"setup":{"default_terrain":"grassland","cities":[
        {"id":10,"name":"Ur","owner":2,"x":10,"y":20,"production":"barracks"}],"units":[
        {"id":1,"type":"militia","x":8,"y":20},{"id":2,"owner":2,"type":"sail","x":10,"y":20,"activity":"sentry"}]},"commands":[]})");
    auto game=start(rules,limits,scene,true);std::string error;CHECK(game.apply({Order::Move,1,1,0},error));
    CHECK(game.audience().owner==2);Game restored(rules,limits);CHECK(restored.restore(game.snapshot(),error));
    CHECK(restored.apply({Order::Audience,0,2,0,"decline"},error) && restored.audience().owner<0);
    field(actor(field(scene,"setup"),2),"type")=json("\"fighter\"");game=start(rules,limits,scene,true);
    CHECK(game.apply({Order::Move,1,1,0},error) && game.audience().owner<0);
    auto& garrison=field(field(scene,"setup"),"units");
    garrison.array.push_back(json(R"({"id":3,"owner":2,"type":"sail","x":10,"y":20,"roster_slot":3})"));
    game=start(rules,limits,scene,true);CHECK(game.apply({Order::Move,1,1,0},error) && game.audience().owner<0);
    field(garrison.array[1],"roster_slot")=number(4);
    game=start(rules,limits,scene,true);CHECK(game.apply({Order::Move,1,1,0},error) && game.audience().owner==2);
}

void headland(const Rules& rules,const Limits& limits) {
    auto scene=read("tests/scenarios/coastal_lookout.json");
    auto& setup=field(scene,"setup");
    field(setup,"terrain_rectangles").array.push_back(json(R"({"terrain":"mountains","x":26,"y":0,"width":2,"height":25})"));
    auto game=start(rules,limits,scene,true);std::string error;
    CHECK(game.apply({Order::Move,1,0,-1},error));
    for (int i=0;i<3;++i) CHECK(game.apply({Order::Move,1,1,0},error));
    bool rounded=false,reached=false;
    Game loaded(rules,limits);
    for (int turn=0;turn<3 && !reached;++turn) {
        CHECK(loaded.restore(game.snapshot(),error));advance(game);advance(loaded);
        CHECK(encode(game.snapshot())==encode(loaded.snapshot()));
        for (const auto& a:game.worldActions()) if (a.actor==5 && a.kind==WorldActionKind::Move) {
            CHECK(!rules.terrains[size_t(game.tile(a.x,a.y)->terrain)].land);
            if (a.x==26 || a.x==27) {CHECK(a.y>=25);rounded=true;}
            if (a.x==32 && a.y==22) reached=true;
        }
    }
    CHECK(rounded && reached && game.unit(2)->transport==1);
}
}

void testCoastalSight(const Rules& rules,const Limits& limits) {
    const auto reference=read("tests/fixtures/coastal_sight.json");
    decisions(rules,reference);crossing(rules,limits,reference);stationary(rules,limits);harborAudience(rules,limits);
    headland(rules,limits);
}
