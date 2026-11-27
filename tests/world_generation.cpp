#include "game/WorldGeneration.h"
#include "game/Startup.h"
#include "game/MapView.h"
#include "scrp/Vfs.h"
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(value) do {++checks;if (!(value)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #value);} while(false)
J& field(J& value,const std::string& key) {
    for (auto& f:value.object) if (f.first==key) return f.second;
    throw std::runtime_error("Missing fixture field: "+key);
}
std::string encode(const J& value) {
    std::string result;CHECK(scrp::Json::stringify(value,result));return result;
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));
        Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));CHECK(rules.generation.native);
        const auto a=generateWorld(rules,1,{});
        CHECK(a.terrain==generateWorld(rules,1,{}).terrain);
        CHECK(a.randomState==generateWorld(rules,1,{}).randomState);
        CHECK(a.terrain!=generateWorld(rules,2,{}).terrain);
        // Independent DOS execution with synthetic inputs: no original bytes are needed in CI.
        const uint32_t seeds[]={1,42,12345,0,0xffffffff};
        const WorldSettings inputs[]={{1,1,1,1},{0,0,0,0},{2,2,2,2},{2,0,2,0},{0,2,0,2}};
        const uint32_t states[]={2451616710u,536907629u,4278587657u,1179581254u,4155574988u};
        const uint64_t hashes[]={0x98dd060215f99038ull,0x7080cb06d206d054ull,0x2d8bb11bc59a1295ull,
            0x23ae7f0bfc1920d8ull,0x779041f7f0558919ull};
        const uint64_t finalHashes[]={0x84d793e5618baed8ull,0x8ccfeb5da92cdd42ull,0x0c0adac34a3a7029ull,
            0x06795367d69a7a14ull,0x15dcac94a3994007ull};
        const uint64_t qualityHashes[]={0x20fcdd474bacd897ull,0xc4cda4e422fafe31ull,0xac3ccdcd1c4b2fe6ull,
            0x3cd6f88c1b359ad9ull,0x1288c3d70b0866e1ull};
        const uint32_t finalStates[]={4142874944u,1697210445u,985780153u,3336814868u,1288504446u};
        const std::pair<int,int> starts[]={{45,39},{23,34},{29,23},{36,26},{16,28}};
        const char* palette[]={"","ocean","forest","swamp","","","plains","tundra","","river",
            "grassland","jungle","hills","mountains","desert","arctic"};
        std::vector<int> color(rules.terrains.size(),-1);
        for (int i=0;i<16;++i) if (rules.terrain(palette[i])>=0) color[size_t(rules.terrain(palette[i]))]=i;
        for (int i=0;i<5;++i) {
            const auto generated=generateWorld(rules,seeds[i],inputs[i]);
            uint64_t hash=14695981039346656037ull;
            for (int t:generated.terrain) hash=(hash^uint64_t(color[size_t(t)]))*1099511628211ull;
            CHECK(hash==hashes[i]);CHECK(generated.randomState==states[i]);
            const auto sites=evaluateWorldSites(rules,seeds[i],generated.terrain);
            hash=14695981039346656037ull;
            for (int quality:sites.quality) hash=(hash^uint64_t(quality))*1099511628211ull;
            CHECK(hash==qualityHashes[i]);
            const auto ready=prepareWorldStart(rules,seeds[i],generated);
            hash=14695981039346656037ull;
            for (int t:ready.terrain) hash=(hash^uint64_t(color[size_t(t)]))*1099511628211ull;
            CHECK(hash==finalHashes[i]);CHECK(ready.randomState==finalStates[i]);
            CHECK(std::make_pair(ready.startX,ready.startY)==starts[i]);
            Game native(rules,limits);native.newGame(seeds[i],"",0,"",inputs[i],1);
            CHECK(native.unit(1)->x==ready.startX && native.unit(1)->y==ready.startY);
            CHECK(native.snapshot()["random_state"].number==finalStates[i]);
            // No starting clearing or other mutation of the native map.
            CHECK(std::equal(native.tiles().begin(),native.tiles().end(),ready.terrain.begin(),
                [](const Tile& tile,int t){return tile.terrain==t;}));
        }
        // Exercise every native customization combination, not just defaults.
        for (int land=0;land<3;++land) for (int temp=0;temp<3;++temp)
            for (int climate=0;climate<3;++climate) for (int age=0;age<3;++age) {
                const auto result=generateWorld(rules,73,{land,temp,climate,age});
                CHECK(result.terrain.size()==4000);
                for (const int terrain:result.terrain) {
                    if (terrain<0 || size_t(terrain)>=rules.terrains.size()) throw std::runtime_error("Invalid generated terrain");
                }
                const auto ready=prepareWorldStart(rules,73,result);
                CHECK(rules.terrains[size_t(ready.terrain[size_t(ready.startY)*rules.width+ready.startX])].land);
            }
        Game game(rules,limits);
        for (const auto& size:rules.worldSizes) {
            WorldSettings settings{2,0,2,0,size.width,size.height};
            game.newGame(123,"greeks",3,"Ada",settings);
            CHECK(game.rules().width==size.width && game.rules().height==size.height);
            CHECK(game.tiles().size()==size_t(size.width)*size.height);
            CHECK(game.unit(1)->x>=0 && game.unit(1)->x<size.width && game.unit(1)->y>0 && game.unit(1)->y<size.height-1);
            CHECK(game.rules().terrains[size_t(game.tile(game.unit(1)->x,game.unit(1)->y)->terrain)].land);
            Game loaded(rules,limits);CHECK(loaded.restore(game.snapshot(),error));
            CHECK(encode(loaded.snapshot())==encode(game.snapshot()));
            CHECK(loaded.rules().width==size.width && loaded.rules().height==size.height);
            CHECK(loaded.worldSettings().landMass==2 && loaded.worldSettings().climate==2);
            CHECK(loaded.apply({Order::EndTurn},error));CHECK(game.apply({Order::EndTurn},error));
            CHECK(encode(loaded.snapshot())==encode(game.snapshot()));
            MapView view{640,360,80,10,10,16,50,size.width,size.height,true};
            const auto point=view.minimapPoint(79,59);
            CHECK(point.first==79*size.width/80 && point.second==49*size.height/50);
            view.center(size.width-1,size.height-1);
            CHECK(view.x>=0 && view.x<size.width && view.y>=0 && view.y<size.height);
        }
        // Saved dimensions override the previous session, including down-sizing again.
        const auto big=game.snapshot();game.newGame(3);
        CHECK(game.rules().width==80 && game.rules().height==50);
        const auto normal=game.snapshot();CHECK(game.restore(big,error));CHECK(game.restore(normal,error));
        CHECK(game.rules().width==80 && game.rules().height==50);
        auto preFinalization=normal;
        auto& nativeOptions=field(field(field(preFinalization,"rules"),"generator"),"civ1");
        nativeOptions.object.erase(std::remove_if(nativeOptions.object.begin(),nativeOptions.object.end(),
            [](const auto& p){return p.first=="finalization";}),nativeOptions.object.end());
        CHECK(game.restore(preFinalization,error));CHECK(encode(game.snapshot())==encode(normal));
        const auto baseline=encode(game.snapshot());
        for (int i=0;i<7;++i) {
            auto broken=game.snapshot();auto& world=field(field(broken,"setup"),"world");
            if (i==0) field(world,"width").number=0;
            if (i==1) field(world,"height").number=7;
            if (i==2) field(world,"width").number=160;
            if (i==3) field(world,"climate").number=3;
            if (i==4) field(world,"age").number=0.5;
            if (i==5) field(world,"land_mass").type=J::Type::String;
            if (i==6) world=J{};
            CHECK(!game.restore(broken,error));CHECK(encode(game.snapshot())==baseline);
        }
        Limits bounded=limits;bounded.mapTiles=4000;
        Game limited(rules,bounded);limited.newGame(3);
        const auto boundedBefore=encode(limited.snapshot());
        bool rejected=false;try {limited.newGame(3,"",0,"",WorldSettings{1,1,1,1,160,100});}
        catch (const std::exception&) {rejected=true;}
        CHECK(rejected && encode(limited.snapshot())==boundedBefore);
        CHECK(!limited.restore(big,error) && encode(limited.snapshot())==boundedBefore);
        // Pre-generator saves retain their tiles and can load under the new defaults.
        auto old=normal;
        auto& generator=field(field(old,"rules"),"generator");
        generator.object.erase(std::remove_if(generator.object.begin(),generator.object.end(),[](const auto& p) {
            return p.first=="algorithm" || p.first=="civ1" || p.first=="sizes";
        }),generator.object.end());
        auto& setup=field(old,"setup");
        setup.object.erase(std::remove_if(setup.object.begin(),setup.object.end(),[](const auto& p){return p.first=="world";}),setup.object.end());
        CHECK(game.restore(old,error));CHECK(game.worldSettings().width==80);
        field(field(field(old,"rules"),"generator"),"land_weights").object[0].second.number+=1;
        CHECK(!game.restore(old,error));
        // Configuration errors are rejected transactionally; values never reach RNG/division unchecked.
        const auto validRules=encode(rules.source);
        for (const auto* key:{"walk_length","latitude_jitter","latitude_band","east_rain_divisor","reference_width"}) {
            auto bad=rules.source;field(field(field(bad,"generator"),"civ1"),key).number=0;
            CHECK(!rules.parse(bad,error));CHECK(encode(rules.source)==validRules);
        }
        // Explicit large sizes are also checked by the startup draft and cancellation.
        Startup flow;flow.begin(game,true);flow.selected=3;
        flow.choose(rules,limits);CHECK(flow.step==Startup::Step::LandMass);
        flow.openSize();CHECK(flow.step==Startup::Step::Size);
        flow.selected=2;flow.choose(rules,limits);CHECK(flow.world.width==160);
        flow.selected=0;flow.choose(rules,limits);CHECK(flow.step==Startup::Step::Temperature);
        flow.selected=2;flow.choose(rules,limits);flow.selected=0;flow.choose(rules,limits);
        flow.selected=2;flow.choose(rules,limits);CHECK(flow.step==Startup::Step::Difficulty);
        CHECK(flow.world.landMass==0 && flow.world.temperature==2 && flow.world.climate==0 && flow.world.age==2);
        flow.back();CHECK(flow.step==Startup::Step::Age && flow.selected==2);
        flow.back();flow.back();flow.back();flow.back();CHECK(flow.step==Startup::Step::Main);
        flow.back();CHECK(!flow.open());
        CHECK(game.worldSettings().width==80);
        // Small and non-square modded maps terminate, including no river-source hills.
        for (const auto& size:std::vector<std::pair<int,int>>{{8,8},{9,17},{200,40}}) {
            game.newGame(0,"",0,"",WorldSettings{1,1,1,1,size.first,size.second});
            CHECK(game.tiles().size()==size_t(size.first)*size.second);
        }
        // Dynamic components: more than DOS's fourteen ranked/sixty-four temporary regions.
        std::vector<int> islands(4000,rules.terrain("ocean"));
        size_t count=0;
        for (int y=3;y<47;y+=3) for (int x=3;x<77;x+=3) {
            islands[size_t(y)*80+x]=rules.terrain("plains");++count;
        }
        const auto regions=evaluateWorldSites(rules,1,islands);
        CHECK(count>64 && regions.siteCounts.size()==count+1);
        CHECK(std::count(regions.siteCounts.begin(),regions.siteCounts.end(),size_t(1))==int(count));
        // Diagonals connect; opposite horizontal edges do not merge in native classification.
        islands.assign(4000,rules.terrain("ocean"));
        islands[10*80]=islands[11*80+1]=islands[10*80+79]=rules.terrain("plains");
        const auto edges=evaluateWorldSites(rules,1,islands);
        CHECK(edges.region[10*80]==edges.region[11*80+1]);
        CHECK(edges.region[10*80]!=edges.region[10*80+79]);
        // Bounded mod fallback finds real land outside the sampling box; it never paints a clearing.
        Rules fallback=rules;fallback.generation.start.searchAttempts=1;fallback.generation.start.polarPatches=0;
        fallback.generation.start.minimumQuality=32767;
        islands.assign(4000,rules.terrain("ocean"));islands[20*80+2]=rules.terrain("plains");
        const auto stranded=prepareWorldStart(fallback,1,{islands,0});
        CHECK(stranded.startX==2 && stranded.startY==20);
        islands[20*80+2]=rules.terrain("ocean");
        bool noLand=false;try {prepareWorldStart(fallback,1,{islands,0});}
        catch (const std::exception&) {noLand=true;}CHECK(noLand);
        islands.pop_back();bool invalidMap=false;
        try {evaluateWorldSites(rules,1,islands);} catch (const std::exception&) {invalidMap=true;}CHECK(invalidMap);
        // Site tuning is parsed from JSON and changes the score independently of gameplay yields.
        auto adjusted=rules.source;
        auto& finalization=field(field(field(adjusted,"generator"),"civ1"),"finalization");
        field(finalization,"quality_base").number=100;
        Rules modded;CHECK(modded.parse(adjusted,error));
        const auto changed=evaluateWorldSites(modded,1,a.terrain),original=evaluateWorldSites(rules,1,a.terrain);
        CHECK(std::equal(original.quality.begin(),original.quality.end(),changed.quality.begin(),
            [](int old,int next){return next==(old==0 ? 0 : old+92);}));
        for (int i=0;i<7;++i) {
            auto invalid=rules.source;auto& f=field(field(field(invalid,"generator"),"civ1"),"finalization");
            if (i==0) field(f,"score_divisor").number=0;
            if (i==1) field(f,"search_attempts").number=0;
            if (i==2) field(f,"margin_x").number=-1;
            if (i==3) field(f,"terrain_scores").object.pop_back();
            if (i==4) field(f,"eligible_terrain").array[0].str="ocean";
            if (i==5) field(f,"neighborhood").array[0].array[2].number=-1;
            if (i==6) field(f,"score_minimum").number=16;
            CHECK(!modded.parse(invalid,error));CHECK(encode(modded.source)==encode(adjusted));
        }
        std::cout<<"FirstDawn world generation: "<<checks<<" checks passed\n";
        scrp::Vfs::unmountAll();return 0;
    } catch (const std::exception& e) {scrp::Vfs::unmountAll();std::cerr<<"World generation test failure: "<<e.what()<<'\n';return 1;}
}
