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
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <thread>
#include <vector>
using J=scrp::JsonValue;
J read(const std::string& path){std::ifstream f(path);J j;if(!f || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j))throw std::runtime_error("Cannot read occupation UI fixture");return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
void write(const std::filesystem::path& path,const J& j){std::filesystem::create_directories(path.parent_path());std::string s;if(!scrp::Json::stringify(j,s))throw std::runtime_error("Invalid occupation UI fixture");std::ofstream f(path);f<<s;}
int main(){try{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    for(const std::string mode:{"instant_confirmations","visible","hidden","disabled","route_visible","route_hidden","route_disabled","elimination_visible","elimination_hidden","elimination_disabled","replacement_visible","replacement_hidden","replacement_disabled","starvation_early","starvation_late","defeat_replay","defeat_disabled","defeat_saved"}) {
        firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";options.diagnostic=true;
        options.saveDirectory="build/occupation-ui-"+run+"-"+mode;options.script=options.saveDirectory+"/scenario.json";
        const bool route=mode.find("route_")==0;
        const bool elimination=mode.find("elimination_")==0;
        const bool replacement=mode.find("replacement_")==0;
        const bool starvation=mode.find("starvation_")==0,defeat=mode.find("defeat_")==0;
        options.reveal=mode=="route_visible" || mode=="elimination_visible" || mode=="replacement_visible";
        auto script=read((elimination || replacement || starvation || defeat) ? "tests/scenarios/late_elimination.json" : route ? "tests/scenarios/rival_routes.json" : "tests/scenarios/rival_occupation.json");
        if(replacement) {field(field(script,"setup"),"turn").number=100;field(field(script,"setup"),"year").number=-1000;}
        if(starvation) {
            auto& scene=field(script,"setup");J deficit;deficit.type=J::Type::Number;deficit.number=1;field(scene,"cities").array[0].object.emplace_back("food_deficit",deficit);field(field(scene,"cities").array[0],"population").number=1;
            for(auto& u:field(scene,"units").array) if(u["owner"].asInt()==3 && u["type"].asString()=="settlers") {
                if(u.contains("home"))field(u,"home").number=0;else {J home;home.type=J::Type::Number;home.number=0;u.object.emplace_back("home",home);}
            }
            if(mode=="starvation_early") {field(scene,"turn").number=100;field(scene,"year").number=-1000;}
        }
        if(defeat) {
            auto& cities=field(field(script,"setup"),"cities").array;field(cities[0],"owner").number=0;
            cities.erase(std::remove_if(cities.begin(),cities.end(),[](const J& c){return c["id"].asInt()!=20 && c["owner"].asInt()==0;}),cities.end());
        }
        if(route || elimination || replacement || starvation || defeat) {auto& commands=field(script,"commands").array;if(mode!="defeat_saved")commands.erase(commands.begin()+1,commands.end());script.object.erase(std::remove_if(script.object.begin(),script.object.end(),[](const auto& p){return p.first=="expect";}),script.object.end());}
        if(mode=="hidden") {
            auto& setup=field(script,"setup");auto& city=field(setup,"cities").array[0];
            field(city,"owner").number=2;field(city,"shields").number=0;field(city,"production").str="barracks";field(setup,"capital").number=0;
            for(auto& u:field(setup,"units").array) if(u["id"].asInt()==7 || u["id"].asInt()==8 || u["id"].asInt()==9) {
                J owner;owner.type=J::Type::Number;owner.number=2;u.object.emplace_back("owner",owner);
            }
            auto copy=field(setup,"foreign_treasuries").array[0];field(copy,"owner").number=2;field(copy,"money").number=1200;field(setup,"foreign_treasuries").array.push_back(copy);
            copy=field(setup,"foreign_economies").array[0];field(copy,"owner").number=2;field(setup,"foreign_economies").array.push_back(copy);
            copy=field(setup,"foreign_knowledge").array[0];field(copy,"owner").number=2;J tech;tech.type=J::Type::String;tech.str="physics";field(copy,"known").array.push_back(tech);field(setup,"foreign_knowledge").array.push_back(copy);
        }
        write(options.script,script);auto config=read("assets/data/game.json");field(field(config,"turn_flow"),"confirm_end_of_turn").boolean=true;
        if(mode=="instant_confirmations" || mode=="disabled" || mode=="route_disabled" || mode=="elimination_disabled" || mode=="replacement_disabled" || mode=="defeat_disabled") {field(field(config,"animation"),"unit_move_ms").number=0;field(field(config,"animation"),"battle_ms").number=0;}
        const auto mod=std::filesystem::path(options.saveDirectory)/"mod";write(mod/"data/game.json",config);
        scrp::Vfs::unmountAll();scrp::Vfs::mountDir("assets");firstdawn::Rules rules;firstdawn::Limits limits;std::string error;
        if(!rules.load(error)||!limits.load(error))throw std::runtime_error(error);
        firstdawn::Game expected(rules,limits);expected.newGame(1);
        if(!expected.scenario(script,error)||(mode!="defeat_saved" && !expected.apply({firstdawn::Order::EndTurn},error)))throw std::runtime_error(error);
        if(defeat) {if(!expected.defeated())throw std::runtime_error("Invalid defeat UI result");}
        else if(starvation) {if(mode=="starvation_late" ? !expected.eliminated(3) || expected.eliminations()[0].captor!=-1 : expected.snapshot()["replacements"].size()!=1 || expected.snapshot()["replacements"].at(0)["captor"].type!=J::Type::Null)throw std::runtime_error("Invalid starvation UI result");}
        else if(replacement) {if(expected.eliminated(3) || expected.snapshot()["replacements"].size()!=1)throw std::runtime_error("Invalid replacement UI result");}
        else if(elimination) {if(!expected.eliminated(3) || expected.eliminations().size()!=1)throw std::runtime_error("Invalid elimination UI result");}
        else if(route ? !expected.unit(30) || expected.unit(30)->landTargetX!=12 : !expected.cityAt(10,10) || expected.cityAt(10,10)->owner!=3 || expected.conquestChoice())throw std::runtime_error("Invalid occupation UI result");
        if(!scrp::Vfs::mountDir(mod.string()))throw std::runtime_error("Cannot mount occupation UI configuration");
        std::string wanted; if(!scrp::Json::stringify(expected.snapshot(),wanted))throw std::runtime_error("Invalid occupation UI expectation");
        std::string inputError,observedTurn="no committed save";
        std::thread input([&](){
            try {
                auto wait=[&](auto ready,const char* stage) {
                    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
                    while(!ready()) {
                        if(std::chrono::steady_clock::now()>=deadline)throw std::runtime_error(std::string("Occupation UI timed out: ")+stage);
                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    }
                };
                wait([](){return SDL_WasInit(SDL_INIT_VIDEO)!=0;},"video initialization");
                const auto fence=SDL_RegisterEvents(1);
                if(fence==Uint32(-1))throw std::runtime_error(SDL_GetError());
                auto keys=[&](std::initializer_list<SDL_Keycode> batch) {
                    std::vector<SDL_Event> events;
                    for(const auto key:batch) {SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=key;e.key.keysym.scancode=SDL_GetScancodeFromKey(key);events.push_back(e);}
                    SDL_Event e{};e.type=fence;events.push_back(e);
                    if(SDL_PeepEvents(events.data(),int(events.size()),SDL_ADDEVENT,0,0)!=int(events.size()))throw std::runtime_error("Cannot queue occupation UI input");
                    wait([&](){return !SDL_HasEvent(fence);},"event processing");
                };
                auto saved=[&]() {
                    // During replay the key can be deferred after its SDL fence.
                    // Observe the committed payload rather than file timestamps.
                    wait([&](){
                        std::ifstream file(std::filesystem::path(options.saveDirectory)/"first-city.json");J saved;std::string text;
                        if(!file || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),saved)) return false;
                        const auto& payload=saved.contains("payload") ? saved["payload"] : saved;uint64_t turn=0;
                        if(scrp::Json::readUInt64(payload["turn"],turn)) observedTurn=std::to_string(turn);
                        return scrp::Json::stringify(payload,text) && text==wanted;
                    },"expected saved turn");
                };
                keys({}); // The first draw must finish before submitting input.
                if(mode=="defeat_saved") keys({SDLK_F5});
                else if(mode=="visible" || mode=="instant_confirmations") keys({SDLK_RETURN,SDLK_RETURN,SDLK_SPACE,SDLK_F5});
                else keys({SDLK_RETURN,SDLK_F5});
                saved();
                if(defeat) {keys({SDLK_RETURN,SDLK_SPACE,SDLK_UP,SDLK_LEFT,SDLK_F5});saved();keys({SDLK_F3});keys({SDLK_ESCAPE});keys({SDLK_F5});saved();}
                keys({SDLK_F9});keys({SDLK_F5});saved();
            } catch(const std::exception& e) {inputError=std::string(e.what())+"; last saved turn="+observedTurn;}
            SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
        });
        int result=1;try{result=firstdawn::play(options);}catch(const std::exception& e){error=e.what();}input.join();
        if(result || !inputError.empty()) {
            write(std::filesystem::path(options.saveDirectory)/"expected.json",expected.snapshot());
            throw std::runtime_error("Occupation UI failed: "+mode+" "+(inputError.empty() ? error : inputError)+" (snapshots in "+options.saveDirectory+")");
        }
        const auto saved=read(options.saveDirectory+"/first-city.json");const auto& payload=saved.contains("payload") ? saved["payload"] : saved;
        firstdawn::Game actual(rules,limits);if(!actual.restore(payload,error))throw std::runtime_error(error);
        std::string a,b;scrp::Json::stringify(actual.snapshot(),a);scrp::Json::stringify(expected.snapshot(),b);
        if(a!=b) {write(std::filesystem::path(options.saveDirectory)/"actual.json",actual.snapshot());write(std::filesystem::path(options.saveDirectory)/"expected.json",expected.snapshot());throw std::runtime_error("Occupation UI changed state: "+mode);}
    }
    std::cout<<"Occupation UI: 18 capture/route/elimination/replacement/starvation/defeat replay/save/load paths passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Occupation UI failure: "<<e.what()<<'\n';return 1;}}
