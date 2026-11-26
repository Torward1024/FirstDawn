#include "SeaWorld.h"

using namespace fleettest;
namespace {
J text(const std::string& str) {J result;result.type=J::Type::String;result.str=str;return result;}

void compareScan(const Game& baseline,const J& row,bool unlimited=false) {
    auto scene=json(R"({"setup":{"default_terrain":"ocean","explored":true,"tiles":[],"units":[],"cities":[]},"commands":[]})");
    auto& setup=field(scene,"setup");
    if (row["peace"].boolean) field(setup,"peace_treaties")=json("[[0,2]]");
    const int x=baseline.wrap(row["offset"].at(0).asInt()),y=20+row["offset"].at(1).asInt();
    auto surface=[&](int sx,int sy,const std::string& kind,int owner,bool city) {
        if (kind=="water") return;
        auto tile=json(R"({"terrain":"grassland"})");field(tile,"x")=number(sx);field(tile,"y")=number(sy);
        field(setup,"tiles").array.push_back(tile);
        if (city && kind=="port") {
            auto town=json(R"({"name":"Port","production":"barracks"})");
            field(town,"id")=number(100+owner);field(town,"owner")=number(owner);
            field(town,"x")=number(sx);field(town,"y")=number(sy);field(setup,"cities").array.push_back(town);
        }
    };
    surface(0,20,row["source"].str,0,true);
    // Approach from outside the guard's zone. The captured DOS vectors start at the scan itself.
    const int stepX=row["mover"].str=="militia" ? 1 : 0;
    if (stepX) surface(baseline.wrap(-stepX),21,"land",0,false);
    surface(x,y,row["surface"].str,2,true);
    auto moving=json(R"({"id":1,"x":0,"y":21,"seen_by":[]})");
    field(moving,"x")=number(baseline.wrap(-stepX));
    field(moving,"type")=row["mover"];field(setup,"units").array.push_back(moving);
    std::map<int,int> rank;
    for (const auto& slot:row["ring"].array) {const int index=int(rank.size());rank.emplace(slot.asInt(),index);}
    int transport=0;
    for (const auto& entry:row["roster"].array) if (entry.at(1).str=="transport") transport=10+entry.at(0).asInt();
    for (const auto& entry:row["roster"].array) {
        const int slot=entry.at(0).asInt(),flags=entry.at(2).asInt();
        auto guard=json(R"({"owner":2,"moves":3,"seen_by":[]})");
        field(guard,"x")=number(x);field(guard,"y")=number(y);field(guard,"id")=number(10+slot);
        field(guard,"roster_slot")=number(slot);field(guard,"stack_order")=number(rank.at(slot));field(guard,"type")=entry.at(1);
        field(guard,"activity")=text((flags&1) ? "sentry" : "fortified");
        field(guard,"veteran")=json(flags&32 ? "true" : "false");
        if (transport && entry.at(1).str=="settlers") field(guard,"transport")=number(transport);
        field(setup,"units").array.push_back(std::move(guard));
    }
    auto game=baseline;std::string error;
    if (!game.scenario(scene,error,true)) throw std::runtime_error(error);
    CHECK(game.apply({Order::Move,1,stepX,-1},error));
    CHECK((game.unit(1)->seenBy.count(2)!=0)==row["seen"].boolean);
    for (size_t i=0;i<row["roster"].size();++i) {
        const int slot=row["roster"].at(i).at(0).asInt(),flags=row["flags"].at(i).asInt();
        const auto& guard=*game.unit(10+slot);
        CHECK(guard.moves==3 && guard.veteran==bool(flags&32));
        CHECK(guard.activity==(unlimited ? Activity::Active : flags&1 ? Activity::Sentry : flags&8 ? Activity::Fortified : Activity::Active));
        const bool marked=!row["marked"].array.empty() && row["marked"].at(0).asInt()==slot;
        CHECK((guard.seenBy.count(0)!=0)==marked);
        if (guard.transport) CHECK(!game.seesUnit(0,guard));
    }
    const auto icons=game.foreignMapUnits(game.units(),game.cities(),0,true);
    const auto visible=game.foreignMapUnits(game.units(),game.cities(),0,false);
    const bool inPort=row["surface"].str=="port";
    CHECK(inPort ? icons.empty() : icons==std::set<EntityId>{EntityId(10+row["sprite"].asInt())});
    if (row["surface"].str=="water") CHECK(visible==(row["marked"].size() ? icons : std::set<EntityId>{}));
}

void arrivals(const Rules& rules,const Limits& limits,const J& sample) {
    auto scene=json(R"({"setup":{"default_terrain":"ocean","units":[],"cities":[]},"commands":[]})");
    auto& units=field(field(scene,"setup"),"units");
    for (const auto& row:sample["roster"].array) {
        const int slot=row.at(0).asInt();auto u=json(R"({"type":"sail","x":20,"y":20})");
        field(u,"roster_slot")=number(slot);field(u,"id")=number(10+slot);units.array.push_back(u);
    }
    auto game=start(rules,limits,scene,true);std::string error;
    for (const auto& row:sample["roster"].array) CHECK(game.apply({Order::Move,EntityId(10+row.at(0).asInt()),1,0},error));
    auto cellOrder=[](const Game& state) {
        std::vector<std::pair<uint64_t,int>> positions;
        for (const auto& u:state.units()) if (u.x==21) positions.emplace_back(u.stackOrder,int(u.rosterSlot));
        std::sort(positions.begin(),positions.end());std::vector<int> order;
        for (auto item:positions) order.push_back(item.second);
        std::rotate(order.begin(),std::min_element(order.begin(),order.end()),order.end());
        return order;
    };
    std::vector<int> ring;for (const auto& slot:sample["ring"].array) ring.push_back(slot.asInt());
    CHECK(cellOrder(game)==ring);
    Game loaded(rules,limits);auto save=game.snapshot();CHECK(loaded.restore(save,error));
    CHECK(game.apply({Order::Move,10,-1,0},error) && loaded.apply({Order::Move,10,-1,0},error));
    CHECK(game.apply({Order::Move,10,1,0},error) && loaded.apply({Order::Move,10,1,0},error));
    CHECK(encode(game.snapshot())==encode(loaded.snapshot()));
    ring.erase(ring.begin());
    auto newHead=std::min_element(ring.begin(),ring.end());ring.insert(newHead+1,0);
    std::rotate(ring.begin(),std::min_element(ring.begin(),ring.end()),ring.end());CHECK(cellOrder(game)==ring);
    field(actor(save,10),"stack_order")=number(-1);rejects(loaded,save);
    auto legacy=game.snapshot();erase(field(field(legacy,"rules"),"coastal_sight"),"stack_visit_limit");
    for (auto& u:field(legacy,"units").array) erase(u,"stack_order");
    CHECK(loaded.restore(legacy,error) && loaded.units().size()==game.units().size());
}
}

