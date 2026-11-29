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
J read(const std::string& path){std::ifstream f(path);J j;if(!f || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j))throw std::runtime_error("Cannot read diplomacy UI fixture");return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
void write(const std::filesystem::path& path,const J& j){std::filesystem::create_directories(path.parent_path());std::string s;if(!scrp::Json::stringify(j,s))throw std::runtime_error("Invalid diplomacy UI fixture");std::ofstream f(path);f<<s;}
int main(){try{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    for(const std::string mode:{"pending","received","declined","escape","mouse","leave"}) {
        firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";options.diagnostic=true;options.saveDirectory="build/diplomacy-ui-"+run+"-"+mode;
        options.script=options.saveDirectory+"/scenario.json";
        auto script=read("tests/scenarios/diplomacy.json");field(script,"commands").array.clear();
        field(script,"commands").array.push_back([](){J j;scrp::Json::parse(R"({"order":"move","unit":1,"dx":1,"dy":0})",j);return j;}());
        write(options.script,script);auto config=read("assets/data/game.json");
        field(field(config,"turn_flow"),"confirm_end_of_turn").boolean=false;
        const auto mod=std::filesystem::path(options.saveDirectory)/"mod";write(mod/"data"/"game.json",config);
        firstdawn::Rules rules;firstdawn::Limits limits;std::string error;
        scrp::Vfs::unmountAll();scrp::Vfs::mountDir("assets");if(!rules.load(error)||!limits.load(error))throw std::runtime_error(error);
        firstdawn::Game expected(rules,limits);expected.newGame(1);if(!expected.scenario(script,error))throw std::runtime_error(error);
        auto answer=[&](const char* action){if(!expected.apply({firstdawn::Order::Audience,0,3,0,action},error))throw std::runtime_error(error);};
        if(mode=="received" || mode=="leave") answer("receive");
        if(mode=="leave") answer("leave");
        if(mode=="declined" || mode=="escape" || mode=="mouse") answer("decline");
        if(!scrp::Vfs::mountDir(mod.string()))throw std::runtime_error("Cannot mount action UI configuration");
        std::thread input([&](){
            for(int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i)std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            auto key=[](SDL_Keycode k){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=k;e.key.keysym.scancode=SDL_GetScancodeFromKey(k);SDL_PushEvent(&e);};
            if(mode=="received" || mode=="leave") key(SDLK_y);
            if(mode=="declined") key(SDLK_n);
            if(mode=="escape") key(SDLK_ESCAPE);
            if(mode=="mouse") {
                SDL_Event click{};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
                const int width=int(config["window"]["width"].number),height=int(config["window"]["height"].number);
                click.button.x=width/2;click.button.y=(height-112)/2+85;
                SDL_PushEvent(&click);
            }
            if(mode=="leave") {std::this_thread::sleep_for(std::chrono::milliseconds(100));key(SDLK_ESCAPE);key(SDLK_RETURN);}
            std::this_thread::sleep_for(std::chrono::milliseconds(100));key(SDLK_LEFTBRACKET);
            if(mode=="received" || mode=="pending") {key(SDLK_RIGHTBRACKET);key(SDLK_RIGHT);key(SDLK_SPACE);}
            std::this_thread::sleep_for(std::chrono::milliseconds(200));key(SDLK_LEFTBRACKET);
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
        });
        int result=1;try{result=firstdawn::play(options);}catch(const std::exception& e){error=e.what();}input.join();
        if(result)throw std::runtime_error("Diplomacy UI failed: "+mode+" "+error);
        const auto saved=read(options.saveDirectory+"/first-city.json");const auto& payload=saved.contains("payload") ? saved["payload"] : saved;
        firstdawn::Game actual(rules,limits);if(!actual.restore(payload,error))throw std::runtime_error(error);
        std::string a,b;scrp::Json::stringify(actual.snapshot(),a);scrp::Json::stringify(expected.snapshot(),b);
        if(a!=b)throw std::runtime_error("Diplomacy UI changed state: "+mode);
    }
    std::cout<<"Diplomacy UI: 6 input replays passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Diplomacy UI failure: "<<e.what()<<'\n';return 1;}}
