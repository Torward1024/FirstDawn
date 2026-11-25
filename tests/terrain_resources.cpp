#include "SeaWorld.h"
#include "data/Visuals.h"
#include "game/WorldGeneration.h"
#include <cctype>
#include <iomanip>
#include <sstream>

using namespace fleettest;
namespace {
struct Digest {
    uint64_t value=14695981039346656037ull;
    void add(uint64_t n) {CHECK(n<256);value=(value^n)*1099511628211ull;}
    std::string hex() const {std::ostringstream s;s<<std::hex<<std::setw(16)<<std::setfill('0')<<value;return s.str();}
};
void load(Game& game,const J& snapshot) {
    std::string error;if (!game.restore(snapshot,error)) throw std::runtime_error(error);
}
void sites(const Rules& rules,const J& fixture) {
    for (const auto& row:fixture["seeds"].array) {
        const auto input=uint32_t(row.at(0).asInt()),native=uint32_t(row.at(1).asInt());
        for (int y=4;y<8;++y) for (int x=4;x<8;++x)
            CHECK(worldSpecial(rules,input,x,y)==worldSpecial(rules,native,x,y));
    }
    for (const auto& row:fixture["placement"].array) {
        Digest hash;int count=0;
        for (int y=0;y<50;++y) for (int x=0;x<80;++x) {
            const bool value=worldSpecial(rules,uint32_t(row.at(0).asInt()),x,y);
            hash.add(value);count+=value;
        }
        CHECK(count==row.at(1).asInt() && hash.hex()==row.at(2).str);
    }
    auto large=rules;large.width=160;large.height=100;
    int interiorSites=0;
    for (int y=60;y<64;++y) for (int x=80;x<144;++x) {
        CHECK(worldSpecial(large,1,x,y)==worldSpecial(large,1,x-64,y));
        interiorSites+=worldSpecial(large,1,x,y);
    }
    CHECK(interiorSites==16);
    for (int y:{0,1,98,99}) for (int x=0;x<160;++x) CHECK(!worldSpecial(large,1,x,y));
    large.resourcePattern={1,0,0,0};CHECK(worldSpecial(large,1,159,99));
}
void art(const Rules& rules,const J& fixture) {
    Visuals visuals;std::string error;CHECK(visuals.load(rules,error));
    for (const auto& row:fixture["records"].array) {
        const auto& id=row.at(0).str;const auto& t=rules.terrains.at(size_t(rules.terrain(id)));
        const auto& visual=visuals.terrains.at(id);
        for (size_t i=0;i<3;++i) {
            CHECK(t.yield[i]==uint64_t(row.at(2).at(i).asInt()));
            CHECK((t.resource ? t.resource->yield[i] : t.yield[i])==uint64_t(row.at(3).at(i).asInt()));
        }
        if (!t.resource) {CHECK((id=="grassland" || id=="river") && !visual.resource);}
        else {
            auto name=row.at(1).str;
            std::transform(name.begin(),name.end(),name.begin(),[](unsigned char c){return char(std::tolower(c));});
            CHECK(visual.resource && name==t.resource->id);
        }
        auto compare=[](const SpriteLayer& layer,const J& draw) {
            const auto& region=draw.at(2);const auto& r=layer.source;const auto& d=layer.destination;
            CHECK(layer.atlas=="civ1_map" && r.x==region.at(0).asInt() && r.y==region.at(1).asInt());
            CHECK(r.w==region.at(2).asInt() && r.h==region.at(3).asInt());
            CHECK(d.x==draw.at(0).asInt() && d.y==draw.at(1).asInt() && d.w==r.w && d.h==r.h);
        };
        if (visual.resource) compare(*visual.resource,row.at(4).array.back());
        if (id=="grassland") {CHECK(visual.shieldMark && t.shieldAt(20,20) && !t.shieldAt(21,20));compare(*visual.shieldMark,row.at(4).at(0));}
        else CHECK(!visual.shieldMark);
    }
}
void income(const Rules& rules,const Limits& limits,const J& fixture) {
    Game game(rules,limits);game.newGame(1,"romans");
    auto seed=game.snapshot();field(seed,"cities")=json(R"([{"id":20,"name":"Ostia","x":40,"y":25,"population":3,"buildings":[],"walls":false,"production":"barracks"}])");
    field(seed,"next_id")=number(21);field(seed,"units")=json("[]");
    auto& tiles=field(seed,"tiles").array;
    tiles.at(25*80+40).array[0].str="plains";
    for (const auto& cell:fixture["cells"].array) {
        auto& tile=tiles.at(size_t(cell.at(1).asInt()*80+cell.at(0).asInt()));
        tile.array[0].str=cell.at(2).str;tile.array[1]=number(1);
        const int flags=cell.at(3).asInt();const int bits[]={8,2,4,64,16,32};
        for (size_t i=0;i<6;++i) tile.array[i+2]=number((flags&bits[i])!=0);
    }
    for (const auto& row:fixture["contexts"].array) {
        auto state=seed;field(state,"government")=row.at(0);
        auto& city=field(state,"cities").array.front();field(city,"celebrating")=row.at(1);
        if (row.at(2).boolean) {
            field(city,"buildings")=json(R"(["colossus"])");field(state,"built_wonders")=json(R"(["colossus"])");
        }
        load(game,state);Digest hash;
        for (const auto& cell:fixture["cells"].array) {
            const int x=cell.at(0).asInt(),y=cell.at(1).asInt();const auto result=game.tileYield(x,y,false,20);
            CHECK(game.tileYield(x,y,true,20)==result);
            for (auto n:result) hash.add(n);
        }
        if (hash.hex()!=row.at(3).str) throw std::runtime_error("Worked yields differ for "+encode(row)+" (got "+hash.hex()+")");
    }
    for (const auto& row:fixture["celebrations"].array)
        CHECK(rules.celebration.qualifies(row.at(3).str,row.at(0).asInt(),row.at(1).asInt(),row.at(2).asInt())==row.at(5).boolean);
}
void coast(const Rules& rules,const Limits& limits) {
    const auto scene=read("tests/scenarios/resource_coast.json");auto game=start(rules,limits,scene,true);std::string error;
    for (int x:{19,99,-61}) CHECK(game.tileResource(x,20) && game.tileResource(x,20)->id=="fish");
    auto before=game.cityOutput(20);CHECK(before.food==5 && before.grossShields==1 && before.trade==3);
    CHECK(game.apply({Order::WorkTile,0,-2,0,{},20},error));
    auto saved=game.snapshot();Game restored(rules,limits);load(restored,saved);
    for (auto* g:{&game,&restored}) {
        CHECK(g->apply({Order::WorkTile,0,1,1,{},20},error));const auto out=g->cityOutput(20);
        CHECK(out.food==2 && out.grossShields==2 && out.trade==7);
    }
    CHECK(encode(game.snapshot())==encode(restored.snapshot()));
    auto legacy=saved;auto& old=field(legacy,"rules");erase(field(old,"world"),"resource_pattern");
    auto& economy=field(field(old,"cities"),"economy");erase(economy,"celebration");
    field(economy,"center_minimum")=json(R"({"food":2,"shields":1,"trade":1})");
    for (auto& t:field(old,"terrains").array) if (t.contains("resource")) {
        const auto id=t["id"].str;const auto shields=t["resource"]["yield"]["shields"];erase(t,"resource");
        if (id=="plains" || id=="hills" || id=="swamp") field(t,"special_shields")=shields;
    }
    load(restored,legacy);CHECK(encode(restored.snapshot())==encode(saved));
    auto& changedTerrain=field(field(legacy,"rules"),"terrains").array;
    for (auto& t:changedTerrain) if (t["id"].str=="hills") field(t,"special_shields")=number(9);
    rejects(restored,legacy);
}
void clearForest(const Rules& rules,const Limits& limits) {
    auto scene=read("tests/scenarios/resource_coast.json");
    field(field(scene,"setup"),"units")=json(R"([{"id":1,"type":"settlers","x":16,"y":17}])");
    auto game=start(rules,limits,scene,true);
    std::string error;
    CHECK(game.tileResource(16,17) && game.tileResource(16,17)->id=="game");
    CHECK(game.apply({Order::Irrigate,1},error));
    Game restored(rules,limits);load(restored,game.snapshot());
    for (auto* g:{&game,&restored}) {
        for (uint64_t n=0;n<rules.terrains[size_t(rules.terrain("forest"))].work[1].turns && g->unit(1)->work!=Work::None;++n)
            advance(*g);
        CHECK(g->tileResource(16,17) && g->tileResource(16,17)->id=="horses");
        const std::array<uint64_t,3> horses{1,3,0};
        CHECK(g->tileYield(16,17)==horses);
    }
    CHECK(encode(game.snapshot())==encode(restored.snapshot()));
}
void celebratingCity(const Rules& rules,const Limits& limits) {
    auto scene=read("tests/scenarios/resource_coast.json");
    auto& setup=field(scene,"setup");
    field(setup,"default_terrain").str="ocean";
    field(setup,"terrain_rectangles").array.clear();
    field(setup,"tiles")=json(R"([{"x":21,"y":20,"terrain":"plains","road":true,"irrigation":true}])");
    field(field(setup,"cities").array.front(),"population")=number(3);
    auto game=start(rules,limits,scene,true);
    std::string error;
    CHECK(game.apply({Order::TradeRates,0,10,0},error));
    CHECK(game.tileYield(19,20,false,20)[2]==2 && !game.cities().front().celebrating);
    advance(game);
    CHECK(game.cities().front().celebrating && game.tileYield(19,20,false,20)[2]==3);
    Game restored(rules,limits);load(restored,game.snapshot());
    for (auto* g:{&game,&restored}) {
        CHECK(g->apply({Order::TradeRates,0,0,10},error));
        advance(*g);
        CHECK(!g->cities().front().celebrating && g->tileYield(19,20,false,20)[2]==2);
    }
    CHECK(encode(game.snapshot())==encode(restored.snapshot()));
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));const auto fixture=read("tests/fixtures/terrain_resources.json");
    sites(rules,fixture);art(rules,fixture);income(rules,limits,fixture);
    coast(rules,limits);clearForest(rules,limits);celebratingCity(rules,limits);
    std::cout<<"Resource placement, atlas regions, worked income and city assignments passed\n";return 0;
} catch (const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
