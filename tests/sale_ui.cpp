#define SDL_MAIN_HANDLED
#include "game/Play.h"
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

int main() {
    try {
        SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        if (!scrp::Vfs::mountDir("assets")) throw std::runtime_error("Missing test assets");
        const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        for (const std::string mode:{"cancel","confirm","keyboard","mouse","repeat","list","page"}) {
            firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();
            options.resources="unavailable-originals";options.diagnostic=true;options.buildings=true;
            options.script="tests/scenarios/sale_preview.json";
            options.saveDirectory="build/sale-ui-"+run+"-"+mode;
            if (mode!="list" && mode!="page") options.saleBuilding="library";
            if (mode=="page") {
                options.script="tests/scenarios/sale_catalog.json";
                std::ifstream source("assets/data/game.json");scrp::JsonValue config;
                if (!scrp::Json::parse(std::string(std::istreambuf_iterator<char>(source),{}),config)) throw std::runtime_error("Missing UI config");
                for (auto& field:config.object) if (field.first=="window") for (auto& option:field.second.object) {
                    if (option.first=="width") option.second.number=320;
                    if (option.first=="height") option.second.number=200;
                }
                const auto overlay=std::filesystem::u8path(options.saveDirectory)/"mod";
                std::filesystem::create_directories(overlay/"data");std::string json;
                if (!scrp::Json::stringify(config,json)) throw std::runtime_error("Invalid UI config");
                {std::ofstream file(overlay/"data"/"game.json");file<<json;}
                if (!scrp::Vfs::mountDir(overlay.u8string())) throw std::runtime_error("Cannot mount small UI config");
            }
            std::thread input([&]() {
                for (int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
                // World/scenario loading precedes video initialization. Allow the initial draw.
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                auto key=[](SDL_Keycode key) {SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=key;e.key.keysym.scancode=SDL_GetScancodeFromKey(key);SDL_PushEvent(&e);};
                auto click=[](int x,int y) {SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;SDL_PushEvent(&e);};
                if (mode=="list" || mode=="page") {key(SDLK_PAGEDOWN);key(SDLK_END);key(SDLK_RETURN);key(SDLK_y);}
                else {
                    click(20,140);key(SDLK_PAGEUP); // Modal input must not reach the city queue.
                    if (mode=="cancel") key(SDLK_RETURN); // Enter alone cancels.
                    else if (mode=="mouse") click(308,190);
                    else if (mode=="keyboard") {key(SDLK_RIGHT);key(SDLK_RETURN);}
                    else key(SDLK_y);
                    if (mode=="repeat") {key(SDLK_END);key(SDLK_RETURN);key(SDLK_y);key(SDLK_ESCAPE);}
                }
                key(SDLK_ESCAPE);key(SDLK_ESCAPE);key(SDLK_LEFTBRACKET);
                SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
            });
            int result=1;std::string failure;
            try {result=firstdawn::play(options);} catch (const std::exception& e) {failure=e.what();}
            input.join();if (result) throw std::runtime_error("Sale UI failed: "+mode+" "+failure);
            std::ifstream file(std::filesystem::u8path(options.saveDirectory)/"first-city.json");
            if (!file) throw std::runtime_error("Sale UI did not save: "+mode);
            scrp::JsonValue saved;const std::string text(std::istreambuf_iterator<char>(file),{});
            if (!scrp::Json::parse(text,saved)) throw std::runtime_error("Invalid UI test save");
            // SaveStore wraps the game payload in a versioned envelope.
            const auto& game=saved.contains("payload") ? saved["payload"] : saved;
            uint64_t money=0,turn=0;if (!scrp::Json::readUInt64(game["money"],money) || !scrp::Json::readUInt64(game["turn"],turn)) throw std::runtime_error("Missing UI treasury or turn");
            const auto& city=game["cities"].at(0);bool library=false,walls=false;
            for (const auto& id:city["buildings"].array) {library=library || id.str=="library";walls=walls || id.str=="city_walls";}
            const auto expected=mode=="cancel" ? 1000u : mode=="list" ? 1120u : mode=="page" ? 1160u : 1080u;
            if (money!=expected || library!=(mode=="cancel" || mode=="list" || mode=="page") || walls!=(mode!="list") ||
                city["walls"].boolean!=(mode!="list") || city["production"].str!="settlers" || turn!=0)
                throw std::runtime_error("Unexpected sale UI result: "+mode);
        }
        scrp::Vfs::unmountAll();std::cout<<"Building sale UI: 7 input replays passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
