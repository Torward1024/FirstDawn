#define SDL_MAIN_HANDLED
#include "SeaWorld.h"
#include "game/Play.h"
#include <SDL.h>
#include <chrono>
#include <filesystem>
#include <thread>

namespace {
using namespace fleettest;
using namespace std::chrono_literals;

void key(SDL_Keycode code) {
    SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=code;e.key.keysym.scancode=SDL_GetScancodeFromKey(code);
    CHECK(SDL_PushEvent(&e)==1);
}
void click(int x,int y) {
    SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;
    CHECK(SDL_PushEvent(&e)==1);
}
void checkSaved(const Game& expected,const std::string& directory,const char* step) {
    const auto wanted=encode(expected.snapshot());
    const auto path=std::filesystem::path(directory)/"first-city.json";
    key(SDLK_F5);
    for (int attempt=0;attempt<60;++attempt) {
        std::this_thread::sleep_for(100ms);
        std::string bytes;
        {std::ifstream file(path);if (file) bytes.assign(std::istreambuf_iterator<char>(file),{});}
        J saved;
        if (scrp::Json::parse(bytes,saved)) {
            auto& payload=saved.contains("payload") ? field(saved,"payload") : saved;
            erase(payload,"fame_id"); // Save metadata is outside the model snapshot.
            if (encode(payload)==wanted) return;
        }
        if (attempt==30) key(SDLK_F5);
    }
    throw std::runtime_error(std::string("Air orders UI checkpoint failed: ")+step);
}

void playMission(const Rules& rules,const Limits& limits,const std::string& resources,bool strike) {
    PlayOptions options;options.base=std::filesystem::current_path().u8string();
    options.resources=resources.empty() ? "build/absent-originals" : resources;
    options.diagnostic=resources.empty();options.civilization="romans";options.competition=3;
    options.scenarioStart=true;options.script="tests/scenarios/carrier_strike.json";
    options.saveDirectory="build/air-input-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    auto expected=start(rules,limits,read(options.script.c_str()),true);
    std::string failure;
    std::thread input([&] {
        try {
            for (int n=0;n<100 && !SDL_WasInit(SDL_INIT_VIDEO);++n) std::this_thread::sleep_for(50ms);
            std::this_thread::sleep_for(250ms);
            checkSaved(expected,options.saveDirectory,"opening");
            auto order=[&](Command cmd){std::string error;if (!expected.apply(cmd,error)) throw std::runtime_error(error);};
            if (strike) {
                click(52,4);key(SDLK_DOWN);key(SDLK_RETURN); // Orders menu, Air strike.
                for (int i=0;i<5;++i) key(SDLK_RIGHT);
                key(SDLK_RETURN);order({Order::AirStrike,1,25,20});
                checkSaved(expected,options.saveDirectory,"bomber waiting after attack");
                key(SDLK_F9);std::this_thread::sleep_for(250ms);
                key(SDLK_g);for (int i=0;i<3;++i) key(SDLK_LEFT);
                key(SDLK_RETURN);order({Order::GoTo,2,17,20});
                checkSaved(expected,options.saveDirectory,"carrier under way");
                key(SDLK_RETURN);advance(expected);checkSaved(expected,options.saveDirectory,"bomber back on deck");
            } else {
                key(SDLK_RIGHT);order({Order::Move,1,1,0});checkSaved(expected,options.saveDirectory,"manual takeoff");
                key(SDLK_h);order({Order::ReturnToBase,1});checkSaved(expected,options.saveDirectory,"manual recall");
            }
        } catch (const std::exception& e) {failure=e.what();}
        SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
    });
    int result=1;
    try {result=play(options);} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';}
    input.join();if (!failure.empty()) throw std::runtime_error(failure);CHECK(!result);
}
}
int main(int argc,char** argv) {try {
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    const std::string resources=argc==2 ? argv[1] : "";
    if (!resources.empty()) CHECK(scrp::Vfs::mountDir(resources));
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    playMission(rules,limits,resources,false);playMission(rules,limits,resources,true);
    std::cout<<"Aircraft keyboard, Orders menu and saved flight passed\n";return 0;
} catch (const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
