#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace firstdawn;
using J=scrp::JsonValue;
namespace {
J read(const std::string& path) {
    std::ifstream input(path);J value;
    if (!input || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(input),{}),value)) throw std::runtime_error(path);
    return value;
}
J parse(const std::string& s) {J value;if (!scrp::Json::parse(s,value)) throw std::runtime_error(s);return value;}
J& field(J& value,const std::string& name) {
    for (auto& entry:value.object) if (entry.first==name) return entry.second;
    value.object.emplace_back(name,J{});return value.object.back().second;
}
std::string dump(const J& value) {std::string text;if (!scrp::Json::stringify(value,text)) throw std::runtime_error("JSON");return text;}
#define CHECK(x) do {if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)

void checkFarAssault(const Rules& stock,const Limits& limits) {
    const auto sample=read("tests/fixtures/far_land_routes.json");
    auto position=read("tests/scenarios/far_assault.json");
    position.object.erase(std::remove_if(position.object.begin(),position.object.end(),[](const auto& p){return p.first=="expect";}),position.object.end());
    field(position,"commands").array.resize(1); // Keep the initial research choice.
    auto point=[](const J& j)->RoutePoint {return {j.at(0).asInt(),j.at(1).asInt()};};
    const auto goal=point(sample["target"]),obstacle=point(sample["obstacle"]);
    const auto flood=parse(R"({"setup":{"tiles":[{"x":30,"y":15,"terrain":"ocean"}]},"commands":[]})");
    for (bool improved:{false,true}) {
        auto source=stock.source;field(field(source,"movement"),"improved_rival_routes").boolean=improved;
        Rules rules;std::string error;CHECK(rules.parse(source,error));
        for (bool obstructed:{false,true}) {
            Game game(rules,limits);game.newGame(1);
            if (!game.scenario(position,error)) throw std::runtime_error(error);
            std::vector<RoutePoint> steps;std::optional<Game> resumed;
            while (game.cityAt(goal.first,goal.second)->owner!=3 && game.turn()<18) {
                if (!game.apply({Order::EndTurn},error)) throw std::runtime_error(error);
                CHECK(game.audience().owner<0);
                for (const auto& action:game.worldActions()) if (action.actor==30) {
                    steps.emplace_back(action.x,action.y);
                    if (obstructed && steps.size()>size_t(sample["block_after"].asInt())) CHECK(steps.back()!=obstacle);
                }
                if (resumed) {
                    CHECK(resumed->apply({Order::EndTurn},error));
                    CHECK(dump(game.snapshot())==dump(resumed->snapshot()));
                } else if (steps.size()==size_t(sample["block_after"].asInt())) {
                    if (obstructed) {
                        CHECK(game.scenario(flood,error));
                    }
                    auto saved=game.snapshot();CHECK(saved.contains("land_route_field")==!improved);
                    resumed.emplace(rules,limits);CHECK(resumed->restore(saved,error));
                    if (!improved) {
                        auto bad=saved;field(field(bad,"land_route_field"),"costs").array.front().number=128;
                        CHECK(!resumed->restore(bad,error));
                        bad=saved;field(field(bad,"land_route_field"),"costs").array.pop_back();
                        CHECK(!resumed->restore(bad,error));
                        auto old=saved;old.object.erase(std::remove_if(old.object.begin(),old.object.end(),[](const auto& e){return e.first=="land_route_field";}),old.object.end());
                        auto& nav=field(field(field(old,"rules"),"rival_land"),"local_navigation").object;
                        nav.erase(std::remove_if(nav.begin(),nav.end(),[](const auto& e){return e.first.rfind("sector_",0)==0;}),nav.end());
                        Game legacy(rules,limits);CHECK(legacy.restore(old,error));CHECK(!legacy.snapshot().contains("land_route_field"));
                    }
                }
            }
            CHECK(resumed && game.cityAt(goal.first,goal.second)->owner==3 && !steps.empty() && steps.back()==goal);
            if (!improved) {
                const auto& expected=sample[obstructed ? "obstructed" : "ordinary"];
                CHECK(steps.size()==expected.size() && game.turn()==12);
                for (size_t i=0;i<steps.size();++i) CHECK(steps[i]==point(expected.at(i)));
            } else {
                CHECK(steps.size()==22 && game.turn()==11);
                CHECK(steps.at(sample["block_after"].asInt())==(obstructed ? RoutePoint(29,15) : obstacle));
            }
            std::cout<<(improved ? "Weighted" : "DOS")<<(obstructed ? " blocked" : " ordinary")
                     <<" assault: "<<steps.size()<<" steps in "<<game.turn()<<" turns\n";
        }
        if (!improved) {
            auto meeting=position;
            auto& scout=field(field(meeting,"setup"),"units").array.front();
            field(scout,"x").number=27;field(scout,"y").number=20;
            Game game(rules,limits);game.newGame(1);CHECK(game.scenario(meeting,error));
            for (int i=0;i<6 && game.audience().owner<0;++i) CHECK(game.apply({Order::EndTurn},error));
            CHECK(game.turnPending() && game.audience().owner==3 && game.unit(30)->landTargetX==goal.first);
            auto paused=game.snapshot();CHECK(paused.contains("land_route_field"));
            Game loaded(rules,limits);CHECK(loaded.restore(paused,error));
            const Command reply{Order::Audience,0,3,0,"decline"};
            CHECK(game.apply(reply,error) && loaded.apply(reply,error));
            CHECK(dump(game.snapshot())==dump(loaded.snapshot()));
            loaded.newGame(1);CHECK(!loaded.snapshot().contains("land_route_field"));

            // The rival compatibility switch leaves player GoTo on the weighted path.
            auto player=position;auto& setup=field(player,"setup");
            field(setup,"units")=parse(R"([{"id":1,"type":"chariot","x":23,"y":24}])");
            auto& base=field(setup,"cities").array.back();field(base,"x").number=19;field(base,"y").number=34;
            CHECK(loaded.scenario(player,error));CHECK(loaded.apply({Order::GoTo,1,goal.first,goal.second},error));
            std::vector<RoutePoint> path;
            for (int allowance=1;allowance<=11;++allowance) {
                for (const auto& action:loaded.worldActions()) if (action.actor==1) path.emplace_back(action.x,action.y);
                if (allowance==4) {CHECK(path.size()==8 && loaded.unit(1)->goTo);CHECK(loaded.scenario(flood,error));}
                if (allowance<11) CHECK(loaded.apply({Order::EndTurn},error));
            }
            CHECK(!loaded.unit(1)->goTo && path.size()==22 && path.back()==goal && path[8]==RoutePoint(29,15));
        }
    }
    Game invalid(stock,limits);invalid.newGame(1);
    field(field(field(position,"setup"),"terrain_rectangles").array.front(),"width").number=80;
    std::string error;CHECK(!invalid.scenario(position,error));
}
}
int main() {try {
    Rules rules;Limits limits;std::string error;
    CHECK(scrp::Vfs::mountDir("assets"));CHECK(rules.load(error));CHECK(limits.load(error));
    checkFarAssault(rules,limits);
    auto make=[&](const J& scene) {Game g(rules,limits);g.newGame(1);if (!g.scenario(scene,error)) throw std::runtime_error(error);return g;};
    auto turn=[&](Game& g){if (!g.apply({Order::EndTurn},error)) throw std::runtime_error(error);};
    auto reload=[&](const Game& g){Game copy(rules,limits);CHECK(copy.restore(g.snapshot(),error));return copy;};
    const auto scene=read("tests/scenarios/goto.json"), sample=read("tests/fixtures/travel_routes.json");
    CHECK(dump(scene["setup"]["tiles"])==dump(sample["tiles"]));
    auto direct=make(scene);
    CHECK(direct.apply({Order::GoTo,1,30,24},error));CHECK(direct.unit(1)->x==26 && direct.unit(1)->goTo);
    auto copy=reload(direct);
    for (int t=0;t<2;++t) {turn(direct);turn(copy);CHECK(dump(direct.snapshot())==dump(copy.snapshot()));}
    CHECK(direct.unit(1)->x==30 && direct.unit(1)->y==24 && !direct.unit(1)->goTo);
    // Charge the actual steps returned by each DOS dispatcher to the same unit.
    for (const char* key:{"dos_player","dos_rival"}) {
        auto classic=make(scene);
        for (const auto& step:sample[key].array) {
            const int x=step.at(0).asInt(),y=step.at(1).asInt();
            for (int attempt=0;attempt<2;++attempt) {
                const auto& u=*classic.unit(1);if (!u.moves) turn(classic);
                CHECK(classic.apply({Order::Move,1,x-classic.unit(1)->x,y-classic.unit(1)->y},error));
                if (classic.unit(1)->x==x && classic.unit(1)->y==y) break;
            }
            CHECK(classic.unit(1)->x==x && classic.unit(1)->y==y);
        }
        CHECK(classic.turn()==2 && !classic.unit(1)->goTo);
    }
    auto classicRules=rules.source;field(field(classicRules,"movement"),"improved_human_routes").boolean=false;
    Rules original;CHECK(original.parse(classicRules,error));Game native(original,limits);native.newGame(1);CHECK(native.scenario(scene,error));
    CHECK(native.apply({Order::GoTo,1,30,24},error));
    Game resumedNative(original,limits);CHECK(resumedNative.restore(native.snapshot(),error));
    CHECK(resumedNative.unit(1)->goTo==native.unit(1)->goTo);
    size_t compared=0;
    while (true) {
        for (const auto& action:native.worldActions()) if (action.actor==1 && action.kind==WorldActionKind::Move) {
            const auto& step=sample["dos_player"].at(compared++);
            CHECK(action.x==step.at(0).asInt() && action.y==step.at(1).asInt());
        }
        if (!native.unit(1)->goTo) break;
        CHECK(native.turn()<10);turn(native);
    }
    CHECK(compared==sample["dos_player"].size());
    auto bad=make(scene).snapshot();
    field(field(bad,"units").array.front(),"goto_destination")=parse(R"({"x":80,"y":0})");
    CHECK(!direct.restore(bad,error));CHECK(direct.unit(1)->x==30);
    auto legacy=make(scene).snapshot();auto& movement=field(field(legacy,"rules"),"movement");
    field(movement,"dos_improved_rival_routes").boolean=!rules.dosImprovedRivalRoutes;
    CHECK(!direct.restore(legacy,error));
    auto& move=movement.object;
    move.erase(std::remove_if(move.begin(),move.end(),[](const auto& f){return f.first=="dos_improved_rival_routes";}),move.end());
    CHECK(direct.restore(legacy,error));
    move.erase(std::remove_if(move.begin(),move.end(),[](const auto& f){return f.first=="improved_rival_routes";}),move.end());
    CHECK(direct.restore(legacy,error));CHECK(!direct.unit(1)->goTo);
    auto change=scene;
    auto& setup=field(change,"setup");
    field(setup,"tiles")=parse(R"([{"x":25,"y":24,"terrain":"ocean"}])");
    auto water=make(change);CHECK(!water.apply({Order::GoTo,1,25,24},error));CHECK(water.unit(1)->moves==6);
    CHECK(water.apply({Order::GoTo,1,30,24},error));CHECK(water.unit(1)->goTo);
    CHECK(water.apply({Order::Activate,1},error));CHECK(!water.unit(1)->goTo);
    auto& squad=field(setup,"units").array;field(squad.front(),"x").number=79;
    auto seam=make(change);CHECK(seam.apply({Order::GoTo,1,1,24},error));CHECK(seam.unit(1)->x==1 && !seam.unit(1)->goTo);
    for (const auto& domain:{std::string("sail"),std::string("fighter")}) {
        auto probe=scene;auto& s=field(probe,"setup");field(field(s,"units").array[0],"type").str=domain;
        field(s,"default_terrain").str="ocean";
        field(s,"tiles")=parse(R"([{"x":12,"y":32,"terrain":"plains"},{"x":66,"y":40,"terrain":"plains"},{"x":26,"y":24,"terrain":"plains"}])");
        auto g=make(probe);
        CHECK(g.apply({Order::GoTo,1,26,24},error)==(domain=="fighter"));
        if (domain=="sail") {CHECK(g.apply({Order::GoTo,1,27,24},error));CHECK(g.unit(1)->x==27);}
    }
    auto rail=scene;auto& line=field(field(rail,"setup"),"tiles");
    line=parse("[]");for (int x=24;x<=31;++x) line.array.push_back(parse("{\"x\":"+std::to_string(x)+",\"y\":24,\"road\":true,\"railroad\":true}"));
    auto autoRail=make(rail);CHECK(autoRail.apply({Order::GoTo,1,31,24},error));CHECK(autoRail.unit(1)->x==30 && !autoRail.unit(1)->moves);
    auto manualRail=make(rail);CHECK(manualRail.apply({Order::Move,1,1,0},error));CHECK(manualRail.unit(1)->moves==6);
    auto roads=scene;auto& roadSetup=field(roads,"setup");
    field(field(roadSetup,"units").array[0],"x").number=25;
    auto& roadTiles=field(roadSetup,"tiles").array;roadTiles.clear();
    for (int y=22;y<=24;++y) for (int x=25;x<=30;++x) {
        if (y==22 || x==25 || x==30)
            roadTiles.push_back(parse("{\"x\":"+std::to_string(x)+",\"y\":"+std::to_string(y)+",\"road\":true}"));
    }
    auto detour=make(roads);CHECK(detour.apply({Order::GoTo,1,30,24},error));
    CHECK(detour.worldActions().size()==6 && detour.unit(1)->goTo);
    for (const auto& action:detour.worldActions()) CHECK(detour.tile(action.x,action.y)->road);
    turn(detour);CHECK(detour.unit(1)->x==30 && detour.unit(1)->y==24 && detour.unit(1)->moves==5);
    auto fog=scene;auto& fogSetup=field(fog,"setup");
    field(fogSetup,"explored").boolean=false;
    field(fogSetup,"tiles")=parse(R"([{"x":28,"y":24,"terrain":"ocean","explored":false}])");
    auto explorer=make(fog);
    CHECK(!explorer.tile(28,24)->explored && explorer.apply({Order::GoTo,1,30,24},error));
    for (int t=0;t<4 && explorer.unit(1)->goTo;++t) {
        turn(explorer);for (const auto& action:explorer.worldActions()) if (action.actor==1) CHECK(action.x!=28 || action.y!=24);
    }
    CHECK(explorer.unit(1)->x==30 && explorer.unit(1)->y==24);
    auto enemy=scene;auto& units=field(field(enemy,"setup"),"units").array;
    units.push_back(parse(R"({"id":3,"type":"militia","owner":3,"x":25,"y":24})"));
    auto safe=make(enemy);CHECK(!safe.apply({Order::GoTo,1,25,24},error));CHECK(safe.unit(3) && safe.audience().owner<0);

    auto assault=read("tests/scenarios/rival_routes.json");
    field(assault,"commands")=parse("[]");
    assault.object.erase(std::remove_if(assault.object.begin(),assault.object.end(),[](const auto& p){return p.first=="expect";}),assault.object.end());
    auto& campaign=field(assault,"setup");field(campaign,"tiles")=sample["tiles"];
    auto& cities=field(campaign,"cities").array;
    auto& invader=field(campaign,"units").array[1];
    field(invader,"type").str="chariot";field(invader,"x").number=24;field(invader,"y").number=24;
    auto& garrison=field(campaign,"units").array[2];field(garrison,"x").number=24;field(garrison,"y").number=24;
    field(cities[0],"x").number=30;field(cities[0],"y").number=24;
    field(cities[1],"x").number=24;field(cities[1],"y").number=24;
    field(field(campaign,"foreign_exploration").array[0],"cells")=parse("[1950]");
    field(campaign,"explored").boolean=true;
    auto rival=make(assault);std::vector<std::pair<int,int>> trace;
    for (int n=0;n<3;++n) {turn(rival);for (const auto& action:rival.worldActions()) if (action.actor==30) trace.emplace_back(action.x,action.y);}
    CHECK(rival.cityAt(30,24)->owner==3 && trace.size()==sample["plain_route"].size());
    for (size_t i=0;i<trace.size();++i) {
        const auto& step=sample["plain_route"].at(i);
        CHECK(trace[i]==std::make_pair(step.at(0).asInt(),step.at(1).asInt()));
    }

    // A vertical lake separates the armies. The only short passage is eleven rows north.
    auto& lake=field(campaign,"tiles");lake=parse("[]");
    for (int y=14;y<=39;++y) lake.array.push_back(parse("{\"x\":31,\"y\":"+std::to_string(y)+",\"terrain\":\"ocean\"}"));
    field(cities[0],"x").number=39;
    field(field(campaign,"foreign_exploration").array[0],"cells")=parse("[1959]");
    field(invader,"land_destination")=parse(R"({"x":39,"y":24})");
    auto far=make(assault);bool wentNorth=false;
    for (int n=0;n<22 && far.cityAt(39,24)->owner!=3;++n) {
        turn(far);
        for (const auto& action:far.worldActions()) if (action.actor==30 && action.y<=13) wentNorth=true;
        if (n==3) far=reload(far);
    }
    CHECK(wentNorth && far.cityAt(39,24)->owner==3);
    auto& scout=field(campaign,"units").array[0];field(scout,"x").number=27;field(scout,"y").number=20;
    auto paused=make(assault);bool met=false;
    for (int n=0;n<24 && paused.cityAt(39,24)->owner!=3;++n) {
        turn(paused);
        if (paused.audience().owner>=0) {
            CHECK(paused.turnPending() && paused.unit(30)->landTargetX==39);
            auto resumed=reload(paused);
            const Command reply{Order::Audience,0,paused.audience().owner,0,"decline"};
            CHECK(paused.apply(reply,error));CHECK(resumed.apply(reply,error));
            CHECK(dump(paused.snapshot())==dump(resumed.snapshot()));met=true;
        }
    }
    CHECK(met && paused.cityAt(39,24)->owner==3);
    std::cout<<"GoTo, DOS movement comparisons, distant assaults and saves passed\n";return 0;
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
