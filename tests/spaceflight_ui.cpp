#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "scrp/Json.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <thread>

int spaceflightUI() {
    using namespace std::chrono_literals;
    namespace fs=std::filesystem;
    using J=scrp::JsonValue;
    scrp::Vfs::mountDir(".");scrp::Vfs::mountDir("assets");
    SDL_SetMainReady();
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    firstdawn::PlayOptions options;
    options.base=fs::current_path().u8string();
    options.resources="unavailable-originals";
    options.diagnostic=true;
    options.civilization="romans";
    options.difficulty=0;
    options.competition=7;
    options.script="tests/scenarios/spaceflight.json";
    options.scenarioStart=true;
    options.saveDirectory="build/spaceflight-ui-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::string failure;
    std::thread input([&] {
        try {
            for (int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i) std::this_thread::sleep_for(50ms);
            std::this_thread::sleep_for(450ms);
            auto key=[](SDL_Keycode symbol) {
                SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=symbol;
                e.key.keysym.scancode=SDL_GetScancodeFromKey(symbol);
                if (SDL_PushEvent(&e)!=1) throw std::runtime_error("Cannot queue spacecraft input");
                std::this_thread::sleep_for(65ms);
            };
            auto saved=[&](bool launched) {
                for (int i=0;i<50;++i) {
                    std::ifstream f(fs::path(options.saveDirectory)/"first-city.json");
                    J root;
                    if (f && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),root)) {
                        const auto& hull=(root.contains("payload") ? root["payload"] : root)["player_spacecraft"];
                        if (hull.contains("launched") && hull["launched"].boolean==launched && hull["parts"].size()==20) return;
                    }
                    std::this_thread::sleep_for(50ms);
                }
                throw std::runtime_error(launched ? "World menu launch did not survive saving" : "Initial dock save failed");
            };
            key(SDLK_LEFTBRACKET);saved(false);
            key(SDLK_F11);for (int i=0;i<5;++i) key(SDLK_DOWN);key(SDLK_RETURN);
            key(SDLK_RETURN); // Roman dock.
            key(SDLK_l);key(SDLK_ESCAPE); // Keep the hull after cancelling.
            key(SDLK_l);key(SDLK_DOWN);key(SDLK_RETURN);
            key(SDLK_LEFTBRACKET);saved(true);
            key(SDLK_RIGHTBRACKET);key(SDLK_LEFTBRACKET);saved(true);
        } catch (const std::exception& e) {failure=e.what();}
        SDL_Event e{};e.type=SDL_QUIT;SDL_PushEvent(&e);
    });
    int code=1;
    try {code=firstdawn::play(options);} catch (...) {input.join();throw;}
    input.join();
    if (!failure.empty()) throw std::runtime_error(failure);
    return code;
}
