#include "SeaWorld.h"
#include "game/WorldReplay.h"

using namespace fleettest;
namespace {
J str(std::string text) {J value;value.type=J::Type::String;value.str=std::move(text);return value;}
J base(const J& input) {
    auto scene=json(R"({"commands":[],"setup":{"default_terrain":"grassland","huts":[],"cities":[],"units":[],
        "known_technologies":[],"discovery_origins":[],"year":1000}})");
    auto& setup=field(scene,"setup");
    field(setup,"random_state")=input["seed"];field(setup,"turn")=input["turn"];
    field(setup,"explored")=input.contains("explored") ? input["explored"] : json("true");
    field(setup,"money")=input.contains("gold") ? input["gold"] : number(1000);
    if (input.contains("coast")) {
        auto coast=json(R"({"x":0,"y":0,"width":1,"height":50,"terrain":"ocean"})");
        field(coast,"width")=input["coast"];
        auto rects=json("[]");rects.array.push_back(coast);field(setup,"terrain_rectangles")=std::move(rects);
    }
    const auto cities=input.contains("cities") ? input["cities"] : json("[[0,1,40,25,8]]");
    for (const auto& row:cities.array) {
        auto c=json(R"({"production":"barracks"})");
        auto slot=row.at(0).asInt();
        field(c,"id")=number(10+slot);field(c,"name")=str("Town "+std::to_string(slot));
        field(c,"planning_slot")=number(slot);field(c,"owner")=number(row.at(1).asInt()==1 ? 0 : row.at(1).asInt());
        field(c,"x")=row.at(2);field(c,"y")=row.at(3);field(c,"population")=row.at(4);
        field(setup,"cities").array.push_back(std::move(c));
    }
    // Keep the human alive even on fixtures containing only a foreign city. This unit cannot block a search site.
    field(setup,"units")=json(R"([{"id":1,"owner":0,"type":"settlers","x":78,"y":3,"activity":"sentry"}])");
    int id=30;
    for (const auto& xy:input["blockers"].array) {
        auto unit=json(R"({"owner":0,"activity":"sentry"})");
        field(unit,"id")=number(id++);field(unit,"x")=xy.at(0);field(unit,"y")=xy.at(1);
        field(unit,"type")=str(xy.at(0).asInt()<input["coast"].asInt() ? "sail" : "militia");
        field(setup,"units").array.push_back(std::move(unit));
    }
    for (const auto& tech:input["discoveries"].array) {
        auto origin=json(R"({"owner":0})");field(origin,"technology")=tech;
        field(setup,"known_technologies").array.push_back(tech);
        field(setup,"discovery_origins").array.push_back(std::move(origin));
    }
    return scene;
}
bool raidNotice(const std::string& key) {
    return key=="world.uprising" || key=="world.native_unrest" || key=="world.guerrillas" || key=="world.pirates_land";
}
std::vector<std::string> notices(const Game& game) {
    std::vector<std::string> result;
    for (const auto& e:game.turnEvents()) if (raidNotice(e.key)) {
        CHECK(e.focus && e.arguments.size()==1 && e.arguments[0].first=="city" && !e.arguments[0].second.empty());
        result.push_back(e.key);
    }
    return result;
}
void roundTrip(Game& game) {
    auto saved=game.snapshot();std::string error;
    if (!game.restore(saved,error)) throw std::runtime_error("Raid save: "+error);
    CHECK(encode(saved)==encode(game.snapshot()));
}
void spawn(const Rules& rules,const Limits& limits,const J& row) {
    const auto& input=row["input"];const auto& expected=row["expected"];
    Game game(rules,limits);game.newGame(1,"romans",input["difficulty"].asInt(0),{},std::nullopt,3);
    std::string error;if (!game.scenario(base(input),error,true)) throw std::runtime_error(error);
    advance(game);
    std::vector<Unit> created;
    for (const auto& event:game.worldActions()) if (event.kind==WorldActionKind::Raid)
        created.insert(created.end(),event.after.begin(),event.after.end());
    CHECK(created.size()==expected["units"].size());
    EntityId ship=0;
    for (size_t i=0;i<created.size();++i) {
        const auto& ref=expected["units"].at(i);const auto& u=created[i];
        CHECK(u.owner==game.barbarianOwner() && rules.units[size_t(u.type)].id==ref.at(0).str);
        CHECK(u.x==ref.at(1).asInt() && u.y==ref.at(2).asInt() && !u.moves);
        CHECK((u.activity==Activity::Sentry)==ref.at(3).boolean && (u.seenBy.count(0)!=0)==ref.at(4).boolean);
        if (rules.units[size_t(u.type)].domain==Domain::Sea) ship=u.id;
        CHECK(u.transport==(ref.at(3).boolean ? ship : 0));
    }
    auto actual=notices(game);
    actual.erase(std::remove(actual.begin(),actual.end(),"world.pirates_land"),actual.end());
    CHECK(actual.size()==expected["notices"].size());
    for (size_t i=0;i<actual.size();++i) CHECK(actual[i]==expected["notices"].at(i).str);
    if (!created.empty()) roundTrip(game);
    else if (!input.contains("cities")) {
        auto controlRules=rules;
        std::fill(std::begin(controlRules.raids.firstTurn),std::end(controlRules.raids.firstTurn),INT32_MAX);
        auto controlScene=base(input);
        field(field(controlScene,"setup"),"random_state")=expected["random_state"];
        Game control(controlRules,limits);control.newGame(1,"romans",input["difficulty"].asInt(0),{},std::nullopt,3);
        if (!control.scenario(controlScene,error,true)) throw std::runtime_error(error);
        advance(control);
        CHECK(encode(game.snapshot()["random_state"])==encode(control.snapshot()["random_state"]));
    }
}
void decision(const Rules& original,const Limits& limits,const J& row) {
    auto rules=original;
    // Isolate the first owner decision from the previous round's independent city-slot draw.
    rules.raids.firstTurn[0]=10000;
    const auto& in=row["input"];const auto& ref=row["expected"];
    auto scene=base(in);auto& setup=field(scene,"setup");
    field(setup,"turn")=number(in["turn"].asInt()-1);
    auto u=json(R"({"id":20})");
    field(u,"owner")=number(int(rules.civilizations.size()));field(u,"type")=in["type"];
    field(u,"x")=in["at"].at(0);field(u,"y")=in["at"].at(1);
    field(setup,"units").array.push_back(u);
    if (in["cargo"].boolean) {
        auto cargo=u;field(cargo,"id")=number(21);field(cargo,"type")=str("legion");
        field(cargo,"activity")=str("sentry");field(cargo,"transport")=number(20);field(setup,"units").array.push_back(cargo);
    }
    Game game(rules,limits);game.newGame(1,"romans",0,{},std::nullopt,3);
    std::string error;if (!game.scenario(scene,error,true)) throw std::runtime_error(error);
    advance(game);
    const auto order=ref["order"].asInt();const auto* member=game.unit(20);
    if (order==32) {CHECK(!member);return;}
    if (order==0) {
        CHECK(member && member->goTo && member->goTo->first==ref["target"].at(0).asInt() &&
            member->goTo->second==ref["target"].at(1).asInt());
        CHECK(member->x!=in["at"].at(0).asInt() || member->y!=in["at"].at(1).asInt());
        CHECK(game.unit(21)->transport==member->id);
    } else if (order==117) {
        CHECK(member && !member->moves && member->x==in["at"].at(0).asInt() && member->y==in["at"].at(1).asInt());
        CHECK(game.unit(21) && !game.unit(21)->transport);
        CHECK(notices(game).size()==ref["notices"].size());
        if (ref["notices"].size()) CHECK(notices(game).front()==ref["notices"].at(0).str);
    } else {
        CHECK(order>=1 && order<=8);
        const auto first=std::find_if(game.worldActions().begin(),game.worldActions().end(),[](const WorldAction& a){return a.actor==20;});
        CHECK(first!=game.worldActions().end());
        CHECK(std::make_pair(first->dx,first->dy)==rules.rivalOpening.directions[size_t(order-1)]);
    }
    roundTrip(game);
}
void crossing(const Rules& rules,const Limits& limits) {
    for (bool reef:{false,true}) {
        auto script=read("tests/scenarios/pirate_landing.json");
        if (reef) field(field(script,"setup"),"terrain_rectangles").array.push_back(
            json(R"({"x":32,"y":23,"width":1,"height":5,"terrain":"hills"})"));
        auto game=start(rules,limits,script,true);
        advance(game);
        const auto ship=std::find_if(game.units().begin(),game.units().end(),[&](const Unit& u){return u.type==rules.unit("sail");});
        CHECK(ship!=game.units().end() && ship->goTo);
        const auto id=ship->id;
        CHECK(ship->x==27 && ship->y==25);
        auto resumed=game;roundTrip(resumed);
        int alarms=0;
        bool passedReef=false;
        for (int i=0;i<(reef ? 12 : 6) && game.unit(id);++i) {
            advance(game);advance(resumed);
            CHECK(encode(game.snapshot())==encode(resumed.snapshot()));
            CHECK(notices(game)==notices(resumed));
            for (const auto& action:game.worldActions()) if (action.actor==id && action.kind==WorldActionKind::Move &&
                action.x==32 && (action.y<23 || action.y>27)) passedReef=true;
            for (const auto& key:notices(game)) if (key=="world.pirates_land") ++alarms;
        }
        CHECK(alarms==1 && !game.unit(id) && (!reef || passedReef));
        CHECK(std::any_of(game.units().begin(),game.units().end(),[&](const Unit& u){
            return u.owner==game.barbarianOwner() && !u.transport && u.x>=40 && rules.units[size_t(u.type)].domain==Domain::Land;
        }));
    }
}
void customMaps(const Rules& rules,const Limits& limits) {
    const auto noRaid=[](const Game& game) {
        return std::none_of(game.worldActions().begin(),game.worldActions().end(),[](const WorldAction& a){return a.kind==WorldActionKind::Raid;});
    };
    auto lake=base(json(R"({"turn":151,"seed":2,"gold":0})"));
    auto& setup=field(lake,"setup");
    field(setup,"tiles")=json(R"([{"x":3,"y":20,"terrain":"ocean"}])");
    auto game=start(rules,limits,lake,true);advance(game);CHECK(noRaid(game));
    auto capped=limits;capped.units=4;
    game=start(rules,capped,base(json(R"({"turn":151,"seed":2,"coast":20})")),true);
    advance(game);CHECK(noRaid(game) && game.units().size()==1);
    auto enlarged=rules;enlarged.raids.citySlots=131072;
    auto sparse=base(json(R"({"turn":150,"seed":9000,"cities":[[117713,1,40,25,8]]})"));
    game=start(enlarged,limits,sparse,true);advance(game);CHECK(!noRaid(game));
    game=start(rules,limits,read("tests/scenarios/land_uprising.json"),true);
    auto old=game.snapshot();erase(field(old,"rules"),"barbarian_raids");
    std::string error;if (!game.restore(old,error)) throw std::runtime_error(error);
    advance(game);CHECK(!noRaid(game));roundTrip(game);
}
void reportedStack(const Rules& rules,const Limits& limits) {
    auto game=start(rules,limits,read("tests/scenarios/land_uprising.json"),true);
    advance(game);
    WorldReplay replay;replay.begin(game,0,1,1,false);
    CHECK(replay.active() && replay.current()->kind==WorldActionKind::Raid);
    const auto sprites=game.foreignMapUnits(replay.units(),replay.cities(),0,false);
    CHECK(sprites.size()==1);
    const auto& group=replay.current()->after;
    CHECK(group.size()==3 && std::any_of(group.begin(),group.end(),[&](const Unit& u){return sprites.count(u.id);}));
    auto scene=read("tests/scenarios/land_uprising.json");field(field(scene,"setup"),"explored")=json("false");
    game=start(rules,limits,scene,true);advance(game);replay.begin(game,0,1,1,false);
    CHECK(!replay.active() || replay.current()->kind!=WorldActionKind::Raid);
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    const auto facts=read("tests/fixtures/barbarian_raids.json");
    for (const auto& row:facts["spawns"].array) {
        try {spawn(rules,limits,row);} catch (const std::exception& e) {throw std::runtime_error(encode(row["input"])+" "+e.what());}
    }
    for (const auto& row:facts["decisions"].array) {
        try {decision(rules,limits,row);} catch (const std::exception& e) {throw std::runtime_error(encode(row["input"])+" "+e.what());}
    }
    crossing(rules,limits);customMaps(rules,limits);reportedStack(rules,limits);
    std::cout<<facts["spawns"].size()<<" DOS spawn cases and "<<facts["decisions"].size()<<" DOS first orders passed\n";
    return 0;
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
