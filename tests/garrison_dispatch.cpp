#include "game/Game.h"
#include "game/LandAI.h"
#include "game/LandMissions.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
namespace {
using J=scrp::JsonValue;
#define CHECK(test) do { if (!(test)) throw std::runtime_error(std::string(#test)+" at "+std::to_string(__LINE__)); } while (false)
J parse(const std::string& text) {
    J value;CHECK(scrp::Json::parse(text,value));return value;
}
J read(const char* path) {
    std::ifstream input(path);CHECK(input);return parse(std::string(std::istreambuf_iterator<char>(input),{}));
}
J& field(J& node,const std::string& key) {
    for (auto& entry:node.object) if (entry.first==key) return entry.second;
    node.object.emplace_back(key,J{});return node.object.back().second;
}
std::string encode(const J& value) {
    std::string text;CHECK(scrp::Json::stringify(value,text));return text;
}
bool requestedOnly(const J& state,EntityId city) {
    const auto& requests=state["garrison_requests"];
    EntityId id=0;
    return requests.isArray() && requests.size()==1 && scrp::Json::readUInt64(requests.at(0),id) && id==city;
}

void nativeCases(const Rules& rules) {
    const auto oracle=read("tests/fixtures/garrison_dispatch.json");
    for (const auto& row:oracle["city_tasks"].array) {
        const bool occupied=row.at(1).asInt()>=0 || row.at(2).asInt()!=255;
        CHECK(vacantCityPriority(rules.rivalMissions,row.at(0).asInt()!=0,occupied)==row.at(3).asInt());
    }
    for (const auto& row:oracle["guards"].array) {
        GarrisonContext c;
        c.home=row.at(0).asInt();c.defense=2;c.otherDefense=row.at(1).asInt();
        c.threat=row.at(2).asInt();c.palace=(row.at(3).asInt()&1)!=0;c.posture=row.at(4).asInt();
        c.population=row.at(5).asInt();c.defenders=row.at(6).asInt();
        c.bestAfterFortify=row.at(7).asInt();c.earlierDefenders=row.at(8).asInt();
        const auto result=assessGarrison(rules.rivalLand,c);
        CHECK(result.hold==(row.at(9).asInt()!=0));
        CHECK((result.request ? rules.rivalMissions.reinforcementPriority : 0)==row.at(10).asInt());
    }
    for (const auto& row:oracle["assignments"].array) {
        std::vector<LandMission> missions;
        for (const auto& target:row.at(4).array)
            missions.push_back({target.at(0).asInt(),10,target.at(1).asInt(),target.at(2).asInt(),target.at(3).asInt(),
                                missions.empty() ? uint64_t(row.at(2).asInt()) : 3u});
        const int chosen=selectLandMission(rules.rivalMissions,missions,3,80,true,12,10,row.at(3).asInt(),2,row.at(0).asInt()!=0,row.at(1).asInt()!=0);
        CHECK((chosen<0 ? -1 : missions[size_t(chosen)].x)==row.at(5).asInt());
    }
}
}

