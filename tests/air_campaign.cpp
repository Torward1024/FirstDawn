#include "SeaWorld.h"

namespace {
using namespace fleettest;

J sector() {
    return json(R"({"setup":{"turn":10,"year":-3500,"random_state":7000,"default_terrain":"ocean",
        "tiles":[{"x":45,"y":35,"terrain":"grassland"}],"cities":[],
        "diplomatic_contacts":[{"owner":2,"turn":10,"received":false}],
        "units":[{"id":10,"type":"settlers","x":45,"y":35,"activity":"sentry"}]},"commands":[]})");
}
J& addUnit(J& scene,int id,const std::string& type,int owner,int x,int y) {
    auto& list=field(field(scene,"setup"),"units").array;
    auto u=json("{}");field(u,"id")=number(id);field(u,"type")=json("\""+type+"\"");
    field(u,"owner")=number(owner);field(u,"x")=number(x);field(u,"y")=number(y);
    list.push_back(std::move(u));return list.back();
}
void addBase(J& scene,const std::string& kind,int owner,int x) {
    if (kind=="carrier") {
        auto& ship=addUnit(scene,20+owner,kind,owner,x,20);field(ship,"activity")=json("\"sentry\"");
    } else if (kind=="city") {
        auto& setup=field(scene,"setup");
        auto city=json(R"({"id":30,"name":"Airfield","y":20,"production":"barracks","population":2})");
        field(city,"owner")=number(owner);field(city,"x")=number(x);field(setup,"cities").array.push_back(city);
        auto tile=json(R"({"terrain":"grassland","y":20})");field(tile,"x")=number(x);field(setup,"tiles").array.push_back(tile);
    }
}
Game load(const Game& initial,const J& scene) {
    Game game=initial;std::string error;
    if (!game.scenario(scene,error,true)) throw std::runtime_error(error);
    return game;
}
void apply(Game& game,Command cmd) {
    std::string message;if (!game.apply(cmd,message)) throw std::runtime_error(message);
}
const WorldAction* battle(const Game& game,EntityId id) {
    for (const auto& action:game.worldActions()) if (action.actor==id && action.kind==WorldActionKind::Battle) return &action;
    return nullptr;
}

