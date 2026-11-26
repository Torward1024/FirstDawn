#include "SeaWorld.h"
#include "game/LandAI.h"

using namespace fleettest;
namespace {
const WorldAction* battle(const Game& game) {
    for (const auto& action:game.worldActions()) if (action.kind==WorldActionKind::Battle) return &action;
    return nullptr;
}
void nativeRules(Rules rules,const Limits& limits) {
    const auto reference=read("tests/fixtures/naval_campaign.json");
    auto ocean=json(R"({"setup":{"turn":10,"default_terrain":"ocean","cities":[],"units":[
        {"id":1,"type":"settlers","x":55,"y":35,"activity":"sentry"}],"tiles":[{"x":55,"y":35,"terrain":"grassland"}]},"commands":[]})");
    auto improved=start(rules,limits,ocean);
    rules.improvedRivalRoutes=false;
    auto classic=start(rules,limits,ocean);
    field(field(ocean,"setup"),"tiles").array.push_back(json(R"({"x":22,"y":21,"terrain":"plains"})"));
    auto dry=start(rules,limits,ocean);
    for (const auto& row:reference["signals"].array) {
        auto n=[&](size_t i){return row.at(i).asInt();};
        Unit ship;ship.owner=2;ship.type=rules.unit("sail");ship.x=n(0);ship.y=n(1);ship.moves=n(4);
        if (n(2)!=255) ship.voyage=Voyage{VoyageStage::Crossing,n(2),n(3)};
        const auto posture=n(6)<0 ? std::optional<int>{} : std::optional<int>{n(6)};
        const auto request=(n(5)==10 ? classic : dry).navalEscortRequest(ship,posture);
        const auto& expected=row.at(7);
        CHECK(bool(request)==(expected.size()!=0));
        if (request) {
            CHECK(request->x==expected.at(0).asInt() && request->y==expected.at(1).asInt());
            CHECK(request->role==expected.at(2).asInt() && request->priority==expected.at(3).asInt());
        }
        if (ship.x==78) CHECK(improved.navalEscortRequest(ship,posture)->x==0);
    }
    for (const auto& row:reference["warship_scores"].array) {
        LandAttack target;target.estimate=row.at(0).asInt();target.stackCost=row.at(1).asInt();target.attackerCost=row.at(2).asInt();
        target.city=row.at(3).asInt();target.role=row.at(4).asInt();target.posture=row.at(5).asInt();
        target.attack=row.at(6).asInt();target.force=row.at(7).asInt();
        CHECK(landAttackScore(rules.rivalAttack,target)==row.at(8).asInt());
    }
    for (const auto& row:reference["trireme_hazards"].array) {
        auto scene=ocean;auto& setup=field(scene,"setup");
        auto ship=json(R"({"id":2,"type":"trireme","x":20,"y":20,"activity":"sentry"})");
        const int owner=row.at(0).asInt() ? 0 : 2;
        field(ship,"owner")=number(owner);field(ship,"moves")=row.at(1);
        auto cargo=json(R"({"id":3,"type":"militia","x":20,"y":20,"activity":"sentry","transport":2})");
        field(cargo,"owner")=number(owner);field(setup,"units").array.push_back(ship);field(setup,"units").array.push_back(cargo);
        const uint32_t seed=row.at(2).asInt() ? 7000 : 1;
        field(setup,"random_state")=number(seed);
        if (row.at(3).asInt()) field(setup,"tiles").array.push_back(json(R"({"x":19,"y":21,"terrain":"plains"})"));
        auto game=start(rules,limits,scene);advance(game);
        CHECK((game.unit(2)==nullptr)==row.at(5).boolean);CHECK((game.unit(3)==nullptr)==row.at(5).boolean);
        uint64_t state=0;CHECK(scrp::Json::readUInt64(game.snapshot()["random_state"],state));
        CHECK(state==(row.at(4).size() ? seed*214013u+2531011u : seed));
    }
}

