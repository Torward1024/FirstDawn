#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "game/CityScreen.h"
#include "scrp/Gfx.h"
#include "scrp/Json.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <thread>
#include <stdexcept>
using J=scrp::JsonValue;
J read(const std::string& path) {
    std::ifstream file(path);J value;
    if (!file || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),value)) throw std::runtime_error("Cannot read city UI fixture");
    return value;
}
J& field(J& value,const std::string& key) {
    for (auto& entry:value.object) if (entry.first==key) return entry.second;
    throw std::runtime_error("Missing fixture field: "+key);
}
void write(const std::filesystem::path& path,const J& value) {
    std::filesystem::create_directories(path.parent_path());std::string text;
    if (!scrp::Json::stringify(value,text)) throw std::runtime_error("Invalid city UI fixture");
    std::ofstream file(path);file<<text;if (!file) throw std::runtime_error("Cannot write city UI fixture");
}
void compareOverview(const std::string& directory) {
    using namespace firstdawn;
    PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";
    options.diagnostic=options.smoke=options.city=true;options.cityTab=2;
    options.saveDirectory=directory;options.script=directory+"/position.json";options.capture=directory+"/map.bmp";
    J scenario;
    if (!scrp::Json::parse(R"({"setup":{"default_terrain":"grassland","explored":true,"capital":10,"capital_meridian":10,"tiles":[],"units":[{"id":70,"type":"militia","x":20,"y":23,"home":10}],"cities":[{"id":10,"name":"Rome","x":10,"y":11,"population":1,"production":"militia","buildings":["palace"],"trade_routes":[32]},{"id":32,"name":"Veii","x":29,"y":12,"population":1,"production":"militia","buildings":[]}]},"commands":[]})",scenario)) throw std::runtime_error("Invalid MAP fixture");
    auto& cells=field(field(scenario,"setup"),"tiles");
    J cell;if (!scrp::Json::parse(R"({"x":0,"y":0,"terrain":"ocean"})",cell)) throw std::runtime_error("Invalid MAP square");
    for (int y=0;y<50;++y) for (int x=0;x<80;++x) if ((x+y)%5==0) {
        field(cell,"x").number=x;field(cell,"y").number=y;cells.array.push_back(cell);
    }
    write(options.script,scenario);
    auto config=read("assets/data/game.json");auto& window=field(config,"window");
    field(window,"width").number=320;field(window,"height").number=200;field(window,"art_scale").number=1;
    const auto overlay=std::filesystem::u8path(directory)/"mod";write(overlay/"data"/"game.json",config);
    scrp::Vfs::unmountAll();
    if (!scrp::Vfs::mountDir("assets") || !scrp::Vfs::mountDir(overlay.u8string()) || play(options)) throw std::runtime_error("Cannot render city MAP");
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)>;
    Surface source(SDL_LoadBMP(options.capture.c_str()),SDL_FreeSurface);
    Surface bmp(source ? SDL_ConvertSurfaceFormat(source.get(),SDL_PIXELFORMAT_RGBA32,0) : nullptr,SDL_FreeSurface);
    if (!bmp || bmp->w<320 || bmp->h<200) throw std::runtime_error("Cannot read city MAP");
    const std::map<uint32_t,unsigned> palette={{0,0},{0x0000aa,1},{0x00aa00,2},{0xaaaaaa,7},{0x5555ff,9},{0x55ff55,10},{0xffffff,15}};
    uint32_t checksum=2166136261u;
    for (int y=117;y<193;++y) for (int x=100;x<222;++x) {
        const auto* px=static_cast<const uint8_t*>(bmp->pixels)+(y*bmp->h/200)*bmp->pitch+4*(x*bmp->w/320);
        const auto index=palette.find((uint32_t(px[0])<<16)|(uint32_t(px[1])<<8)|px[2]);
        if (index==palette.end()) throw std::runtime_error("Unexpected city MAP color");
        checksum=(checksum^index->second)*16777619u;
    }
    if (checksum!=2389633168u) throw std::runtime_error("City MAP differs from the DOS reference");
}
void resizeStockpiles(const std::filesystem::path& directory) {
    using namespace firstdawn;
    PlayOptions opt;opt.base=std::filesystem::current_path().u8string();opt.resources="unavailable-originals";
    opt.diagnostic=opt.city=true;opt.saveDirectory=directory.u8string();opt.script=(directory/"city.json").u8string();
    auto scenario=read("tests/scenarios/sale_preview.json");
    auto& city=field(field(scenario,"setup"),"cities").array.front();
    field(city,"population")=scrp::Json::uint64Value(9);
    city.object.emplace_back("food",scrp::Json::uint64Value(100));
    city.object.emplace_back("shields",scrp::Json::uint64Value(39));
    write(opt.script,scenario);
    auto config=read("assets/data/game.json");auto& window=field(config,"window");
    field(window,"width").number=320;field(window,"height").number=200;field(window,"scale").number=1;
    write(directory/"mod"/"data"/"game.json",config);scrp::Vfs::unmountAll();
    if (!scrp::Vfs::mountDir("assets") || !scrp::Vfs::mountDir((directory/"mod").u8string()))
        throw std::runtime_error("Cannot mount city resize fixture");

    // Read both icon grids from the same open city while changing one axis at a time.
    const std::vector<std::pair<int,int>> sizes={{320,200},{641,200},{641,369},{320,369},{320,200}};
    size_t frame=0;const auto start=std::chrono::steady_clock::now();
    opt.onFrame=[&](scrp::Gfx& gfx) {
        if (std::chrono::steady_clock::now()-start>std::chrono::seconds(10)) throw std::runtime_error("Missing city resize frame");
        if (frame==sizes.size() || std::make_pair(gfx.width(),gfx.height())!=sizes[frame]) return;
        const CityScreen ui(gfx.width(),gfx.height());
        auto checkIcons=[&](SDL_Rect region,int count,int nativeBottom) {
            std::vector<uint32_t> pixels(size_t(region.w)*region.h);
            if (SDL_RenderReadPixels(gfx.raw(),&region,SDL_PIXELFORMAT_ARGB8888,pixels.data(),region.w*4))
                throw std::runtime_error(SDL_GetError());
            int right=-1,bottom=-1,ink=0;
            for (int y=0;y<region.h;++y) for (int x=0;x<region.w;++x)
                if ((pixels[size_t(y)*region.w+x]&0xffffffu)==0xffffffu) {
                    ++ink;right=std::max(right,x);bottom=std::max(bottom,y);
                }
            // The diagnostic resource glyph is a hollow 6x6 square (20 pixels).
            if (ink!=count*20 || (gfx.width()==320 ? right!=77 : right<145) ||
                (gfx.height()==200 ? bottom!=nativeBottom : bottom<nativeBottom*3/2))
                throw std::runtime_error("City stock icons did not reflow at "+std::to_string(gfx.width())+"x"+std::to_string(gfx.height()));
        };
        checkIcons({ui.food.x+2,ui.food.y+10,ui.food.w-3,ui.food.h-11},100,77);
        checkIcons({ui.production.x+2,ui.production.y+18,ui.production.w-2,ui.exit.y-ui.production.y-18},39,29);
        if (++frame<sizes.size()) SDL_SetWindowSize(SDL_RenderGetWindow(gfx.raw()),sizes[frame].first,sizes[frame].second);
        else {SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);}
    };
    if (play(opt) || frame!=sizes.size()) throw std::runtime_error("Incomplete city stock resize sequence");
}
int main() {
    try {
        using namespace firstdawn;
        for (const auto size:{std::make_pair(320,200),std::make_pair(640,360),std::make_pair(1001,701),std::make_pair(320,700),std::make_pair(1000,200)}) {
            const CityScreen ui(size.first,size.second);
            for (const auto& r:{ui.population,ui.resources,ui.supported,ui.mapFrame,ui.map,ui.buildings,ui.food,ui.info,ui.production,ui.rename,ui.exit})
                if (r.x<0 || r.y<0 || r.w<=0 || r.h<=0 || r.x+r.w>size.first || r.y+r.h>size.second)
                    throw std::runtime_error("City panel outside the window");
            if (ui.citizen(0).w!=8 || ui.citizen(0).h!=13 || ui.change.w!=33 || ui.change.h!=9 || ui.map.w!=80 || ui.map.h!=80 ||
                ui.exit.x!=size.first-36 || ui.exit.y!=size.second-10 || ui.mapFrame.x+ui.mapFrame.w>=ui.buildings.x ||
                ui.food.x+ui.food.w>=ui.info.x || ui.info.x+ui.info.w>=ui.production.x)
                throw std::runtime_error("City layout scaled artwork or overlapped panels");
        }
        const CityScreen classic(320,200),modern(640,360);
        if (classic.map.x!=128 || classic.map.y!=24 || classic.info.x!=95 || classic.info.y!=106 || classic.buildingSlots()!=16 ||
            modern.info.w<=classic.info.w || modern.supported.h<=classic.supported.h || modern.buildingSlots()<=classic.buildingSlots())
            throw std::runtime_error("City panels did not adapt to available space");
        if (cityInhabitants(2,10000)!=30000 || cityInhabitants(UINT64_MAX,10000) || CityIconGrid(80,80,UINT64_MAX).capacity()>800)
            throw std::runtime_error("Unbounded city presentation counters");
        const CityFoodStore small(1,20),large(13,140),extended(UINT64_MAX,UINT64_MAX);
        const CityShieldStore unit(40,0),wonder(400,0),wide(UINT64_MAX,UINT64_MAX);
        if (small.columns!=2 || small.step!=8 || small.width()!=17 || small.rows!=10 ||
            large.columns!=14 || large.step!=6 || large.width()!=87 || large.visible()!=140 ||
            extended.width()>89 || extended.visible()>6000 || unit.columns!=10 || unit.rows!=4 ||
            wonder.columns!=40 || wonder.rows!=10 || wonder.x(39)!=78 || wide.visible()>800)
            throw std::runtime_error("Invalid city storage geometry");
        SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        compareOverview("build/city-map-"+run);
        resizeStockpiles("build/city-stock-"+run);
        for (const int width:{320,640,1001}) for (const std::string mode:{"production","buy_cancel","sale","worker","auto","specialist","tabs","garrison","garrison_key","worker_key","specialist_key","sale_key","automatic_build","buildings_page","rename_mouse","rename_key","rename_cancel","rename_edit","rename_empty","happy","happy_specialists","happy_knowledge"}) {
            const int height=width==320 ? 200 : width==640 ? 360 : 701;
            scrp::Vfs::unmountAll();if (!scrp::Vfs::mountDir("assets")) throw std::runtime_error("Missing test assets");
            Rules rules;Limits limits;std::string error;if (!rules.load(error) || !limits.load(error)) throw std::runtime_error(error);
            PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";
            options.diagnostic=true;options.city=true;options.saveDirectory="build/city-ui-"+run+"-"+std::to_string(width)+"-"+mode;
            options.script=options.saveDirectory+"/scenario.json";
            auto scenario=read(mode=="buildings_page" ? "tests/scenarios/sale_catalog.json" : "tests/scenarios/sale_preview.json");auto& setup=field(scenario,"setup");
            field(field(setup,"cities").array[0],"population")=scrp::Json::uint64Value(5);
            if (mode=="happy") {J wonder;wonder.type=J::Type::String;wonder.str="hanging_gardens";field(field(setup,"cities").array[0],"buildings").array.push_back(wonder);}
            if (mode=="happy_knowledge") {J building;building.type=J::Type::String;building.str="cathedral";field(field(setup,"cities").array[0],"buildings").array.push_back(building);}
            J units;if (!scrp::Json::parse("[{\"id\":1,\"type\":\"militia\",\"x\":10,\"y\":10,\"home\":10,\"moves\":0,\"activity\":\"sentry\"}]",units)) throw std::runtime_error("Invalid unit fixture");
            field(setup,"units")=units;write(options.script,scenario);
            Game expected(rules,limits);expected.newGame(1,"romans",2);if (!expected.scenario(scenario,error)) throw std::runtime_error(error);
            const auto output=expected.cityOutput(10,false);if (output.worked.size()!=5) throw std::runtime_error("Invalid worker fixture");
            const auto tile=output.worked.front();const CityScreen ui(width,height);
            const auto buildings=cityBuildingList(expected,expected.cities().front());
            const auto pageTarget=mode=="buildings_page" ? buildings[buildings.size()>ui.buildingSlots() ? ui.buildingSlots() : 0] : std::string{};
            const auto pageRefund=mode=="buildings_page" ? rules.product(pageTarget)->cost : 0;
            auto config=read("assets/data/game.json");field(field(config,"window"),"width").number=width;field(field(config,"window"),"height").number=height;
            const auto overlay=std::filesystem::u8path(options.saveDirectory)/"mod";write(overlay/"data"/"game.json",config);
            if (!scrp::Vfs::mountDir(overlay.u8string())) throw std::runtime_error("Cannot mount city UI config");
            std::thread input([&]() {
                for (int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                auto key=[](SDL_Keycode value,Uint16 mods=KMOD_NONE){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.mod=mods;e.key.keysym.sym=value;e.key.keysym.scancode=SDL_GetScancodeFromKey(value);SDL_PushEvent(&e);};
                auto click=[](int x,int y){SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;SDL_PushEvent(&e);};
                auto type=[](const char* value){SDL_Event e{};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,value,sizeof(e.text.text));SDL_PushEvent(&e);};
                if (mode=="production") {click(ui.change.x+3,ui.change.y+3);key(SDLK_HOME);key(SDLK_DOWN);key(SDLK_RETURN);}
                else if (mode=="buy_cancel") {click(ui.buy.x+3,ui.buy.y+3);key(SDLK_ESCAPE);}
                else if (mode=="sale") {click(ui.buildings.x+44,4);key(SDLK_y);key(SDLK_ESCAPE);}
                else if (mode=="buildings_page") {click(ui.buildingMore().x+5,ui.buildingMore().y+4);click(ui.buildings.x+44,4);key(SDLK_y);key(SDLK_ESCAPE);}
                else if (mode=="garrison_key") {key(SDLK_a);key(SDLK_SPACE);key(SDLK_ESCAPE);}
                else if (mode=="automatic_build") key(SDLK_a,KMOD_SHIFT);
                else if (mode=="sale_key") {key(SDLK_s);key(SDLK_RETURN);key(SDLK_y);key(SDLK_ESCAPE);}
                else if (mode=="worker_key" || mode=="specialist_key") {
                    key(SDLK_p);
                    for (int i=0;i<std::abs(tile.first-10);++i) key(tile.first<10 ? SDLK_LEFT : SDLK_RIGHT);
                    for (int i=0;i<std::abs(tile.second-10);++i) key(tile.second<10 ? SDLK_UP : SDLK_DOWN);
                    key(SDLK_SPACE);key(SDLK_ESCAPE);
                    if (mode=="specialist_key") key(SDLK_1);
                } else if (mode=="worker" || mode=="auto" || mode=="specialist") {
                    click(ui.map.x+(tile.first-10+2)*16+8,ui.map.y+(tile.second-10+2)*16+8);
                    if (mode=="auto") key(SDLK_a,KMOD_CTRL);
                    if (mode=="specialist") click(ui.citizen(4).x+9,12);
                } else if (mode=="tabs") {for (int i:{1,2,3,0}) {const auto r=ui.tab(i);click(r.x+3,r.y+3);}}
                else if (mode=="happy" || mode=="happy_specialists" || mode=="happy_knowledge") {
                    if (mode=="happy_specialists") click(ui.map.x+(tile.first-10+2)*16+8,ui.map.y+(tile.second-10+2)*16+8);
                    const auto tab=ui.tab(1);click(tab.x+3,tab.y+3);
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                } else if (mode.find("rename_")==0) {
                    if (mode=="rename_mouse") click(width==320 ? 95 : ui.rename.x+3,width==320 ? 4 : ui.rename.y+3);else key(SDLK_r);
                    std::this_thread::sleep_for(std::chrono::milliseconds(70));
                    // Map/city input must remain blocked while editing, even over Exit.
                    click(ui.exit.x+4,ui.exit.y+3);key(SDLK_SPACE);key(SDLK_LEFTBRACKET);
                    if (mode=="rename_mouse") {for (int i=0;i<4;++i) type("Long city name ");}
                    else if (mode=="rename_cancel") type("Discard me");
                    else if (mode=="rename_edit") {type(u8"\u0420\u0438\u043c");key(SDLK_BACKSPACE);type(u8"\u0433\u0430");}
                    else if (mode=="rename_empty") {type("X");key(SDLK_BACKSPACE);key(SDLK_RETURN);type("Athens");}
                    std::this_thread::sleep_for(std::chrono::milliseconds(70));
                    key(mode=="rename_cancel" ? SDLK_ESCAPE : SDLK_RETURN);
                } else click(ui.info.x+6,ui.info.y+15);
                click(ui.exit.x+4,ui.exit.y+3);key(SDLK_LEFTBRACKET);SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
            });
            int result=1;try {result=play(options);} catch (const std::exception& e) {error=e.what();}
            input.join();if (result) throw std::runtime_error("City UI failed: "+mode+" "+error);
            const auto saved=read(options.saveDirectory+"/first-city.json");const auto& game=saved.contains("payload") ? saved["payload"] : saved;
            const auto& city=game["cities"].at(0);uint64_t money=0,turn=0;
            if (!scrp::Json::readUInt64(game["money"],money) || !scrp::Json::readUInt64(game["turn"],turn) || turn || money!=((mode=="sale" || mode=="sale_key") ? 1200u : 1000u+pageRefund) ||
                (mode!="automatic_build" && city["production"].str!=(mode=="production" ? "militia" : "settlers")) ||
                city["auto_production"].asBool()!=(mode=="automatic_build")) throw std::runtime_error("Unexpected city order/balance: "+mode);
            const auto& labor=city["labor"];
            if ((labor["mode"].str=="manual")!=(mode=="worker" || mode=="worker_key" || mode=="specialist" || mode=="specialist_key" || mode=="happy_specialists")) throw std::runtime_error("Unexpected worker mode: "+mode);
            if ((mode=="specialist" || mode=="specialist_key") && labor["specialists"].array.empty()) throw std::runtime_error("Citizen click did not change specialist");
            const bool activated=mode=="garrison" || mode=="garrison_key";
            if (activated && game["units"].at(0)["moves"].asInt()!=rules.units[size_t(rules.unit("militia"))].movement) throw std::runtime_error("City activation movement");
            if ((game["units"].at(0)["activity"].str=="active")!=activated) throw std::runtime_error("Unexpected garrison activity: "+mode);
            const auto wantedName=mode=="rename_mouse" ? "Long city name Long city name Long city name Long city name" :
                mode=="rename_edit" ? u8"\u0420\u0438\u0433\u0430" : mode=="rename_empty" ? "Athens" : expected.cities().front().name;
            if (city["name"].str!=wantedName) throw std::runtime_error("Unexpected saved city name: "+mode);
        }
        scrp::Vfs::unmountAll();std::cout<<"City UI: five stock resize frames and 66 input replays passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
