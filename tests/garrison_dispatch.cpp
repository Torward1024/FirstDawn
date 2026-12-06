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
void escortDecisions(const Rules& rules,const J& reference) {
    for (const auto& row:reference["orders"].array) {
        const auto kind=row["kind"].asString();
        Unit subject;subject.id=1;subject.owner=2;subject.x=row["x"].asInt();subject.y=row["y"].asInt();
        subject.type=rules.unit(kind=="settler" ? "settlers" : "chariot");
        if (row.contains("target")) {subject.landTargetX=row["target"].at(0).asInt();subject.landTargetY=row["target"].at(1).asInt();}
        std::vector<Unit> roster{subject};
        for (const auto& entry:row["others"].array) {
            Unit other;other.id=roster.size()+1;other.owner=entry.at(0).asInt();other.x=entry.at(1).asInt();
            other.y=entry.at(2).asInt();other.type=entry.at(3).asInt();roster.push_back(other);
        }
        City city;city.owner=subject.owner;city.x=subject.x;city.y=subject.y;
        Tile ground;ground.terrain=rules.terrain(row["terrain"].asInt()==10 ? "ocean" : "grassland");
        const auto priority=localDefensePriority(rules,subject,roster,ground,kind=="city" ? &city : nullptr);
        const auto& task=row["task"];
        CHECK(priority==(task.size() ? task.at(3).asInt() : 0));
        if (priority) CHECK(task.at(0).asInt()==subject.x && task.at(1).asInt()==subject.y && task.at(2).asInt()==2);
        CHECK(row["wait"].boolean==(kind=="city" && priority!=0));
    }
}

