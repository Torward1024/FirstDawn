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
J read(const std::string& path){std::ifstream f(path);J j;if(!f || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j))throw std::runtime_error("Cannot read government UI fixture");return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
void write(const std::filesystem::path& path,const J& j){std::filesystem::create_directories(path.parent_path());std::string s;if(!scrp::Json::stringify(j,s))throw std::runtime_error("Invalid government UI fixture");std::ofstream f(path);f<<s;}
int main(){try{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    for(const std::string mode:{"cancel","reject","waiting","ready","select","pyramids","mouse"}) {
        firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";options.diagnostic=true;options.saveDirectory="build/government-ui-"+run+"-"+mode;
        options.script=options.saveDirectory+"/scenario.json";
        auto script=read("tests/scenarios/government.json");field(script,"commands").array.clear();
        auto command=[&](const char* text){J j;if(!scrp::Json::parse(text,j))throw std::runtime_error("Invalid command");field(script,"commands").array.push_back(j);};
        if(mode=="pyramids") {J j;scrp::Json::parse("\"pyramids\"",j);field(field(field(script,"setup"),"cities").array[0],"buildings").array.push_back(j);}
        if(mode=="waiting" || mode=="ready" || mode=="select" || mode=="pyramids") command(R"({"order":"government","name":"revolution"})");
        const int turns=mode=="waiting" ? 2 : (mode=="ready" || mode=="select") ? 4 : 0;
        for(int i=0;i<turns;++i) command(R"({"order":"end_turn"})");
        write(options.script,script);auto config=read("assets/data/game.json");
        field(field(config,"turn_flow"),"confirm_end_of_turn").boolean=false;
        const auto mod=std::filesystem::path(options.saveDirectory)/"mod";write(mod/"data"/"game.json",config);
        firstdawn::Rules rules;firstdawn::Limits limits;std::string error;
        scrp::Vfs::unmountAll();scrp::Vfs::mountDir("assets");if(!rules.load(error)||!limits.load(error))throw std::runtime_error(error);
        firstdawn::Game expected(rules,limits);expected.newGame(1);if(!expected.scenario(script,error))throw std::runtime_error(error);
        if(mode=="select" || mode=="pyramids" || mode=="mouse") {
            const char* name=mode=="select" ? "monarchy" : mode=="pyramids" ? "democracy" : "revolution";
            if(!expected.apply({firstdawn::Order::Government,0,0,0,name},error))throw std::runtime_error(error);
        }
        if(!scrp::Vfs::mountDir(mod.string()))throw std::runtime_error("Cannot mount action UI configuration");
        std::thread input([&](){
            for(int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i)std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            auto key=[](SDL_Keycode k){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=k;e.key.keysym.scancode=SDL_GetScancodeFromKey(k);SDL_PushEvent(&e);};
            auto pause=[](){std::this_thread::sleep_for(std::chrono::milliseconds(100));};
            if(mode=="cancel" || mode=="reject") {
                key(SDLK_F10);pause();
                for (int i=0;i<4;++i) key(SDLK_DOWN); // Luxury, Options, Save, Revolution.
                key(SDLK_RETURN);pause();
                key(mode=="cancel" ? SDLK_ESCAPE : SDLK_RETURN);key(SDLK_RETURN);pause();
            }
            if(mode=="select" || mode=="pyramids") {
                for(int i=0;i<(mode=="select" ? 1 : 4);++i) key(SDLK_DOWN);
                key(SDLK_RETURN);key(SDLK_RETURN);
            }
            if(mode=="ready") {key(SDLK_ESCAPE);key(SDLK_SPACE);key(SDLK_RIGHT);}
            if(mode=="mouse") {
                auto click=[](int x,int y){SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;SDL_PushEvent(&e);};
                click(12,6);pause();click(20,config["layout"]["top"].asInt()+68);pause();
                const int w=int(config["window"]["width"].number),h=int(config["window"]["height"].number);
                click(w/2,(h-72)/2+48);
            }
            pause();key(SDLK_F5);pause();
            if(mode=="waiting" || mode=="ready") {key(SDLK_F9);pause();}
            key(SDLK_F5);pause();
            SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
        });
        int result=1;try{result=firstdawn::play(options);}catch(const std::exception& e){error=e.what();}input.join();
        if(result)throw std::runtime_error("Government UI failed: "+mode+" "+error);
        const auto saved=read(options.saveDirectory+"/first-city.json");const auto& payload=saved.contains("payload") ? saved["payload"] : saved;
        firstdawn::Game actual(rules,limits);if(!actual.restore(payload,error))throw std::runtime_error(error);
        std::string a,b;scrp::Json::stringify(actual.snapshot(),a);scrp::Json::stringify(expected.snapshot(),b);
        if(a!=b)throw std::runtime_error("Government UI changed state: "+mode);
    }
    std::cout<<"Government UI: 7 input replays passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Government UI failure: "<<e.what()<<'\n';return 1;}}
