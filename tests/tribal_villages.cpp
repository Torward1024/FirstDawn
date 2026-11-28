#include "SeaWorld.h"
#include "data/Visuals.h"
#include "game/WorldGeneration.h"
#include <iomanip>
#include <sstream>

using namespace fleettest;
namespace {
J stringValue(const std::string& value) {J row;row.type=J::Type::String;row.str=value;return row;}

void restore(Game& game,const J& snapshot) {
    std::string error;
    if (!game.restore(snapshot,error)) throw std::runtime_error("Village save: "+error);
}
void roundTrip(Game& game) {
    const auto saved=game.snapshot();
    restore(game,saved);
    CHECK(encode(game.snapshot())==encode(saved));
}
void placement(const Rules& rules,const Limits& limits,const J& rows) {
    for (const auto& row:rows.array) {
        const int seed=row["seed"].asInt();
        Game game(rules,limits);game.newGame(seed,"romans",-1,{},std::nullopt,3);
        uint64_t digest=14695981039346656037ull;int count=0;
        for (int y=0;y<rules.height;++y) for (int x=0;x<rules.width;++x) {
            const bool site=worldHut(seed,x,y,rules.height);
            digest=(digest^uint64_t(site))*1099511628211ull;count+=site;
            CHECK(game.hasHut(x,y)==(site && rules.terrains[size_t(game.tile(x,y)->terrain)].land));
        }
        std::ostringstream hex;hex<<std::hex<<std::setfill('0')<<std::setw(16)<<digest;
        CHECK(count==row["count"].asInt() && hex.str()==row["digest"].str);
    }
}

J coordinates(int x,int y) {
    auto row=json("{}");field(row,"x")=number(x);field(row,"y")=number(y);return row;
}
void coasts(const Rules& rules,const J& facts) {
    for (const auto& ref:facts["generated"].array) {
        const auto& settings=ref["settings"];
        uint64_t seed=0;CHECK(scrp::Json::readUInt64(ref["seed"],seed));
        const auto world=generateWorld(rules,uint32_t(seed),{
            settings.at(0).asInt(),settings.at(1).asInt(),settings.at(2).asInt(),settings.at(3).asInt()});
        for (int side=0;side<2;++side) {
            const int x=side ? rules.width-1 : 0;int ocean=0;
            for (int y=2;y<rules.height-2;++y) ocean+=world.terrain[size_t(y)*rules.width+x]==rules.terrain("ocean");
            CHECK(ocean==ref["ocean"].at(size_t(side)).asInt() && ocean==rules.height-4);
        }
    }
}
void atlas(const Rules& rules,const J& rows) {
    Visuals visuals;std::string error;CHECK(visuals.load(rules,error) && visuals.improvements.hut);
    CHECK(rows.size()==2);
    const SpriteLayer* layers[]={&*visuals.improvements.hut,&visuals.improvements.fortress};
    for (size_t i=0;i<rows.size();++i) {
        const auto& layer=*layers[i];const auto& fact=rows.at(i);const auto& rect=fact.at(2);
        CHECK(layer.atlas=="civ1_map" && layer.source.x==rect.at(0).asInt() && layer.source.y==rect.at(1).asInt());
        CHECK(layer.source.w==rect.at(2).asInt() && layer.source.h==rect.at(3).asInt());
        CHECK(layer.destination.x==fact.at(0).asInt() && layer.destination.y==fact.at(1).asInt());
        CHECK(layer.destination.w==layer.source.w && layer.destination.h==layer.source.h);
    }
}
void travelAndMigration(const Rules& rules,const Limits& limits) {
    auto scene=read("tests/scenarios/five_villages.json");auto& setup=field(scene,"setup");
    field(setup,"default_terrain")=stringValue("ocean");
    field(setup,"terrain_rectangles")=json(R"([{"x":17,"y":17,"width":3,"height":1,"terrain":"grassland"},
        {"x":33,"y":18,"width":3,"height":3,"terrain":"grassland"}])");
    field(setup,"tiles")=json("[]");field(setup,"huts")=json(R"([{"x":18,"y":17},{"x":34,"y":20}])");
    auto& units=field(setup,"units").array;units.resize(1);field(units.front(),"type")=stringValue("cavalry");
    auto game=start(rules,limits,scene,true);auto saved=game.snapshot();
    CHECK(saved["reduced_hut_sites"].size()==1);
    auto bad=saved;field(bad,"reduced_hut_sites").array.push_back(saved["reduced_hut_sites"].at(0));rejects(game,bad);
    erase(saved,"reduced_hut_sites");  // Rebuild city influence when opening an older save.
    field(field(saved,"replacement_sites"),"cells").array[size_t(17)*rules.width+18].array[0]=number(13);
    // The cavalry rolls for terrain entry before it visits the village.
    // Start one RNG call earlier to reach the native village decision in this fixture.
    field(saved,"random_state")=scrp::Json::uint64Value(2465181532u);
    restore(game,saved);CHECK(game.snapshot()["reduced_hut_sites"].size()==1);
    std::string message;CHECK(game.apply({Order::GoTo,1,19,17},message));
    CHECK(game.pendingTribe()==1 && game.unit(1)->x==18 && game.unit(1)->moves>0 && game.unit(1)->goTo);
    roundTrip(game);bad=game.snapshot();field(bad,"pending_tribe")=number(999);rejects(game,bad);
    const auto moves=game.unit(1)->moves;
    CHECK(game.apply({Order::Skip,1},message) && game.unit(1)->moves==moves && !game.cityAt(18,17));
    CHECK(game.apply({Order::GoTo,1,19,17},message) && game.unit(1)->x==19 && !game.hasHut(18,17));
    roundTrip(game);

