#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "game/CityScreen.h"
#include "scrp/Json.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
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
int main() {
    try {
        using namespace firstdawn;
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
        for (const int width:{320,640}) for (const std::string mode:{"production","buy_cancel","sale","worker","auto","specialist","tabs","garrison","buildings_page"}) {
            scrp::Vfs::unmountAll();if (!scrp::Vfs::mountDir("assets")) throw std::runtime_error("Missing test assets");
            Rules rules;Limits limits;std::string error;if (!rules.load(error) || !limits.load(error)) throw std::runtime_error(error);
            PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";
            options.diagnostic=true;options.city=true;options.saveDirectory="build/city-ui-"+run+"-"+std::to_string(width)+"-"+mode;
            options.script=options.saveDirectory+"/scenario.json";
            auto scenario=read(mode=="buildings_page" ? "tests/scenarios/sale_catalog.json" : "tests/scenarios/sale_preview.json");auto& setup=field(scenario,"setup");
            field(field(setup,"cities").array[0],"population")=scrp::Json::uint64Value(5);
            J units;if (!scrp::Json::parse("[{\"id\":1,\"type\":\"militia\",\"x\":10,\"y\":10,\"home\":10,\"activity\":\"sentry\"}]",units)) throw std::runtime_error("Invalid unit fixture");
            field(setup,"units")=units;write(options.script,scenario);
            Game expected(rules,limits);expected.newGame(1,"romans",2);if (!expected.scenario(scenario,error)) throw std::runtime_error(error);
            const auto output=expected.cityOutput(10,false);if (output.worked.size()!=5) throw std::runtime_error("Invalid worker fixture");
            const auto tile=output.worked.front();const CityScreen ui(320,200);
            const auto buildings=cityBuildingList(expected,expected.cities().front());
            const auto pageTarget=mode=="buildings_page" ? buildings[buildings.size()-15] : std::string{};
            const auto pageRefund=mode=="buildings_page" ? rules.product(pageTarget)->cost : 0;
            auto config=read("assets/data/game.json");field(field(config,"window"),"width").number=width;field(field(config,"window"),"height").number=width==320 ? 200 : 360;
            const auto overlay=std::filesystem::u8path(options.saveDirectory)/"mod";write(overlay/"data"/"game.json",config);
            if (!scrp::Vfs::mountDir(overlay.u8string())) throw std::runtime_error("Cannot mount city UI config");
            std::thread input([&]() {
                for (int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                auto key=[](SDL_Keycode value){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=value;e.key.keysym.scancode=SDL_GetScancodeFromKey(value);SDL_PushEvent(&e);};
                auto click=[&](int x,int y){SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x+(width-320)/2;e.button.y=y+(width==320 ? 0 : 80);SDL_PushEvent(&e);};
                if (mode=="production") {click(ui.change.x+3,ui.change.y+3);key(SDLK_HOME);key(SDLK_DOWN);key(SDLK_RETURN);}
                else if (mode=="buy_cancel") {click(ui.buy.x+3,ui.buy.y+3);key(SDLK_ESCAPE);}
                else if (mode=="sale") {click(ui.buildings.x+44,4);key(SDLK_y);key(SDLK_ESCAPE);}
                else if (mode=="buildings_page") {click(313,94);click(ui.buildings.x+44,4);key(SDLK_y);key(SDLK_ESCAPE);}
                else if (mode=="worker" || mode=="auto" || mode=="specialist") {
                    click(ui.map.x+(tile.first-10+2)*16+8,ui.map.y+(tile.second-10+2)*16+8);
                    if (mode=="auto") key(SDLK_a);
                    if (mode=="specialist") click(ui.citizen(4).x+1,12);
                } else if (mode=="tabs") {for (int i:{1,2,3,0}) {const auto r=ui.tab(i);click(r.x+3,r.y+3);}}
                else click(ui.info.x+6,ui.info.y+15);
                click(ui.exit.x+4,ui.exit.y+3);key(SDLK_F5);SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
            });
            int result=1;try {result=play(options);} catch (const std::exception& e) {error=e.what();}
            input.join();if (result) throw std::runtime_error("City UI failed: "+mode+" "+error);
            const auto saved=read(options.saveDirectory+"/first-city.json");const auto& game=saved.contains("payload") ? saved["payload"] : saved;
            const auto& city=game["cities"].at(0);uint64_t money=0,turn=0;
            if (!scrp::Json::readUInt64(game["money"],money) || !scrp::Json::readUInt64(game["turn"],turn) || turn || money!=(mode=="sale" ? 1200u : 1000u+pageRefund) ||
                city["production"].str!=(mode=="production" ? "militia" : "settlers")) throw std::runtime_error("Unexpected city order/balance: "+mode);
            const auto& labor=city["labor"];
            if ((labor["mode"].str=="manual")!=(mode=="worker" || mode=="specialist")) throw std::runtime_error("Unexpected worker mode: "+mode);
            if (mode=="specialist" && labor["specialists"].array.empty()) throw std::runtime_error("Citizen click did not change specialist");
            if ((game["units"].at(0)["activity"].str=="active")!=(mode=="garrison")) throw std::runtime_error("Unexpected garrison activity: "+mode);
        }
        scrp::Vfs::unmountAll();std::cout<<"City UI: 18 input replays passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
