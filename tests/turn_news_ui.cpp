#define SDL_MAIN_HANDLED
#include "game/Game.h"
#include "game/Play.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>

using namespace firstdawn;
namespace fs=std::filesystem;
int main(int argc,char** argv) {
    using namespace std::chrono_literals;
    try {
        const bool licensed=argc==2;
        SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        if (licensed && !scrp::Vfs::mountDir(argv[1])) throw std::runtime_error("Missing licensed installation");
        const auto dir=(fs::current_path()/"build"/("turn-news-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())));
        fs::create_directories(dir);
        Rules rules;Limits limits;std::string error;
        if (!scrp::Vfs::mountDir("assets") || !rules.load(error) || !limits.load(error)) throw std::runtime_error(error);
        Game source(rules,limits);source.newGame(1,"romans",2,"",{},3);
        auto initial=source.snapshot();initial.object.emplace_back("palace_awards",scrp::Json::uint64Value(1));
        if (!source.restore(initial,error)) throw std::runtime_error(error);
        scrp::SaveStore saves(dir.string());
        const std::string slot="first-city.json";
        std::vector<TurnEvent> reports={{"world.pirates_land",{{"city","North"}},std::make_pair(20,11)},
            {"world.barbarian_ransom",{{"gold","100"}},std::make_pair(6,4)},{"world.palace_award",{}}};
        if (licensed) reports.erase(reports.begin(),reports.end()-1);
        if (!source.save(saves,slot,error,reports)) throw std::runtime_error(error);
        PlayOptions options;options.base=fs::current_path().string();options.resources=licensed ? argv[1] : "missing-originals";
        options.diagnostic=!licensed;options.seed=1;options.difficulty=2;options.civilization="romans";options.competition=3;
        options.script="tests/fixtures/independent_turns.json";options.scenarioStart=true;options.saveDirectory=fs::relative(dir,fs::current_path()).string();
        std::string failure,playError;std::atomic<bool> stopped{false};
        std::thread input([&] {
            auto key=[](SDL_Keycode k) {
                SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=k;e.key.keysym.scancode=SDL_GetScancodeFromKey(k);SDL_PushEvent(&e);
            };
            try {
                for (int i=0;i<150 && !stopped && !SDL_WasInit(SDL_INIT_VIDEO);++i) std::this_thread::sleep_for(30ms);
                std::this_thread::sleep_for(500ms);
                auto checkpoint=[&](size_t count,bool chooseStyle=false) {
                    const auto written=fs::last_write_time(dir/slot);
                    for (int i=0;i<80 && !stopped;++i) {
                        key(SDLK_LEFTBRACKET);std::this_thread::sleep_for(50ms);
                        std::error_code ec;const auto stamp=fs::last_write_time(dir/slot,ec);
                        if (ec || stamp==written) continue;
                        Game copy(rules,limits);std::vector<TurnEvent> pending;std::string detail;
                        if (!copy.load(saves,slot,detail,&pending)) continue;
                        if (pending.size()!=count || (count && (pending.front().key!=reports[reports.size()-count].key ||
                            pending.front().focus!=reports[reports.size()-count].focus))) throw std::runtime_error("Unread reports after saving: expected "+std::to_string(count)+", got "+std::to_string(pending.size()));
                        if (chooseStyle && pending.front().arguments!=std::vector<std::pair<std::string,std::string>>{{"section","3"}})
                            throw std::runtime_error("Palace style choice was lost");
                        if (!count && copy.palaceSprite(3)!=std::make_optional(std::make_pair(1,0)))
                            throw std::runtime_error("Palace award was lost or spent twice");
                        return;
                    }
                    throw std::runtime_error("Timed out saving a campaign report");
                };
                if (licensed) {
                    key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);checkpoint(1);
                    key(SDLK_RETURN);std::this_thread::sleep_for(100ms);
                    key(SDLK_3);std::this_thread::sleep_for(150ms);checkpoint(1,true);
                    key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(200ms);checkpoint(1,true);
                    key(SDLK_2);std::this_thread::sleep_for(150ms);checkpoint(1);
                    key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(200ms);checkpoint(1);
                    key(SDLK_RETURN);std::this_thread::sleep_for(150ms);checkpoint(0);
                } else {
                    key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);checkpoint(3);
                    key(SDLK_RETURN);std::this_thread::sleep_for(200ms);checkpoint(2);
                    key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(200ms);checkpoint(2);
                    key(SDLK_RETURN);std::this_thread::sleep_for(200ms);checkpoint(1);
                    key(SDLK_RETURN);std::this_thread::sleep_for(200ms);checkpoint(1,true);
                    key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(200ms);checkpoint(1,true);
                    key(SDLK_DOWN);key(SDLK_RETURN);std::this_thread::sleep_for(200ms);checkpoint(0);
                }
            } catch (const std::exception& e) {failure=e.what();}
            SDL_Event e{};e.type=SDL_QUIT;SDL_PushEvent(&e);
        });
        int result=-1;
        try {result=play(options);} catch (const std::exception& e) {playError=e.what();}
        stopped=true;input.join();
        if (!playError.empty()) throw std::runtime_error(playError);
        if (result || !failure.empty()) throw std::runtime_error(failure.empty() ? "Could not play campaign" : failure);
        fs::remove_all(dir);
        std::cout<<"Saved event dialogs preserve the unread report and map focus\n";
        return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