void decks(const Rules& rules,const Limits& limits) {
    const auto reference=read("tests/fixtures/naval_campaign.json");
    for (const auto& row:reference["carrier_deck"].array) {
        auto scene=json(R"({"setup":{"turn":10,"default_terrain":"grassland","explored":true,
            "terrain_rectangles":[{"terrain":"ocean","x":20,"y":20,"width":10,"height":1}],"cities":[],
            "units":[{"id":1,"type":"settlers","x":50,"y":35,"activity":"sentry"},
                     {"id":2,"type":"carrier","x":20,"y":20},
                     {"id":3,"type":"bomber","x":20,"y":20,"fuel":0}]},"commands":[]})");
        auto& setup=field(scene,"setup");
        const int owner=row.at(0).asInt() ? 0 : 2;
        const bool ocean=row.at(1).asInt()==10,air=row.at(3).asInt()==1,carried=row.at(4).boolean;
        field(actor(setup,2),"owner")=number(owner);
        auto& passenger=actor(setup,3);field(passenger,"owner")=number(owner);
        if (row.at(2).asInt()) field(passenger,"activity")=json("\"sentry\"");
        if (!air) {
            field(passenger,"type")=json("\"militia\"");
            if (ocean) {
                field(passenger,"transport")=number(4);
                auto ship=json(R"({"id":4,"type":"sail","x":20,"y":20,"activity":"sentry"})");
                field(ship,"owner")=number(owner);field(setup,"units").array.push_back(ship);
            }
        }
        if (!ocean) {
            field(setup,"tiles")=json(R"([{"terrain":"grassland","x":20,"y":20}])");
            auto port=json(R"({"id":10,"name":"Port","x":20,"y":20,"production":"militia","buildings":["palace"]})");
            field(port,"owner")=number(owner);field(setup,"cities").array.push_back(port);
        }
        auto game=start(rules,limits,scene);std::string message;
        if (owner) advance(game);
        else CHECK(game.apply({Order::GoTo,2,21,20},message));
        const auto* ship=game.unit(2);const auto* plane=game.unit(3);CHECK(ship && plane && ship->x!=20);
        CHECK(plane->x==(carried ? ship->x : 20));
        if (carried) CHECK(plane->fuel==rules.units[size_t(plane->type)].fuel);
        int moves=0;
        for (const auto& step:game.worldActions()) if (step.actor==2) {
            ++moves;CHECK(step.after.size()==step.before.size());
            CHECK(std::any_of(step.after.begin(),step.after.end(),[&](const Unit& u){
                return u.id==3 && u.x==step.x && u.y==step.y;
            })==carried);
        }
        CHECK(moves>0);
        if (!owner && carried) {
            if (plane->activity==Activity::Sentry) CHECK(game.apply({Order::Activate,3},message));
            CHECK(game.apply({Order::Move,3,1,0},message));CHECK(game.unit(3)->x==22 && game.unit(2)->x==21);
        }
    }
}

void convoy(const Rules& rules,const Limits& limits) {
    const auto scenario=read("tests/scenarios/naval_convoy.json");std::string error;
    auto game=start(rules,limits,scenario,true);
    auto old=game.snapshot();erase(field(old,"rules"),"rival_fleet");
    Game restored(rules,limits);CHECK(restored.restore(old,error));CHECK(encode(restored.snapshot())==encode(game.snapshot()));
    while (game.turn()<22) {
        CHECK(restored.restore(game.snapshot(),error));advance(game);advance(restored);
        CHECK(!game.turnPending() && encode(game.snapshot())==encode(restored.snapshot()));
        if (game.turn()==14) {
            for (const int id:{3,4,5}) CHECK(game.unit(id)->transport==2);
            CHECK(game.unit(9)->activity==Activity::Sentry);
            auto saved=game.snapshot();auto& signal=field(saved,"garrison_requests").array.front();
            CHECK(signal["role"].asInt()==3 && signal["priority"].asInt()==3 && signal["x"].asInt()==23);
            field(signal,"priority")=number(4);rejects(game,saved);
        }
        if (game.turn()==15) {
            CHECK(game.unit(9)->navalStation==std::make_pair(23,20));
            auto saved=game.snapshot();field(field(actor(saved,9),"naval_station"),"x")=number(16);rejects(game,saved);
        }
        if (game.turn()==16) {
            const auto* hit=battle(game);CHECK(hit && hit->actor==9 && hit->visible && hit->x==25 && hit->y==21);
            CHECK(!game.unit(1) && game.unit(2) && game.unit(9));
            CHECK(battle(restored) && battle(restored)->event.arguments==hit->event.arguments);
            CHECK(std::any_of(game.turnEvents().begin(),game.turnEvents().end(),[](const TurnEvent& event){return event.key=="notice.rival_battle";}));
        }
        if (game.turn()==18) {
            const auto saved=game.snapshot();const auto& signal=saved["garrison_requests"].at(0);
            CHECK(signal["priority"].asInt()==5 && signal["x"].asInt()==28);
            CHECK(game.unit(3)->transport==2 && !game.unit(4)->transport && !game.unit(5)->transport);
        }
    }
    CHECK(game.cityAt(29,20) && game.cityAt(29,20)->owner==2 && game.unit(2)->x==16);

    auto ambush=start(rules,limits,scenario,true);
    while (ambush.turn()<13) advance(ambush);
    for (int n=0;n<4;++n) CHECK(ambush.apply({Order::Move,1,-1,0},error));
    advance(ambush);CHECK(ambush.unit(3)->transport==2 && restored.restore(ambush.snapshot(),error));
    for (auto* branch:{&ambush,&restored}) {
        CHECK(branch->apply({Order::Move,1,-1,-1},error));
        CHECK(branch->apply({Order::Move,1,-1,0},error) && error=="notice.battle_won");
        for (const int id:{2,3,4,5}) CHECK(!branch->unit(id));
        CHECK(branch->unit(9));
        while (branch->turn()<22) advance(*branch);
        CHECK(branch->cities().size()==2 && !branch->cityAt(29,20));
    }
    CHECK(encode(ambush.snapshot())==encode(restored.snapshot()));
}