    const auto starving=json(R"({"commands":[],"setup":{"default_terrain":"grassland","turn":100,"year":-1000,
        "cities":[{"id":20,"x":30,"y":20,"name":"Outpost","population":1,"food_deficit":1,"production":"barracks"},
                  {"id":30,"x":5,"y":5,"name":"Rome","production":"barracks"}],
        "units":[{"id":1,"type":"militia","x":5,"y":5}],"huts":[{"x":33,"y":22}]}})");
    auto outpost=start(rules,limits,starving,true);
    CHECK(outpost.snapshot()["reduced_hut_sites"].size()==1);
    advance(outpost);
    CHECK(!outpost.cityAt(30,20) && outpost.hasHut(33,22) && outpost.snapshot()["reduced_hut_sites"].size()==0);
    roundTrip(outpost);
}
void encounter(const Game& initial,const J& row) {
    const auto& input=row["input"];const auto& expected=row["expected"];
    const int x=input.contains("at") ? input["at"].at(0).asInt() : 16;
    const int y=input.contains("at") ? input["at"].at(1).asInt() : 16;
    const bool barbarian=input.contains("owner") && input["owner"].asInt()==0;
    auto script=json(R"({"setup":{"default_terrain":"grassland","explored":true,"money":2,
        "turn":10,"year":-3800,"units":[],"cities":[],"tiles":[],"huts":[],"known_technologies":[]},"commands":[]})");
    auto& setup=field(script,"setup");
    for (const auto key:{"turn","year"}) if (input.contains(key)) field(setup,key)=input[key];
    field(setup,"random_state")=input["seed"];
    if (input.contains("known")) {
        field(setup,"known_technologies")=input["known"];
        for (const auto& tech:input["known"].array) if (tech.str=="future_tech") field(setup,"future_technologies")=number(1);
    }
    field(setup,"huts").array.push_back(coordinates(x,y));
    const auto cities=input.contains("cities") ? input["cities"] : json("[[1,7,8]]");
    for (size_t i=0;i<cities.size();++i) {
        const auto& c=cities.at(i);
        auto city=coordinates(c.at(1).asInt(),c.at(2).asInt());field(city,"id")=number(30+int(i));
        field(city,"name")=stringValue("City "+std::to_string(i));field(city,"production")=stringValue("settlers");
        field(city,"owner")=number(c.at(0).asInt()==1 ? 0 : c.at(0).asInt());
        field(setup,"cities").array.push_back(city);
    }
    const int startX=input.contains("from") ? input["from"].at(0).asInt() : x-1;
    const int startY=input.contains("from") ? input["from"].at(1).asInt() : y;
    auto explorer=coordinates(startX,startY);field(explorer,"id")=number(1);
    field(explorer,"type")=input.contains("unit") ? input["unit"] : stringValue("cavalry");
    if (!barbarian && initial.rules().units[size_t(initial.rules().unit(explorer["type"].str))].domain==Domain::Land)
        field(explorer,"moves")=number(3); // Isolate the village dispatcher from the terrain entry roll.
    if (barbarian) {
        // The slot-zero land phase must enter the village on its way to the only city.
        field(explorer,"owner")=number(initial.barbarianOwner());field(setup,"default_terrain")=stringValue("ocean");
        for (int xx=x-1;xx<=x+2;++xx) {
            auto tile=coordinates(xx,y);field(tile,"terrain")=stringValue("grassland");field(setup,"tiles").array.push_back(tile);
        }
    }
    field(setup,"units").array.push_back(explorer);
    for (const auto& t:input["terrain"].array) {
        auto tile=coordinates(t.at(0).asInt(),t.at(1).asInt());field(tile,"terrain")=t.at(2);field(setup,"tiles").array.push_back(tile);
    }
    for (const auto& b:input["blocked"].array) {
        auto u=coordinates(b.at(0).asInt(),b.at(1).asInt());field(u,"type")=stringValue("diplomat");
        field(u,"id")=number(int(setup["units"].size())+1);field(setup,"units").array.push_back(u);
    }
    auto game=initial;std::string message;
    if (!game.scenario(script,message,true)) throw std::runtime_error("Village board: "+message);
    auto state=game.snapshot();
    field(field(state,"replacement_sites"),"cells").array[size_t(y)*game.rules().width+x].array[0]=
        input.contains("quality") ? input["quality"] : number(13);
    restore(game,state);CHECK(game.hasHut(x,y));
    if (barbarian) {
        advance(game);CHECK(!game.hasHut(x,y) && game.unit(1)->x==x && game.unit(1)->y==y);
        CHECK(std::none_of(game.turnEvents().begin(),game.turnEvents().end(),[](const TurnEvent& e){return e.key.rfind("world.hut_",0)==0;}));
        roundTrip(game);return;
    }
    const auto rosterSize=game.units().size();const auto initialKnowledge=game.knownTechnologies();
    const auto future=game.futureTechnologies();
    CHECK(game.apply({Order::Move,1,x-startX,y-startY},message));CHECK(!game.hasHut(x,y));
    const auto result=expected["result"].str;
    CHECK(message==(result=="none" ? "terrain.grassland" : "world.hut_"+result));
    CHECK(game.unit(1) && game.unit(1)->x==x && game.unit(1)->y==y);
    CHECK(game.money()==2u+unsigned(expected["gold"].asInt()));
    if (result=="town") {
        CHECK(game.pendingTribe()==1 && !game.cityAt(x,y));
        roundTrip(game);
        CHECK(!game.apply({Order::EndTurn},message));
        CHECK(!game.apply({Order::FoundCity,99},message));
        if (input["cancel"].boolean) CHECK(game.apply({Order::Skip,1},message));
        else CHECK(game.apply({Order::FoundCity,1,0,0,"Tribal City"},message));
        CHECK(!game.pendingTribe() && game.unit(1));
    }
    uint64_t rng=0;
    CHECK(scrp::Json::readUInt64(game.snapshot()["random_state"],rng));
    CHECK(rng==uint64_t(expected["rng"].number));
    const auto& founded=expected["city"];
    CHECK(bool(game.cityAt(x,y))==!founded.array.empty());
    if (!founded.array.empty()) {
        const auto& fact=founded.at(0);const auto& c=*game.cityAt(x,y);
        CHECK(c.x==fact.at(0).asInt() && c.y==fact.at(1).asInt() && c.population==uint64_t(fact.at(2).asInt()));
        CHECK(c.production==fact.at(3).str && bool(c.buildings.count("palace"))==fact.at(4).boolean && c.name=="Tribal City");
    }
    auto knowledge=initialKnowledge;
    for (const auto& tech:expected["advance"].array) knowledge.insert(tech.str);
    CHECK(game.knownTechnologies()==knowledge && game.futureTechnologies()==future);
    if (result=="scrolls") {
        CHECK(!game.turnEvents().empty() && game.turnEvents().front().key=="world.hut_scrolls");
        if (!expected["advance"].array.empty()) CHECK(game.turnEvents().back().key=="notice.technology_discovered");
    }
    const auto& added=expected["recruits"];
    CHECK(game.units().size()==rosterSize+added.size());
    for (size_t i=0;i<added.size();++i) {
        const auto& fact=added.at(i);const auto& u=game.units()[rosterSize+i];
        const int home=fact.at(5).asInt();
        CHECK(u.owner==(fact.at(0).asInt()==0 ? game.barbarianOwner() : 0));
        CHECK(game.rules().units[size_t(u.type)].id==fact.at(1).str && u.x==fact.at(2).asInt() && u.y==fact.at(3).asInt());
        CHECK(u.moves==fact.at(4).asInt() && u.home==(home<0 ? EntityId(0) : EntityId(30+home)));
        CHECK((u.owner==0 || u.seenBy.count(0)!=0)==fact.at(6).boolean);
    }
    roundTrip(game);
}
}

int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));const auto facts=read("tests/fixtures/tribal_villages.json");
    placement(rules,limits,facts["placement"]);
    atlas(rules,facts["overlays"]);coasts(rules,facts["coasts"]);travelAndMigration(rules,limits);
    Game initial(rules,limits);initial.newGame(1,"romans",-1,{},std::nullopt,3);
    for (const auto& row:facts["encounters"].array) {
        try {encounter(initial,row);} catch (const std::exception& e) {throw std::runtime_error(row["name"].str+": "+e.what());}
    }
    std::cout<<facts["encounters"].size()<<" DOS village encounters passed\n";return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