void testSentryWatch(const Rules& rules,const Limits& limits) {
    const auto samples=read("tests/fixtures/sentry_watch.json");
    Game baseline(rules,limits);baseline.newGame(1,"romans",-1,{},std::nullopt,3);
    for (const auto& row:samples.array) compareScan(baseline,row);
    const auto large=std::find_if(samples.array.begin(),samples.array.end(),[](const J& r){return r["roster"].size()>10;});
    CHECK(large!=samples.array.end());arrivals(rules,limits,*large);
    Rules extended;auto mod=rules.source;auto& limit=field(field(mod,"coastal_sight"),"stack_visit_limit");std::string error;
    limit=number(0);CHECK(!extended.parse(mod,error));
    limit=J{};CHECK(extended.parse(mod,error) && !extended.coastalSight.stackVisitLimit);
    Game unlimited(extended,limits);unlimited.newGame(1,"romans",-1,{},std::nullopt,3);compareScan(unlimited,*large,true);
    auto watch=start(rules,limits,read("tests/scenarios/sentry_watch.json"),true);
    CHECK(watch.apply({Order::GoTo,1,29,20},error));
    CHECK(watch.worldActions().size()==2);
    for (size_t i=0;i<2;++i) {
        const auto& move=watch.worldActions()[i];const EntityId guard=i==0 ? 6 : 5;
        auto recorded=[&](const std::vector<Unit>& units,Activity activity){
            return std::any_of(units.begin(),units.end(),[&](const Unit& u){return u.id==guard && u.activity==activity;});
        };
        CHECK(recorded(move.before,Activity::Sentry) && recorded(move.after,Activity::Active));
    }
}