void coastAndContacts(const Rules& rules,const Limits& limits) {
    auto assault=read("tests/scenarios/coastal_assault.json");auto game=start(rules,limits,assault,true);advance(game);
    const auto* shot=battle(game);CHECK(shot && shot->actor==2 && shot->citiesBefore.size()==1 && shot->citiesAfter.size()==1);
    CHECK(shot->citiesBefore[0].population==shot->citiesAfter[0].population && shot->citiesAfter[0].owner==0);
    CHECK(std::any_of(game.worldActions().begin(),game.worldActions().end(),[](const WorldAction& a){return a.kind==WorldActionKind::Capture && a.actor==3;}));
    CHECK(game.cityAt(15,9)->owner==2);
    auto& setup=field(assault,"setup");field(setup,"units").array.pop_back();
    field(actor(setup,2),"type")=json("\"submarine\"");auto sub=start(rules,limits,assault,true);advance(sub);
    CHECK(!battle(sub) && sub.unit(1) && sub.cityAt(15,9)->owner==0);
    field(actor(setup,2),"type")=json("\"battleship\"");field(setup,"peace_treaties")=json("[[0,2]]");
    auto peace=start(rules,limits,assault,true);advance(peace);CHECK(!battle(peace) && peace.unit(1));

    auto scene=json(R"({"setup":{"turn":10,"random_state":7000,"default_terrain":"grassland","cities":[],
       "terrain_rectangles":[{"terrain":"ocean","x":5,"y":10,"width":17,"height":1}],
       "foreign_exploration":[{"owner":2,"cells":[805,806,807,808,809,810,811,812,813,814,815,816,817,818,819,820,821]}],
       "units":[{"id":1,"type":"settlers","x":40,"y":30,"activity":"sentry"},
                {"id":2,"type":"sail","x":15,"y":10},{"id":3,"type":"phalanx","x":15,"y":10,"transport":2,"activity":"sentry"},
                {"id":9,"type":"cruiser","owner":2,"x":10,"y":10}]},"commands":[]})");
    auto unseen=start(rules,limits,scene);advance(unseen);
    CHECK(!battle(unseen) && unseen.unit(9)->x==6 && unseen.unit(3)->transport==2);
    auto emptySea=scene;auto& roster=field(field(emptySea,"setup"),"units").array;
    roster.erase(roster.begin()+1,roster.begin()+3);
    auto alone=start(rules,limits,emptySea);advance(alone);
    CHECK(alone.unit(9)->x==unseen.unit(9)->x && alone.unit(9)->patrolHeading==unseen.unit(9)->patrolHeading);
    CHECK(encode(alone.snapshot()["random_state"])==encode(unseen.snapshot()["random_state"]));
    field(field(scene,"setup"),"units").array.push_back(json(R"({"id":4,"owner":2,"type":"phalanx","x":15,"y":9,"activity":"sentry"})"));
    auto seen=start(rules,limits,scene);advance(seen);
    CHECK(battle(seen) && battle(seen)->actor==9 && !seen.unit(2) && !seen.unit(3));
    auto disabled=rules;disabled.rivalFleet.enabled=false;field(field(disabled.source,"rival_fleet"),"enabled")=json("false");
    auto idle=start(disabled,limits,scene);advance(idle);CHECK(!battle(idle) && idle.unit(9)->x==10);
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    nativeRules(rules,limits);decks(rules,limits);convoy(rules,limits);coastAndContacts(rules,limits);
    std::cout<<"Naval escort, interception, landing and coastal combat passed\n";
    return 0;
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
