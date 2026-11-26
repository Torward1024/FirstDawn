#include "SeaWorld.h"

using namespace fleettest;
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    auto scene=read("tests/scenarios/sea_transport.json");erase(scene,"expect");field(scene,"commands").array.clear();
    auto game=start(rules,limits,scene);
    auto old=game.snapshot();erase(field(old,"rules"),"rival_transport");
    Game migrated(rules,limits);CHECK(migrated.restore(old,error));CHECK(encode(migrated.snapshot())==encode(game.snapshot()));
    for (int i=0;i<12;++i) {
        Game restored(rules,limits);
        if (!restored.restore(game.snapshot(),error)) throw std::runtime_error(error);
        advance(restored);advance(game);CHECK(encode(game.snapshot())==encode(restored.snapshot()));
        const auto& ship=*game.unit(2);CHECK(game.unit(8)->activity==Activity::Fortified);
        if (i==0) {CHECK(ship.x==16 && ship.y==20 && ship.voyage->stage==VoyageStage::Pickup && ship.voyage->requestPosture==5);}
        if (i==1) {CHECK(game.unit(3)->portTarget && game.unit(4)->portTarget && game.unit(3)->x==15 && game.unit(4)->x==15);}
        if (i>=3 && i<=6) {
            CHECK(ship.voyage && ship.voyage->stage==VoyageStage::Crossing && ship.voyage->x==29);
            CHECK(ship.x==19+(i-3)*3 && ship.y==20);
            for (int id:{3,4,5}) CHECK(game.unit(id)->transport==2 && game.unit(id)->x==ship.x && game.unit(id)->y==ship.y);
            int steps=0;
            for (const auto& move:game.worldActions()) if (move.actor==ship.id) {
                ++steps;CHECK(move.before.size()==move.after.size());
                for (int id:{2,3,4,5}) CHECK(std::any_of(move.after.begin(),move.after.end(),[&](const Unit& u){
                    return u.id==EntityId(id) && u.x==move.x && u.y==move.y;
                }));
            }
            CHECK(steps==3);
        }
        if (i==3) {
            auto bad=game.snapshot();field(field(actor(bad,2),"voyage"),"stage")=json("\"landing\"");rejects(game,bad);
            bad=game.snapshot();field(actor(bad,1),"voyage")=actor(bad,2)["voyage"];rejects(game,bad);
            bad=game.snapshot();field(field(actor(bad,2),"voyage"),"request_posture")=number(5);rejects(game,bad);
        }
        if (i==7) {
            CHECK(ship.voyage->stage==VoyageStage::Landing && ship.moves==0 && ship.x==28);
            CHECK(game.unit(3)->transport==2 && !game.unit(4)->transport && !game.unit(5)->transport);
        }
        if (i==8) CHECK(!game.unit(3)->transport && game.unit(3)->x==29 && game.cityAt(29,20) && game.cityAt(29,20)->owner==2);
    }
    CHECK(game.unit(2)->x==16 && game.unit(2)->y==20 && game.cities().size()==3);

    // Compare the original port stack tests using an empty ship and a fixed later-slot roster.
    const auto reference=read("tests/fixtures/sea_transport.json");
    for (const auto& row:reference["port_stacks"].array) {
        auto test=scene;auto& setup=field(test,"setup");auto& units=field(setup,"units").array;
        units.erase(std::remove_if(units.begin(),units.end(),[](const auto& u){return u["id"].asInt()>=3;}),units.end());
        auto& ship=actor(setup,2);field(ship,"roster_slot")=number(0);field(ship,"x")=number(16);
        int id=3;for (const auto& item:row["stack"].array) {
            auto member=json(R"({"owner":2,"x":16,"y":20,"activity":"sentry"})");
            field(member,"type")=item;field(member,"id")=number(id++);units.push_back(member);
        }
        for (auto type:{"sail","trireme"}) {
            field(actor(setup,2),"type")=json(std::string("\"")+type+"\"");
            auto trial=start(rules,limits,test);advance(trial);
            CHECK((trial.unit(2)->x!=16)==row["departs"].boolean);
            if (row["departs"].boolean) {
                const auto cargo=std::count_if(trial.units().begin(),trial.units().end(),[](const Unit& u){return u.transport==2;});
                CHECK(cargo==rules.units[size_t(rules.unit(type))].capacity);
                CHECK(std::any_of(trial.units().begin(),trial.units().end(),[&](const Unit& u){return u.transport==2 && !rules.units[size_t(u.type)].foundCity;}));
            }
        }
    }
    // One military passenger at sea. Each rectangle is the only possible landing.
    for (const auto& row:reference["shores"].array) {
        auto test=scene;auto& setup=field(test,"setup");
        auto rect=json(R"({"terrain":"grassland","x":30,"width":5,"height":1})");
        field(rect,"y")=row["y"];field(rect,"width")=row["area"];field(setup,"terrain_rectangles").array={rect};
        field(setup,"cities").array.clear();
        auto& units=field(setup,"units").array;
        units.erase(std::remove_if(units.begin(),units.end(),[](const auto& u){return u["id"].asInt()>3;}),units.end());
        for (int id:{2,3}) {auto& u=actor(setup,id);field(u,"x")=number(29);field(u,"y")=row["y"];field(u,"roster_slot")=number(id-2);}
        field(actor(setup,3),"transport")=number(2);
        auto trial=start(rules,limits,test);advance(trial);
        CHECK((trial.unit(3)->transport==0)==row["unload"].boolean);
    }

    auto contact=scene;auto& human=actor(field(contact,"setup"),1);
    field(human,"x")=number(30);field(human,"y")=number(20);
    auto landing=start(rules,limits,contact);
    for (int n=0;n<10 && !landing.turnPending();++n) advance(landing);
    CHECK(landing.turnPending() && landing.audience().owner==2 && landing.unit(3)->transport==2);
    const auto paused=landing.snapshot();
    CHECK(landing.unit(2)->voyage->stage==VoyageStage::Landing);
    Game resume(rules,limits);CHECK(resume.restore(paused,error));
    Command decline{Order::Audience,0,2,0,"decline"};CHECK(resume.apply(decline,error) && landing.apply(decline,error));
    CHECK(!landing.turnPending() && encode(resume.snapshot())==encode(landing.snapshot()));
    auto disabled=rules;disabled.rivalTransport.enabled=false;field(field(disabled.source,"rival_transport"),"enabled")=json("false");
    auto idle=start(disabled,limits,scene);advance(idle);CHECK(!idle.unit(2)->voyage && idle.unit(2)->x==18);
    // An adjacent rival ship must reach the port by sea, including across the wrapped seam.
    auto seam=scene;auto& setup=field(seam,"setup");
    field(setup,"terrain_rectangles").array={json(R"({"terrain":"grassland","x":0,"y":17,"width":5,"height":7})")};
    for (auto& c:field(setup,"cities").array) field(c,"x")=number(c["id"].asInt()==20 ? 0 : 3);
    for (auto& u:field(setup,"units").array) {
        const int id=u["id"].asInt();
        if (id!=1) field(u,"x")=number(id==2 ? rules.width-2 : id==5 || id==8 ? 0 : 3);
    }
    auto wrapped=start(rules,limits,seam);advance(wrapped);
    CHECK(wrapped.unit(2)->x==0 && wrapped.unit(2)->voyage->requestPosture==5);
    auto weak=scene;auto& weakUnits=field(field(weak,"setup"),"units").array;
    weakUnits.erase(std::remove_if(weakUnits.begin(),weakUnits.end(),[](const auto& u){return u["id"].asInt()>=6;}),weakUnits.end());
    auto noPort=start(rules,limits,weak);advance(noPort);CHECK(noPort.unit(2)->x==18 && !noPort.unit(2)->voyage);
    std::cout<<"Rival transport decisions, expedition, replay and saved landing passed\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