int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));
    Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error));CHECK(limits.load(error));nativeCases(rules);
    auto scene=read("tests/scenarios/garrisons.json");
    field(scene,"commands")=parse("[]");
    scene.object.erase(std::remove_if(scene.object.begin(),scene.object.end(),[](const auto& e){return e.first=="expect";}),scene.object.end());
    auto make=[&](const Rules& policy,const J& script) {
        Game game(policy,limits);game.newGame(1);
        if (!game.scenario(script,error)) throw std::runtime_error(error);
        return game;
    };
    auto turn=[&](Game& game){if (!game.apply({Order::EndTurn},error)) throw std::runtime_error(error);};
    auto restore=[&](Game& game,const J& state){if (!game.restore(state,error)) throw std::runtime_error(error);};
    auto frontier=make(rules,scene);turn(frontier);
    CHECK(frontier.unit(31)->x==27 && frontier.unit(31)->landTargetOwner==3);
    CHECK(frontier.unit(30)->x==20 && frontier.unit(30)->activity==Activity::Fortified);
    CHECK(frontier.unit(30)->landTargetX<0);
    const auto saved=frontier.snapshot();
    CHECK(requestedOnly(saved,40));
    Game resumed(rules,limits);restore(resumed,saved);
    for (int i=0;i<2;++i) {
        turn(frontier);turn(resumed);CHECK(encode(frontier.snapshot())==encode(resumed.snapshot()));
    }
    CHECK(frontier.unit(31)->x==28 && frontier.unit(31)->y==20 && frontier.unit(31)->activity==Activity::Fortified);
    CHECK(frontier.unit(31)->landTargetX<0 && frontier.unit(31)->home==40);

    auto meeting=scene;auto& scout=field(field(meeting,"setup"),"units").array.front();
    field(scout,"x").number=28;field(scout,"y").number=19;
    auto interrupted=make(rules,meeting);turn(interrupted);
    CHECK(interrupted.turnPending() && interrupted.audience().owner==3 && interrupted.unit(31)->landTargetOwner==3);
    CHECK(requestedOnly(interrupted.snapshot(),40));restore(resumed,interrupted.snapshot());
    const Command decline{Order::Audience,0,3,0,"decline"};
    CHECK(interrupted.apply(decline,error));CHECK(resumed.apply(decline,error));
    CHECK(encode(interrupted.snapshot())==encode(resumed.snapshot()) && requestedOnly(resumed.snapshot(),40));

    // Equidistant empty cities share the defenders in slot order as assignment quotas change.
    auto pair=scene;auto& pairSetup=field(pair,"setup");
    auto& guards=field(pairSetup,"units").array;field(guards[1],"activity")=parse(R"("fortified")");
    field(guards[2],"x").number=25;
    auto extra=guards[2];field(extra,"id").number=34;guards.push_back(extra);
    auto& towns=field(pairSetup,"cities").array;field(towns.back(),"x").number=31;
    auto west=towns.back();field(west,"id").number=42;field(west,"x").number=19;field(west,"name").str="West";towns.push_back(west);
    auto divided=make(rules,pair);turn(divided);
    CHECK(divided.unit(31)->landTargetX==31 && divided.unit(34)->landTargetX==19);
    guards[2].object.emplace_back("roster_slot",parse("9"));
    guards[3].object.emplace_back("roster_slot",parse("1"));
    auto reversed=make(rules,pair);turn(reversed);
    CHECK(reversed.unit(34)->landTargetX==31 && reversed.unit(31)->landTargetX==19);

    // Both cities are occupied. Only the request posted last turn can wake this field sentry.
    auto staffed=scene;auto& setup=field(staffed,"setup");
    field(setup,"units").array.push_back(parse(R"({"id":32,"owner":3,"type":"legion","home":41,"x":28,"y":20,"activity":"sentry"})"));
    auto army=make(rules,staffed);turn(army);
    CHECK(army.unit(31)->activity==Activity::Sentry && army.unit(31)->x==26);
    CHECK(army.unit(32)->activity==Activity::Sentry && requestedOnly(army.snapshot(),40));
    restore(resumed,army.snapshot());turn(army);turn(resumed);
    CHECK(army.unit(31)->x==25 && army.unit(31)->landTargetX==20 && army.unit(31)->landTargetOwner==3);
    CHECK(encode(resumed.snapshot())==encode(army.snapshot()));

    auto buildings=staffed;
    auto& buildingSetup=field(buildings,"setup");
    field(buildingSetup,"units").array.push_back(parse(R"({"id":33,"owner":3,"type":"phalanx","home":40,"x":20,"y":20,"activity":"sentry"})"));
    auto& capital=field(buildingSetup,"cities").array[1];
    auto calm=rules;calm.rivalStrategy.enabled=false;field(field(calm.source,"rival_strategy"),"enabled").boolean=false;
    for (int palace=0;palace<2;++palace) {
        field(capital,"buildings")=parse(palace ? R"(["palace"])" : R"(["city_walls"])");
        auto city=make(calm,buildings);turn(city);
        CHECK(requestedOnly(city.snapshot(),40)==(palace!=0));
    }

    // A home garrison operates with combat and conquest disabled.
    auto peaceful=rules;
    peaceful.rivalAttack.enabled=false;field(field(peaceful.source,"rival_attacks"),"enabled").boolean=false;
    peaceful.rivalOccupation.enabled=false;field(field(peaceful.source,"rival_occupation"),"enabled").boolean=false;
    auto domestic=make(peaceful,scene);turn(domestic);CHECK(domestic.unit(31)->landTargetX==28);

    // A lone field sentry can be the owner's entire military queue.
    auto single=scene;auto& singleUnits=field(field(single,"setup"),"units").array;
    singleUnits.erase(singleUnits.begin()+1);
    auto alone=make(rules,single);turn(alone);CHECK(alone.unit(31)->x==27 && alone.unit(31)->activity==Activity::Active);

    auto island=scene;auto& islandSetup=field(island,"setup");
    auto& stationary=field(islandSetup,"units").array[1];
    field(stationary,"type").str="legion";field(stationary,"activity")=parse(R"("sentry")");
    auto& ocean=field(islandSetup,"tiles");ocean=parse("[]");
    for (int y=0;y<rules.height;++y) for (const int x:{27,79})
        ocean.array.push_back(parse("{\"x\":"+std::to_string(x)+",\"y\":"+std::to_string(y)+",\"terrain\":\"ocean\"}"));
    auto separated=make(rules,island);turn(separated);CHECK(separated.unit(31)->activity==Activity::Sentry);

    // A vacant foreign town is available to a defensive unit until a treaty bars entry.
    auto foreign=scene;auto& foreignSetup=field(foreign,"setup");
    field(field(foreignSetup,"cities").array.back(),"owner").number=0;
    auto opportunity=make(rules,foreign);turn(opportunity);CHECK(opportunity.unit(31)->landTargetOwner==0);
    turn(opportunity);CHECK(opportunity.cityAt(28,20)->owner==3);
    field(foreignSetup,"peace_treaties")=parse("[[0,3]]");
    auto treaty=make(rules,foreign);turn(treaty);
    CHECK(treaty.unit(31)->activity==Activity::Sentry && treaty.cityAt(28,20)->owner==0);

    // A treaty signed or a friendly destination lost while marching invalidates the old order.
    auto changed=saved;
    field(field(changed,"cities").array.back(),"owner").number=0;
    field(changed,"peace_treaties")=parse("[[0,3]]");
    restore(resumed,changed);turn(resumed);
    CHECK(resumed.unit(31)->landTargetX!=28 && resumed.cityAt(28,20)->owner==0);

    for (const int population:{1,3}) {
        auto abandoned=make(rules,scene).snapshot();
        auto& emptyCapital=field(abandoned,"cities").array[1];
        field(emptyCapital,"population")=scrp::Json::uint64Value(population);
        auto& units=field(abandoned,"units").array;units.erase(units.begin()+1);
        field(units.front(),"x").number=19;field(units.front(),"y").number=20;
        field(abandoned,"garrison_requests")=parse("[40]");
        restore(resumed,abandoned);
        CHECK(resumed.apply({Order::Move,1,1,0},error));
        CHECK(!resumed.snapshot().contains("garrison_requests"));
        const auto* town=resumed.cityAt(20,20);
        CHECK(population==1 ? !town : town && town->owner==0);
    }
    restore(resumed,saved);CHECK(resumed.scenario(scene,error));
    CHECK(!resumed.snapshot().contains("garrison_requests"));

    // Reject malformed requests and targets atomically. Saves from before defensive orders still load.
    restore(resumed,saved);const auto stable=encode(resumed.snapshot());
    for (int i=0;i<5;++i) {
        auto bad=saved;
        if (i<3) field(bad,"garrison_requests")=parse(i==0 ? "[40,40]" : i==1 ? "[10]" : "[999]");
        else {
            auto& order=field(field(bad,"units").array[2],"land_destination");
            if (i==3) field(order,"owner").number=1000;
            else order.object.pop_back();
        }
        CHECK(!resumed.restore(bad,error));CHECK(encode(resumed.snapshot())==stable);
    }
    auto legacy=make(rules,scene).snapshot();
    auto& legacyPolicy=field(legacy,"rules");
    for (auto& e:field(legacyPolicy,"rival_land").object) if (e.first=="palace_reduction") e.first="walls_reduction";
    auto& missions=field(legacyPolicy,"rival_missions").object;
    missions.erase(std::remove_if(missions.begin(),missions.end(),[](const auto& e){return e.first=="reinforcement_priority";}),missions.end());
    restore(resumed,legacy);turn(resumed);CHECK(resumed.unit(31)->landTargetOwner==3);
    std::cout<<"Garrison dispatch and 66 native reference cases passed\n";return 0;
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
