#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "game/Game.h"
#include "game/HallOfFame.h"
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
    for(const std::string mode:{"goto_mouse","goto_keys","instant_confirmations","visible","hidden","disabled","route_visible","route_hidden","route_disabled","elimination_visible","elimination_hidden","elimination_disabled","replacement_visible","replacement_hidden","replacement_disabled","starvation_early","starvation_late","defeat_replay","defeat_disabled","defeat_saved","civil_war_player","civil_war_rival","conquest_reward","conquest_direct","retire_menu","deadline_finish","deadline_continue_mouse","deadline_escape","deadline_warning"}) {
        firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";options.diagnostic=true;
        options.saveDirectory="build/occupation-ui-"+run+"-"+mode;options.script=options.saveDirectory+"/scenario.json";
        const bool route=mode.find("route_")==0;
        const bool goTo=mode.find("goto_")==0;
        const bool elimination=mode.find("elimination_")==0;
        const bool replacement=mode.find("replacement_")==0;
        const bool starvation=mode.find("starvation_")==0,defeat=mode.find("defeat_")==0;
        const bool civilWar=mode.find("civil_war_")==0;
        const bool conquest=mode.find("conquest_")==0;
        const bool deadline=mode.find("deadline_")==0,voluntary=mode=="retire_menu";
        options.reveal=mode=="route_visible" || mode=="elimination_visible" || mode=="replacement_visible" || mode=="civil_war_rival";
        auto script=read(goTo ? "tests/scenarios/goto.json" : (deadline || voluntary) ? "tests/scenarios/retirement.json" : conquest ? "tests/scenarios/conquest.json" : civilWar ? "tests/scenarios/civil_war.json" : (elimination || replacement || starvation || defeat) ? "tests/scenarios/late_elimination.json" : route ? "tests/scenarios/rival_routes.json" : "tests/scenarios/rival_occupation.json");
        if (mode=="deadline_warning") field(field(script,"setup"),"year").number=2079;
        if (mode=="conquest_direct") field(field(script,"setup"),"foreign_knowledge").array.clear();
        if(civilWar) {
            auto& scene=field(script,"setup");
            field(scene,"known_technologies")=field(scene,"foreign_knowledge").array[0]["known"];
            field(script,"commands").array.clear();
            script.object.erase(std::remove_if(script.object.begin(),script.object.end(),[](const auto& e){return e.first=="expect";}),script.object.end());
            if(mode=="civil_war_rival") {
                J army,town;
                if(!scrp::Json::parse(R"([{"id":1,"owner":4,"type":"armor","x":19,"y":20,"home":204,"land_destination":{"x":20,"y":20}}])",army) ||
                   !scrp::Json::parse(R"({"id":204,"name":"Thebes","owner":4,"x":20,"y":35})",town)) throw std::runtime_error("Invalid civil war UI fixture");
                field(scene,"units")=std::move(army);field(scene,"cities").array.push_back(std::move(town));
            }
        }
        if(replacement) {field(field(script,"setup"),"turn").number=100;field(field(script,"setup"),"year").number=-1000;}
        if(starvation) {
            auto& scene=field(script,"setup");J deficit;deficit.type=J::Type::Number;deficit.number=1;field(scene,"cities").array[0].object.emplace_back("food_deficit",deficit);field(field(scene,"cities").array[0],"population").number=1;
            // Slot 2 acts before the starving city in slot 3. Omit the
            // adjacent attacker from this fixture to exercise a civilian loss.
            auto& units=field(scene,"units").array;
            units.erase(std::remove_if(units.begin(),units.end(),[](const J& u){return u["id"].asInt()==10;}),units.end());
            for(auto& u:units) if(u["owner"].asInt()==3 && u["type"].asString()=="settlers") {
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
        if(!expected.scenario(script,error))throw std::runtime_error(error);
        firstdawn::Command command{firstdawn::Order::EndTurn};
        if (goTo) command={firstdawn::Order::GoTo,1,30,24};
        if (conquest || mode=="civil_war_player") command={firstdawn::Order::Move,conquest ? 6u : 1u,1,0};
        if (voluntary) command={firstdawn::Order::Retire};
        if(mode!="defeat_saved" && !expected.apply(command,error))throw std::runtime_error(error);
        std::string pendingDecision;
        if (goTo) {
            if (!expected.unit(1)->goTo || expected.unit(1)->x!=26) throw std::runtime_error("Missing player route");
        } else if(voluntary) {
            if(expected.outcome()!=firstdawn::GameOutcome::Retired)throw std::runtime_error("Missing retirement outcome");
        } else if(deadline) {
            if (mode=="deadline_warning") {
                if(!expected.apply({firstdawn::Order::Retire},error))throw std::runtime_error(error);
            } else {
                const bool keep=mode=="deadline_continue_mouse";
                if(!expected.awaitingYearLimitChoice() || !scrp::Json::stringify(expected.snapshot(),pendingDecision) ||
                   !expected.apply({firstdawn::Order::YearLimitChoice,0,0,0,keep ? "continue" : "finish"},error)) throw std::runtime_error("Invalid year-limit decision");
                if(keep && !expected.apply({firstdawn::Order::EndTurn},error))throw std::runtime_error(error);
            }
        } else if(conquest) {
            if(mode=="conquest_reward" && (!expected.conquestChoice() || !scrp::Json::stringify(expected.snapshot(),pendingDecision) ||
                !expected.apply({firstdawn::Order::Research,0,0,0,"writing"},error))) throw std::runtime_error("Invalid pending conquest reward");
            if(expected.outcome()!=firstdawn::GameOutcome::Conquest || expected.conquestScore()!=1296) throw std::runtime_error("Invalid conquest UI result");
        }
        else if(civilWar) {if(expected.civilWars().size()!=1 || expected.cityAt(35,20)->owner!=2)throw std::runtime_error("Invalid civil war UI result");}
        else if(defeat) {if(!expected.defeated())throw std::runtime_error("Invalid defeat UI result");}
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
                auto keys=[&](std::initializer_list<SDL_Keycode> batch,bool click=false,int x=0,int y=0) {
                    std::vector<SDL_Event> events;
                    if(click) {SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;events.push_back(e);}
                    for(const auto key:batch) {SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=key;e.key.keysym.scancode=SDL_GetScancodeFromKey(key);events.push_back(e);}
                    SDL_Event e{};e.type=fence;events.push_back(e);
                    if(SDL_PeepEvents(events.data(),int(events.size()),SDL_ADDEVENT,0,0)!=int(events.size()))throw std::runtime_error("Cannot queue occupation UI input");
                    wait([&](){return !SDL_HasEvent(fence);},"event processing");
                };
                auto saved=[&](const std::string& wantedPayload) {
                    // During replay the key can be deferred after its SDL fence.
                    // Observe the committed payload rather than file timestamps.
                    wait([&](){
                        std::ifstream file(std::filesystem::path(options.saveDirectory)/"first-city.json");J saved;std::string text;
                        if(!file || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),saved)) return false;
                        auto payload=saved.contains("payload") ? saved["payload"] : saved;uint64_t turn=0;
                        payload.object.erase(std::remove_if(payload.object.begin(),payload.object.end(),[](const auto& field){return field.first=="fame_id";}),payload.object.end());
                        if(scrp::Json::readUInt64(payload["turn"],turn)) observedTurn=std::to_string(turn);
                        return scrp::Json::stringify(payload,text) && text==wantedPayload;
                    },"expected saved turn");
                };
                keys({}); // The first draw must finish before submitting input.
                if (goTo) {
                    keys({SDLK_g,SDLK_ESCAPE}); // Cancel without leaving the campaign.
                    if (mode=="goto_keys") {
                        keys({SDLK_g,SDLK_RIGHT,SDLK_RIGHT,SDLK_RIGHT,SDLK_RIGHT,SDLK_RIGHT,SDLK_RIGHT,SDLK_RETURN});
                    } else {
                        const int top=config["layout"]["top"].asInt();
                        keys({},true,68,4);keys({},true,76,top+4*8+4); // Chariot: skip, fortify, wait, sentry, GoTo.
                        keys({},true,8,100); // Sidebar must not commit the destination.
                        keys({},true,30,top+24); // Minimap centers the destination in the viewport.
                        const int tile=config["layout"]["tile_size"].asInt(), side=config["layout"]["sidebar"].asInt();
                        const int bottom=config["layout"]["bottom"].asInt();
                        const int cols=(config["window"]["width"].asInt()-side)/tile;
                        const int rows=(config["window"]["height"].asInt()-top-bottom)/tile;
                        keys({},true,side+(cols/2)*tile+tile/2,top+(rows/2)*tile+tile/2);
                    }
                    keys({SDLK_LEFTBRACKET});
                } else if(voluntary || mode=="deadline_warning") {
                    if (!voluntary) {keys({SDLK_RETURN});keys({SDLK_RIGHT,SDLK_RETURN,SDLK_SPACE});}
                    if (voluntary) {
                        keys({},true,198,4);keys({},true,166,8+5+2*8); // Civilization Score.
                        keys({SDLK_ESCAPE});
                        keys({SDLK_F11,SDLK_UP,SDLK_RETURN}); // PowerGraph.
                        keys({},true);
                        // Enter the original appended Game menu row, play both speeds and export.
                        keys({SDLK_F12,SDLK_UP,SDLK_RETURN});keys({SDLK_DOWN,SDLK_RETURN});keys({SDLK_ESCAPE});
                        keys({SDLK_DOWN,SDLK_DOWN,SDLK_RETURN});keys({SDLK_ESCAPE});
                        keys({SDLK_UP,SDLK_RETURN});
                        wait([&](){return std::filesystem::exists(std::filesystem::path(options.saveDirectory)/"replay.txt");},"in-game replay export");
                    }
                    keys({SDLK_F12,SDLK_UP,SDLK_UP,SDLK_UP,SDLK_RETURN});keys({SDLK_DOWN,SDLK_RETURN});keys({SDLK_RETURN,SDLK_LEFTBRACKET});
                } else if(deadline) {
                    keys({SDLK_RETURN,SDLK_RETURN,SDLK_SPACE,SDLK_LEFTBRACKET});saved(pendingDecision);
                    keys({SDLK_RIGHTBRACKET});keys({SDLK_RIGHT,SDLK_LEFTBRACKET});saved(pendingDecision);
                    keys({SDLK_RETURN}); // PowerGraph.
                    keys({SDLK_RETURN}); // Skip the historical replay.
                    keys({SDLK_RETURN}); // Leave the score sheet.
                    keys({SDLK_RETURN}); // Leave the Hall of Fame before answering the final-year question.
                    if (mode=="deadline_continue_mouse") {
                        const int w=config["window"]["width"].asInt(),h=config["window"]["height"].asInt();
                        keys({},true,w/2,(h+132)/2-14);
                        keys({SDLK_RETURN,SDLK_LEFTBRACKET});
                    } else keys({mode=="deadline_escape" ? SDLK_ESCAPE : SDLK_RETURN,SDLK_RETURN,SDLK_LEFTBRACKET});
                } else if(conquest) {
                    keys({SDLK_RIGHT,SDLK_LEFTBRACKET});
                    if(mode=="conquest_reward") {
                        saved(pendingDecision);
                        keys({SDLK_RIGHTBRACKET});keys({SDLK_ESCAPE,SDLK_RETURN,SDLK_LEFTBRACKET});
                    }
                } else if(civilWar) {
                    keys({mode=="civil_war_player" ? SDLK_RIGHT : SDLK_RETURN});
                    keys({},true); // Dismiss the civil war after movement or replay.
                    if(mode=="civil_war_player")keys({SDLK_RETURN}); // Exit the occupied city.
                    keys({SDLK_LEFTBRACKET});
                } else if(mode=="defeat_saved") keys({SDLK_LEFTBRACKET});
                else if(mode=="visible" || mode=="instant_confirmations") keys({SDLK_RETURN,SDLK_RETURN,SDLK_SPACE,SDLK_LEFTBRACKET});
                else keys({SDLK_RETURN,SDLK_LEFTBRACKET});
                saved(wanted);
                if (mode=="conquest_direct" || mode=="conquest_reward") {
                    keys({SDLK_RIGHTBRACKET}); // Restore the completed campaign at its first newspaper.
                    keys({SDLK_RETURN}); // Dismiss the conquest newspaper.
                    keys({SDLK_RETURN}); // Advance the defeated-ruler gallery to the final banner.
                    keys({SDLK_RETURN}); // Dismiss the banner.
                }
                if (mode=="conquest_reward") {
                    // Export the final replay from the ending prompt before the score sequence.
                    keys({SDLK_RETURN});
                    keys({SDLK_UP,SDLK_RETURN});
                    wait([&](){return std::filesystem::exists(std::filesystem::path(options.saveDirectory)/"replay.txt");},"conquest replay export");
                    // The first acknowledgement leaves history, and C clears the board
                    // and reinserts this conquest. The ending underneath cannot handle C.
                    keys({SDLK_RETURN});keys({SDLK_RETURN});keys({SDLK_c});
                    wait([&](){return std::filesystem::exists(std::filesystem::path(options.saveDirectory)/
                        "hall-of-fame/00000000000000000002/result.json");},"Hall of Fame clear and reinsert");
                    keys({},true);
                }
                if (mode=="conquest_direct") {keys({SDLK_LEFTBRACKET});saved(wanted);}
                else if(expected.gameOver()) {keys({SDLK_RETURN,SDLK_SPACE,SDLK_UP,SDLK_LEFT,SDLK_LEFTBRACKET});saved(wanted);keys({SDLK_n});keys({SDLK_ESCAPE});keys({SDLK_LEFTBRACKET});saved(wanted);}
                keys({SDLK_RIGHTBRACKET});keys({SDLK_LEFTBRACKET});saved(wanted);
            } catch(const std::exception& e) {inputError=std::string(e.what())+"; last saved turn="+observedTurn;}
            SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
        });
        int result=1;try{result=firstdawn::play(options);}catch(const std::exception& e){error=e.what();}input.join();
        if(result || !inputError.empty()) {
            write(std::filesystem::path(options.saveDirectory)/"expected.json",expected.snapshot());
            throw std::runtime_error("Occupation UI failed: "+mode+" "+(result ? error+" " : "")+inputError+" (snapshots in "+options.saveDirectory+")");
        }
        const auto saved=read(options.saveDirectory+"/first-city.json");const auto& payload=saved.contains("payload") ? saved["payload"] : saved;
        firstdawn::Game actual(rules,limits);if(!actual.restore(payload,error))throw std::runtime_error(error);
        firstdawn::HallOfFame hall(scrp::SaveStore(options.saveDirectory),firstdawn::FameRules(config["hall_of_fame"]));
        hall.load();
        const auto& entry=hall.entries().front();
        if (expected.finalScore()) {
            if (!entry || entry->score!=*expected.finalScore() || hall.entries()[1] || !hall.contains(actual.fameId()))
                throw std::runtime_error("Invalid persisted ending in "+mode);
        } else if (entry) throw std::runtime_error("Unexpected Hall of Fame entry in "+mode);
        std::string a,b;scrp::Json::stringify(actual.snapshot(),a);scrp::Json::stringify(expected.snapshot(),b);
        if(a!=b) {write(std::filesystem::path(options.saveDirectory)/"actual.json",actual.snapshot());write(std::filesystem::path(options.saveDirectory)/"expected.json",expected.snapshot());throw std::runtime_error("Occupation UI changed state: "+mode);}
        if (voluntary) {
            options.smoke=true;
            for (const std::string page:{"score","power"}) {
                options.report=page;options.capture=options.saveDirectory+"/"+page+".bmp";
                if (firstdawn::play(options)) throw std::runtime_error("Failed to render "+page);
                SDL_Surface* frame=SDL_LoadBMP(options.capture.c_str());
                if (!frame) throw std::runtime_error(SDL_GetError());
                SDL_Surface* rgba=SDL_ConvertSurfaceFormat(frame,SDL_PIXELFORMAT_RGBA32,0);
                SDL_FreeSurface(frame);
                if (!rgba) throw std::runtime_error(SDL_GetError());
                const auto* pixel=static_cast<const Uint8*>(rgba->pixels)+(rgba->h*4/5)*rgba->pitch+(rgba->w/2)*4;
                const bool match=page=="score" ? pixel[0]==0 && pixel[1]==170 && pixel[2]==170 :
                                                 pixel[0]==85 && pixel[1]==85 && pixel[2]==85;
                bool plainHeader=true;
                if (page=="score") {
                    const int reportHeight=std::min(rgba->h,rgba->w*200/320);
                    const int top=(rgba->h-reportHeight)/2;
                    bool hasText=false;
                    for (int y=top;y<top+24*reportHeight/200;++y) {
                        const auto* row=static_cast<const Uint8*>(rgba->pixels)+y*rgba->pitch;
                        for (int x=rgba->w/4;x<rgba->w*3/4;++x) {
                            const auto* p=row+x*4;
                            if (!p[0] && !p[1] && !p[2]) plainHeader=false;
                            if (p[0]==255 && p[1]==255 && p[2]==255) hasText=true;
                        }
                    }
                    plainHeader=plainHeader && hasText;
                }
                SDL_FreeSurface(rgba);
                if (!match) throw std::runtime_error("Incorrect report background for "+page);
                if (!plainHeader) throw std::runtime_error("Score header must use plain white lettering");
            }
        }
    }
    std::cout<<"Occupation, ending and GoTo UI: 29 input and save/reload paths passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Occupation UI failure: "<<e.what()<<'\n';return 1;}}
