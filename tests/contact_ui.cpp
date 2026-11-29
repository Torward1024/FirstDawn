#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "game/Game.h"
#include "scrp/Json.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <thread>
using J=scrp::JsonValue;
J read(const std::string& path){std::ifstream f(path);J j;if(!f || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j))throw std::runtime_error("Cannot read contact UI fixture");return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
void write(const std::filesystem::path& path,const J& j){std::filesystem::create_directories(path.parent_path());std::string s;if(!scrp::Json::stringify(j,s))throw std::runtime_error("Invalid contact UI fixture");std::ofstream f(path);f<<s;}
int main(){try{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    for(const std::string mode:{"checkpoint","chained","signed","moving","round"}) {
        firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";options.diagnostic=true;
        options.seed=mode=="moving" ? 81 : 1;options.saveDirectory="build/contact-ui-"+run+"-"+mode;options.script=options.saveDirectory+"/scenario.json";
        auto script=read(mode=="moving" ? "tests/scenarios/contact_movement.json" : "tests/scenarios/contact_phases.json");
        if(mode=="round") {
            options.civilization="babylonians";options.competition=3;
            script=read("tests/scenarios/human_round.json");field(script,"commands").array.clear();
            script.object.erase(std::remove_if(script.object.begin(),script.object.end(),[](const auto& p){return p.first=="expect";}),script.object.end());
        }
        if(mode=="signed") {auto& city=field(field(script,"setup"),"cities").array[0];field(city,"food").str.clear();field(city,"food").number=0;field(city,"shields").number=0;}
        write(options.script,script);
        auto config=read("assets/data/game.json");field(field(config,"turn_flow"),"confirm_end_of_turn").boolean=false;
        field(field(config,"animation"),"unit_move_ms").number=80;field(field(config,"animation"),"battle_ms").number=80;
        const auto mod=std::filesystem::path(options.saveDirectory)/"mod";write(mod/"data/game.json",config);
        firstdawn::Rules rules;firstdawn::Limits limits;std::string error;
        scrp::Vfs::unmountAll();scrp::Vfs::mountDir("assets");if(!rules.load(error)||!limits.load(error))throw std::runtime_error(error);
        firstdawn::Game expected(rules,limits);
        expected.newGame(options.seed,options.civilization,options.difficulty,{},std::nullopt,options.competition);
        if(!expected.scenario(script,error))throw std::runtime_error(error);
        if(mode=="round" && !expected.apply({firstdawn::Order::Skip,1},error))throw std::runtime_error(error);
        if(!expected.apply({firstdawn::Order::EndTurn},error))throw std::runtime_error(error);
        if(!expected.turnPending())throw std::runtime_error("Missing contact checkpoint");
        auto answer=[&](const char* action,firstdawn::Order order=firstdawn::Order::Audience) {
            if(!expected.apply({order,0,expected.audience().owner,0,action},error))throw std::runtime_error(error);
        };
        if(mode!="checkpoint") answer("decline");
        if(mode=="round") {
            if(expected.turn()!=11 || expected.audience().owner!=1)throw std::runtime_error("Missing incoming meeting");
            answer("decline");
            if(!expected.unit(41) || expected.unit(41)->home!=20)throw std::runtime_error("Missing completed human unit");
            if(!expected.apply({firstdawn::Order::Skip,41},error))throw std::runtime_error(error);
        }
        if(mode=="signed") {answer("receive");answer("accept",firstdawn::Order::Peace);answer("leave");}
        if(!scrp::Vfs::mountDir(mod.string()))throw std::runtime_error("Cannot mount contact UI configuration");
        bool inputReady=true;
        std::thread input([&](){
            for(int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i)std::this_thread::sleep_for(std::chrono::milliseconds(50));
            auto pause=[](int ms=150){std::this_thread::sleep_for(std::chrono::milliseconds(ms));};
            auto key=[](SDL_Keycode k){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=k;e.key.keysym.scancode=SDL_GetScancodeFromKey(k);SDL_PushEvent(&e);};
            const auto save=std::filesystem::path(options.saveDirectory)/"first-city.json";
            auto stamp=[&]() {std::error_code ec;auto t=std::filesystem::last_write_time(save,ec);return ec ? std::filesystem::file_time_type::min() : t;};
            auto saved=[&]() {
                const auto before=stamp();
                for(int i=0;i<100;++i) {key(SDLK_LEFTBRACKET);pause(50);if(stamp()!=before)return;}
                inputReady=false;
            };
            auto loaded=[&]() {key(SDLK_RIGHTBRACKET);saved();};
            // A completed save is an input barrier, including after a load/replay.
            pause(500);key(mode=="round" ? SDLK_SPACE : SDLK_RETURN);saved();loaded();
            if(mode!="checkpoint") {key(SDLK_n);key(SDLK_n);saved();}
            if(mode=="round") {loaded();key(SDLK_n);key(SDLK_n);saved();key(SDLK_SPACE);saved();}
            if(mode=="signed") {
                key(SDLK_y);saved();key(SDLK_DOWN);key(SDLK_RETURN);saved();loaded();
                key(SDLK_RETURN);key(SDLK_RETURN);saved();
            }
            if(mode=="chained") loaded();
            key(SDLK_LEFTBRACKET);pause();SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
        });
        int result=1;try{result=firstdawn::play(options);}catch(const std::exception& e){error=e.what();}input.join();
        if(!inputReady)throw std::runtime_error("Contact UI input barrier timed out");
        if(result)throw std::runtime_error("Contact UI failed: "+mode+" "+error);
        const auto saved=read(options.saveDirectory+"/first-city.json");const auto& payload=saved.contains("payload") ? saved["payload"] : saved;
        firstdawn::Game actual(rules,limits);if(!actual.restore(payload,error))throw std::runtime_error(error);
        std::string a,b;scrp::Json::stringify(actual.snapshot(),a);scrp::Json::stringify(expected.snapshot(),b);
        if(a!=b)throw std::runtime_error("Contact UI changed continuation: "+mode);
    }
    std::cout<<"Contact UI: 5 input/replay/save continuations passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Contact UI failure: "<<e.what()<<'\n';return 1;}}