// Compare the expanded roster with the units DOS exposes after opening each reserve.
void reserveRosters(const Rules& rules,const Limits& limits,const J& reference) {
    for (const auto& row:reference["reserves"].array) {
        const int owner=row["human"].boolean ? 0 : 2;
        auto scene=parse(R"({"setup":{"default_terrain":"grassland","units":[],"cities":[{"id":20,"name":"Ur","x":20,"y":20,"production":"barracks"},{"id":21,"name":"Kish","x":30,"y":20,"production":"barracks"}]},"commands":[]})");
        auto& setup=field(scene,"setup");
        for (auto& city:field(setup,"cities").array) field(city,"owner")=parse(std::to_string(owner));
        auto& units=field(setup,"units").array;
        auto append=[&](int type,int flags,int home,int x) {
            auto u=parse(R"({"id":0,"type":"","x":20,"y":20,"activity":"fortified","veteran":false})");
            field(u,"id").number=units.size()+1;field(u,"type").str=rules.units.at(size_t(type)).id;
            field(u,"veteran").boolean=(flags&32)!=0;field(u,"x").number=x;
            if (!(flags&8)) field(u,"activity").str="sentry";
            field(u,"owner")=parse(std::to_string(owner));field(u,"home")=parse(std::to_string(home));
            units.push_back(std::move(u));
        };
        for (const auto& u:row["roster"].array) append(u.at(0).asInt(),u.at(1).asInt(),u.size()>2 && u.at(2).asInt()!=3 ? 21 : 20,20+(u.size()>3 ? u.at(3).asInt() : 0));
        for (const auto& slot:row["before"]["slots"].array) {
            const int value=slot.asInt();
            if (value!=255) append(value&63,(value&64 ? 32 : 0)|8,20,20);
        }
        std::string error;Game game(rules,limits);game.newGame(1);
        if (!game.scenario(scene,error)) throw std::runtime_error(error);
        Game loaded(rules,limits);CHECK(loaded.restore(game.snapshot(),error));
        std::multiset<std::pair<int,int>> actual;
        for (const auto& u:loaded.units()) actual.emplace(u.type,(u.veteran ? 32 : 0)|(u.activity==Activity::Fortified ? 8 : 0));
        for (const char* phase:{"before","packed","opened","retry"}) {
            std::multiset<std::pair<int,int>> expected;
            for (const auto& u:row[phase]["visible"].array) expected.emplace(u.at(1).asInt(),u.at(2).asInt()&40);
            for (const auto& slot:row[phase]["slots"].array) {
                const int value=slot.asInt();
                if (value!=255) expected.emplace(value&63,(value&64 ? 32 : 0)|8);
            }
            CHECK(expected==actual);
        }
    }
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
    const auto escortReference=read("tests/fixtures/escort_reserves.json");
    escortDecisions(rules,escortReference);reserveRosters(rules,limits,escortReference);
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
    CHECK(frontier.unit(30)->x==20 && frontier.unit(30)->activity==Activity::Fortifying);
    CHECK(frontier.unit(30)->landTargetX<0);
    const auto saved=frontier.snapshot();
    CHECK(requestedOnly(saved,40));
    Game resumed(rules,limits);restore(resumed,saved);
    for (int i=0;i<2;++i) {
        turn(frontier);turn(resumed);CHECK(encode(frontier.snapshot())==encode(resumed.snapshot()));
    }
    CHECK(frontier.unit(31)->x==28 && frontier.unit(31)->y==20 && frontier.unit(31)->activity==Activity::Fortifying);
    CHECK(frontier.unit(31)->landTargetX<0 && frontier.unit(31)->home==40);
    turn(frontier);
    CHECK(frontier.unit(31)->activity==Activity::Fortified);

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
    auto escort=read("tests/scenarios/settler_escort.json");
    field(escort,"commands")=parse("[]");
    escort.object.erase(std::remove_if(escort.object.begin(),escort.object.end(),[](const auto& e){return e.first=="expect";}),escort.object.end());
    auto workers=make(rules,escort);turn(workers);
    auto checkAssignment=[&](const Game& game,size_t pass) {
        const auto& targets=escortReference["ur_assignments"].at(pass);
        for (size_t i=0;i<targets.size();++i) {
            const auto* guard=game.unit(3+i);const auto& target=targets.at(i);
            CHECK(guard && guard->landTargetX==(target.size() ? target.at(0).asInt() : -1));
            CHECK(guard->landTargetY==(target.size() ? target.at(1).asInt() : -1));
        }
    };
    checkAssignment(workers,0);
    auto requested=workers.snapshot();const auto& job=requested["garrison_requests"];
    CHECK(job.size()==1 && job.at(0)["owner"].asInt()==2 && job.at(0)["x"].asInt()==20 && job.at(0)["y"].asInt()==20 && job.at(0)["priority"].asInt()==2);
    CHECK(workers.unit(2)->activity==Activity::Working && workers.unit(4)->activity==Activity::Sentry);
    restore(resumed,requested);turn(workers);turn(resumed);
    checkAssignment(workers,1);
    CHECK(encode(workers.snapshot())==encode(resumed.snapshot()));
    CHECK(workers.unit(4)->landFieldTarget && workers.unit(4)->landTargetX==20 && workers.unit(4)->landTargetOwner==2);
    auto marching=workers.snapshot();
    // Relocating the settler between turns leaves the already issued destination intact.
    marching.object.erase(std::remove_if(marching.object.begin(),marching.object.end(),[](const auto& p){return p.first=="garrison_requests";}),marching.object.end());
    auto& moved=field(marching,"units").array[1];
    moved.object.erase(std::remove_if(moved.object.begin(),moved.object.end(),[](const auto& p){return p.first=="work";}),moved.object.end());
    field(moved,"activity").str="sentry";field(moved,"x").number=27;
    restore(resumed,marching);
    for (int i=0;i<3;++i) turn(resumed);
    CHECK(resumed.unit(4)->x==20 && resumed.unit(4)->y==20 && !resumed.unit(4)->landFieldTarget);
    CHECK(resumed.unit(3)->activity==Activity::Fortified && resumed.unit(3)->x==18 && resumed.unit(2)->x==27);
    // A pending request also survives loss of the unit that issued it.
    auto abandoned=requested;auto& remaining=field(abandoned,"units").array;
    remaining.erase(remaining.begin()+1);restore(resumed,abandoned);turn(resumed);
    CHECK(resumed.unit(4)->landFieldTarget && resumed.unit(4)->landTargetX==20);
    restore(resumed,requested);
    for (int i=0;i<6;++i) {
        auto bad=i<4 ? requested : workers.snapshot();
        auto& entries=field(bad,"garrison_requests").array;
        if (i==0) field(entries.front(),"owner").number=0;
        if (i==1) field(entries.front(),"x").number=rules.width;
        if (i==2) field(entries.front(),"priority").number=7;
        if (i==3) {auto duplicate=entries.front();entries.push_back(duplicate);}
        if (i>=4) {
            auto& destination=field(field(bad,"units").array[3],"land_destination");
            if (i==4) field(destination,"field").boolean=false;
            else field(destination,"owner").number=0;
        }
        CHECK(!resumed.restore(bad,error) && encode(resumed.snapshot())==encode(requested));
    }
    auto lone=escort;auto& base=field(lone,"setup");
    auto& force=field(base,"units").array;
    force.erase(force.begin()+1,force.begin()+3);
    force.push_back(parse(R"({"id":5,"owner":2,"type":"chariot","x":18,"y":20,"land_destination":{"x":30,"y":20}})"));
    auto east=field(base,"cities").array.front();field(east,"id").number=21;field(east,"x").number=30;field(east,"owner").number=0;
    field(base,"cities").array.push_back(east);
    auto waiting=make(rules,lone);turn(waiting);
    CHECK(waiting.unit(5)->x==18 && waiting.unit(5)->moves==0 && waiting.unit(5)->landTargetX<0 && waiting.unit(5)->activity==Activity::Active);
    const auto queued=waiting.snapshot()["garrison_requests"];
    CHECK(queued.size()==1 && queued.at(0)["priority"].asInt()==4);
    EntityId city=0;CHECK(scrp::Json::readUInt64(queued.at(0)["city"],city) && city==20);
    restore(resumed,waiting.snapshot());turn(resumed);
    CHECK(resumed.unit(4)->activity==Activity::Active && resumed.unit(4)->landTargetX==18 && !resumed.unit(4)->landFieldTarget);
    // Keep the owner's highest-priority pending request when the configured table is full.
    auto mod=rules.source;auto& weights=field(mod,"rival_missions");
    field(weights,"task_limit").number=1;field(weights,"escort_priority").number=5;field(weights,"lone_city_priority").number=7;
    Rules custom;CHECK(custom.parse(mod,error));
    auto mixed=escort;auto& mixedUnits=field(field(mixed,"setup"),"units").array;
    field(mixedUnits[2],"activity").str="active";field(mixedUnits[2],"type").str="chariot";
    auto prioritized=make(custom,mixed);turn(prioritized);
    const auto top=prioritized.snapshot()["garrison_requests"];
    CHECK(top.size()==1 && top.at(0)["priority"].asInt()==7 && top.at(0).contains("city"));
    Game customLoaded(custom,limits);restore(customLoaded,prioritized.snapshot());
    CHECK(encode(prioritized.snapshot())==encode(customLoaded.snapshot()));
    auto oldRelease=make(rules,escort).snapshot();
    auto& oldWeights=field(field(oldRelease,"rules"),"rival_missions").object;
    oldWeights.erase(std::remove_if(oldWeights.begin(),oldWeights.end(),[](const auto& p){
        return p.first=="escort_distance" || p.first=="escort_priority" || p.first=="lone_city_priority";
    }),oldWeights.end());
    restore(resumed,oldRelease);turn(resumed);CHECK(encode(resumed.snapshot())==encode(requested));
    std::cout<<"Garrison dispatch, settler escorts and DOS reserve comparisons passed\n";return 0;
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