void originalDecisions(const Game& initial,const J& cases) {
    const auto& rules=initial.rules();
    for (const auto& row:cases["fuel"].array) {
        const auto type=row.at(0).asString();const int owner=row.at(1).asInt()==1 ? 0 : 2;
        const auto site=row.at(3).asString();
        auto scene=sector();auto& u=addUnit(scene,1,type,owner,20,20);
        field(u,"activity")=json("\"sentry\"");field(u,"moves")=number(0);field(u,"fuel")=row.at(2);
        addBase(scene,site,owner,20);auto game=load(initial,scene);advance(game);
        const auto* plane=game.unit(1);const int expected=row.at(4).asInt();
        CHECK(expected ? plane && plane->fuel==expected : !plane);
        if (!expected) {
            const auto& actions=game.worldActions();
            const auto loss=std::find_if(actions.begin(),actions.end(),[](const WorldAction& a){return a.kind==WorldActionKind::FuelLoss;});
            CHECK(loss!=actions.end() && loss->actor==1 && loss->before.size()==1 && loss->after.empty());
            CHECK(loss->visible==(owner==0) && loss->event.key=="notice.air_fuel_lost");
        }
    }
    for (const auto& row:cases["landing"].array) {
        auto scene=sector();auto& u=addUnit(scene,1,row.at(0).asString(),0,19,20);
        field(u,"moves")=number(12);field(u,"fuel")=number(1);
        addBase(scene,row.at(1).asString(),0,20);auto game=load(initial,scene);
        apply(game,{Order::Move,1,1,0});
        const auto* plane=game.unit(1);CHECK(plane && plane->x==20 && plane->moves==row.at(2).asInt());
        if (!plane->moves) CHECK(plane->fuel==rules.units[size_t(plane->type)].fuel);
    }
    for (const auto& row:cases["recall"].array) {
        const auto& type=rules.units[size_t(rules.unit(row.at(0).asString()))];
        CHECK(rules.airCampaign.recall(type.interceptsAir,row.at(1).asInt(),type.movement,row.at(2).asInt())==row.at(3).boolean);
    }
    for (const auto& row:cases["bases"].array) {
        auto scene=sector();addUnit(scene,1,"fighter",0,row.at(0).asInt(),20);
        if (!row.at(1).isNull()) addBase(scene,"city",0,row.at(1).asInt());
        if (!row.at(2).isNull()) addBase(scene,"carrier",0,row.at(2).asInt());
        if (!row.at(3).isNull()) addBase(scene,"carrier",2,row.at(3).asInt());
        auto game=load(initial,scene);apply(game,{Order::ReturnToBase,1});
        CHECK(game.unit(1)->x==row.at(4).asInt() && game.unit(1)->y==20 && !game.unit(1)->moves);
    }
    for (const auto& row:cases["contacts"].array) {
        const bool seen=row.at(0).boolean;const int distance=row.at(1).asInt();
        auto scene=sector();addBase(scene,"city",2,20);
        addUnit(scene,1,"bomber",0,20+distance,20);addUnit(scene,2,"fighter",2,20,20);
        if (seen) {
            auto& scout=addUnit(scene,3,"submarine",2,20+distance,21);field(scout,"activity")=json("\"sentry\"");
        }
        if (distance==9) addBase(scene,"carrier",2,28); // Safe landing beyond the point of interception.
        if (!row.at(2).isNull()) addBase(scene,"carrier",2,20+row.at(2).asInt());
        auto game=load(initial,scene);advance(game);const auto* hit=battle(game,2);
        if (!seen) {CHECK(!hit && game.unit(1) && game.unit(2)->x==20);continue;}
        const auto& dest=row.at(3);
        if (!row.at(2).isNull()) CHECK(!hit && game.unit(2)->x==dest.at(0).asInt() && game.unit(2)->y==dest.at(1).asInt());
        else CHECK(hit && hit->x==dest.at(0).asInt() && hit->y==dest.at(1).asInt());
    }
}

