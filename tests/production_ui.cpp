#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "game/Game.h"
#include "scrp/Json.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <thread>

using J=scrp::JsonValue;
J read(const std::string& path) {
    std::ifstream file(path);J value;
    if (!file || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),value)) throw std::runtime_error("Cannot read UI fixture");
    return value;
}
J& field(J& value,const std::string& key) {
    for (auto& entry:value.object) if (entry.first==key) return entry.second;
    throw std::runtime_error("Missing fixture field: "+key);
}
void write(const std::filesystem::path& path,const J& value) {
    std::filesystem::create_directories(path.parent_path());std::string text;
    if (!scrp::Json::stringify(value,text)) throw std::runtime_error("Invalid UI fixture");
    std::ofstream file(path);file<<text;if (!file) throw std::runtime_error("Cannot write UI fixture");
}
int main() {
    try {
        SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        for (const std::string mode:{"cancel","confirm","mouse","city","page"}) {
            scrp::Vfs::unmountAll();if (!scrp::Vfs::mountDir("assets")) throw std::runtime_error("Missing test assets");
            firstdawn::Rules rules;firstdawn::Limits limits;std::string error;
            if (!rules.load(error) || !limits.load(error)) throw std::runtime_error(error);
            firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();
            options.resources="unavailable-originals";options.diagnostic=true;options.production=mode!="city";
            options.buildings=mode=="city";options.saveDirectory="build/production-ui-"+run+"-"+mode;
            options.script=options.saveDirectory+"/scenario.json";
            auto scenario=read("tests/scenarios/sale_preview.json");
            field(field(scenario,"setup"),"cities").array[0].object.emplace_back("shields",scrp::Json::uint64Value(7));
            if (mode=="page") {
                auto& known=field(field(scenario,"setup"),"known_technologies");known.array.clear();
                for (const auto& technology:rules.technologies) if (!technology.repeatable) {
                    J id;id.type=J::Type::String;id.str=technology.id;known.array.push_back(id);
                }
                auto config=read("assets/data/game.json");field(field(config,"window"),"width").number=320;field(field(config,"window"),"height").number=200;
                const auto overlay=std::filesystem::u8path(options.saveDirectory)/"mod";write(overlay/"data"/"game.json",config);
                if (!scrp::Vfs::mountDir(overlay.u8string())) throw std::runtime_error("Cannot mount small UI config");
            }
            write(options.script,scenario);
            firstdawn::Game expected(rules,limits);expected.newGame(1,"romans",2);
            if (!expected.scenario(scenario,error)) throw std::runtime_error(error);
            const auto choices=expected.productionChoices(10);
            if (choices.size()<2 || choices[0]!="settlers" || (mode=="page" && choices.size()<=6)) throw std::runtime_error("Invalid production UI fixture");
            const auto selected=mode=="cancel" ? "settlers" : mode=="page" ? choices[6] : choices[1];
            if (mode!="page" && choices[1]!="militia") throw std::runtime_error("Early city unexpectedly offers an advanced unit");
            std::thread input([&]() {
                for (int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                auto key=[](SDL_Keycode value) {SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=value;e.key.keysym.scancode=SDL_GetScancodeFromKey(value);SDL_PushEvent(&e);};
                auto click=[](int x,int y) {SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;SDL_PushEvent(&e);};
                if (mode=="city") {key(SDLK_ESCAPE);key(SDLK_c);}
                click(20,140);key(SDLK_b); // Outside clicks and purchase keys stay inside the modal.
                if (mode=="mouse") {click(200,106);click(340,260);}
                else if (mode=="page") {key(SDLK_PAGEDOWN);key(SDLK_RETURN);}
                else {key(SDLK_HOME);key(SDLK_DOWN);key(mode=="cancel" ? SDLK_ESCAPE : SDLK_RETURN);}
                key(SDLK_ESCAPE);key(SDLK_F5);SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
            });
            int result=1;try {result=firstdawn::play(options);} catch (const std::exception& e) {error=e.what();}
            input.join();if (result) throw std::runtime_error("Production UI failed: "+mode+" "+error);
            const auto saved=read(options.saveDirectory+"/first-city.json");const auto& game=saved.contains("payload") ? saved["payload"] : saved;
            const auto& city=game["cities"].at(0);uint64_t shields=0,money=0,turn=0;
            if (!scrp::Json::readUInt64(city["shields"],shields) || !scrp::Json::readUInt64(game["money"],money) || !scrp::Json::readUInt64(game["turn"],turn) ||
                city["production"].str!=selected || shields!=7 || money!=1000 || turn!=0)
                throw std::runtime_error("Unexpected production UI result: "+mode);
        }
        scrp::Vfs::unmountAll();std::cout<<"Production UI: 5 input replays passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