void missions(const Game& initial) {
    std::string message;auto scene=read("tests/scenarios/carrier_strike.json");auto game=load(initial,scene);
    apply(game,{Order::GoTo,1,25,20});const auto* plane=game.unit(1);
    CHECK(!game.unit(4) && battle(game,1) && plane && !plane->moves && plane->returningToBase && plane->x!=25);
    CHECK(plane->fuel==1 && plane->fuelCharged);
    const auto saved=game.snapshot();Game restored=initial;CHECK(restored.restore(saved,message));
    auto bad=saved;field(actor(bad,1),"goto_destination")=json(R"({"x":20,"y":20})");rejects(restored,bad);
    bad=saved;field(actor(bad,2),"return_to_base")=json("true");rejects(restored,bad);
    bad=saved;field(actor(bad,1),"moves")=number(3);rejects(restored,bad);
    for (auto* session:{&game,&restored}) {
        apply(*session,{Order::GoTo,2,17,20});advance(*session);const auto* landed=session->unit(1);
        CHECK(landed && landed->x==17 && landed->y==20 && landed->fuel==2 && !landed->moves && !landed->returningToBase);
    }
    CHECK(encode(restored.snapshot())==encode(game.snapshot()));
    auto old=initial.snapshot();erase(field(old,"rules"),"air_campaign");
    CHECK(restored.restore(old,message) && encode(restored.snapshot())==encode(initial.snapshot()));

    scene=read("tests/scenarios/air_raid.json");game=load(initial,scene);advance(game);
    CHECK(battle(game,2) && !game.unit(4) && game.unit(2)->returningToBase && game.unit(2)->fuel==1);
    CHECK(restored.restore(game.snapshot(),message));advance(restored);advance(game);
    CHECK(game.unit(2)->x==20 && game.unit(2)->y==20 && game.unit(2)->fuel==2 && !game.unit(2)->moves);
    CHECK(encode(restored.snapshot())==encode(game.snapshot()));

    // A meeting after the rival bomber slot must not charge its fuel a second time on resume.
    auto& raid=field(scene,"setup");field(raid,"diplomatic_contacts")=json("[]");game=load(initial,scene);advance(game);
    CHECK(!game.turnPending()); // A fighter alone cannot receive a land sighting audience.
    field(raid,"units").array.push_back(json(R"({"id":5,"type":"militia","x":26,"y":22,"activity":"sentry"})"));
    game=load(initial,scene);advance(game);
    CHECK(game.turnPending() && game.audience().owner==2 && game.unit(2)->fuelCharged && game.unit(2)->fuel==1);
    CHECK(restored.restore(game.snapshot(),message));
    for (auto* session:{&game,&restored}) {
        apply(*session,{Order::Audience,0,2,0,"decline"});
        CHECK(!session->turnPending() && session->unit(2)->fuel==1 && !session->unit(2)->fuelCharged);
    }
    CHECK(encode(restored.snapshot())==encode(game.snapshot()));

    scene=read("tests/scenarios/air_interception.json");field(field(scene,"setup"),"random_state")=number(7000);
    game=load(initial,scene);advance(game);
    CHECK(battle(game,2) && !game.unit(2) && game.unit(1) && game.unit(1)->fuel==1);

    // Spend a bomber's last fuel turn outside the carrier's range after its deck sinks.
    scene=read("tests/scenarios/lost_flight_deck.json");
    auto& setup=field(scene,"setup");field(field(setup,"cities").array[0],"x")=number(45);
    field(field(setup,"tiles").array[0],"x")=number(45);
    game=load(initial,scene);apply(game,{Order::AirStrike,1,25,20});advance(game);
    CHECK(!game.unit(2) && !game.unit(6) && game.unit(1) && game.unit(1)->fuel==1 && game.unit(1)->returningToBase);
    CHECK(!game.apply({Order::ReturnToBase,1},message) && message=="notice.air_no_base");
    advance(game);CHECK(!game.unit(1));

    // Bombers cannot intercept an isolated aircraft. Treaty and fog reject dispatch before takeoff.
    scene=read("tests/scenarios/air_interception.json");auto& area=field(scene,"setup");
    field(actor(area,1),"x")=number(21);game=load(initial,scene);
    const auto unchanged=encode(game.snapshot());
    CHECK(!game.apply({Order::AirStrike,1,24,21},message) && message=="notice.air_no_target");
    CHECK(encode(game.snapshot())==unchanged);
    field(actor(area,2),"x")=number(22);game=load(initial,scene);
    CHECK(!game.apply({Order::AirStrike,1,22,20},message) && message=="notice.air_no_target");
    field(area,"peace_treaties")=json("[[0,2]]");field(actor(area,3),"x")=number(22);
    game=load(initial,scene);
    CHECK(!game.apply({Order::AirStrike,1,22,21},message) && message=="notice.air_no_target");
    advance(game);CHECK(!battle(game,2));

    scene=sector();addBase(scene,"city",0,20);addUnit(scene,1,"fighter",0,20,20);
    addUnit(scene,2,"bomber",2,27,20);addUnit(scene,3,"submarine",0,27,21);
    game=load(initial,scene);
    CHECK(!game.apply({Order::AirStrike,1,27,20},message) && message=="notice.air_range");
    CHECK(game.unit(1)->x==20 && game.unit(1)->moves==30 && game.worldActions().empty());

    // The last movement point is spent in flight before another unit can move its deck.
    scene=sector();addBase(scene,"carrier",0,20);
    auto& fighter=addUnit(scene,1,"fighter",0,21,20);field(fighter,"moves")=number(3);
    game=load(initial,scene);apply(game,{Order::Move,1,1,0});
    CHECK(!game.unit(1) && game.worldActions().size()==2 && game.worldActions().back().kind==WorldActionKind::FuelLoss);
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    Game initial(rules,limits);initial.newGame(1,"romans",-1,{},std::nullopt,3);
    originalDecisions(initial,read("tests/fixtures/air_campaign.json"));missions(initial);
    std::cout<<"Air campaign decisions, recovery and save continuity passed\n";return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
