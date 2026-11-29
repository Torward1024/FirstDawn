#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "game/Game.h"
#include "game/ProductionView.h"
#include "game/ChoiceMenu.h"
#include "scrp/MicroFont.h"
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
#include <algorithm>

using J=scrp::JsonValue;
J read(const std::string& path) {
    std::ifstream file(path);J value;
    if (!file || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),value)) throw std::runtime_error("Cannot read UI fixture: "+path);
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
        for (const std::string mode:{"cancel","confirm","mouse","city","page","last_row","help_cancel","help_confirm","help_mouse",
                "completion_confirm","completion_cancel","completion_multiple","completion_auto"}) {
            const bool completion=mode.rfind("completion_",0)==0;
            scrp::Vfs::unmountAll();if (!scrp::Vfs::mountDir("assets")) throw std::runtime_error("Missing test assets");
            firstdawn::Rules rules;firstdawn::Limits limits;std::string error;
            if (!rules.load(error) || !limits.load(error)) throw std::runtime_error(error);
            if (mode=="cancel") {
                scrp::Localization locale;if (!locale.load("data/localization.json",&error)) throw std::runtime_error(error);
                firstdawn::Game facts(rules,limits);
                auto contains=[&](const firstdawn::Game& game,const std::string& id,const std::string& text) {
                    const auto lines=firstdawn::productionDetails(game,id,0,locale);
                    if (std::find(lines.begin(),lines.end(),text)==lines.end()) throw std::runtime_error("Missing production fact: "+text);
                };
                contains(facts,"settlers","Population used on completion: 1");
                contains(facts,"palace","Maintenance before exemptions: 0 gold/turn");
                contains(facts,"palace","Requires technology: Masonry");
                contains(facts,"hydro_plant","Location: River or nearby mountains");
                auto mod=rules;mod.units[0].cost=UINT64_MAX;mod.units[0].movement=4;mod.units[0].requiredWonders={"pyramids"};
                firstdawn::Game changed(mod,limits);
                contains(changed,"settlers","Cost: 18446744073709551615 shields");
                contains(changed,"settlers","Base movement: 1 + 1/3");
                contains(changed,"settlers","Requires wonder: Pyramids");
                if (firstdawn::productionEstimate(40,7,3)!=11 || firstdawn::productionEstimate(40,40,3)!=1 ||
                    firstdawn::productionEstimate(40,0,0)!=40 || firstdawn::productionEstimate(UINT64_MAX,0,UINT64_MAX)!=1 ||
                    firstdawn::productionEstimate(UINT64_MAX,0,1)!=UINT64_MAX)
                    throw std::runtime_error("Incorrect production estimate");
                if (firstdawn::productionChoiceText(rules,"militia",0,3,locale)!="Militia (4 turns, ADM:1/1/1)")
                    throw std::runtime_error("Incorrect production choice label");
                if (firstdawn::productionChoiceText(rules,"militia",0,std::nullopt,locale)!="Militia (? turns, ADM:1/1/1)")
                    throw std::runtime_error("Unavailable economy has a numeric estimate");
                if (!firstdawn::productionDetails(facts,"missing",0,locale).empty()) throw std::runtime_error("Unknown product has details");
                for (const auto& unit:rules.units) for (const auto& line:firstdawn::productionDetails(facts,unit.id,0,locale))
                    if (line.find("production.")!=std::string::npos) throw std::runtime_error("Untranslated unit fact");
                for (const auto& building:rules.buildings) for (const auto& line:firstdawn::productionDetails(facts,building.id,0,locale))
                    if (line.find("production.")!=std::string::npos) throw std::runtime_error("Untranslated building fact");
            }
            firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();
            options.resources="unavailable-originals";options.diagnostic=true;options.production=mode!="city" && !completion;
            options.buildings=mode=="city";options.saveDirectory="build/production-ui-"+run+"-"+mode;
            options.script=options.saveDirectory+"/scenario.json";
            auto scenario=read("tests/scenarios/sale_preview.json");
            field(field(scenario,"setup"),"cities").array[0].object.emplace_back("shields",scrp::Json::uint64Value(7));
            if (completion) {
                auto& cities=field(field(scenario,"setup"),"cities").array;
                auto& city=cities[0];field(city,"production").str="barracks";
                field(city,"shields")=scrp::Json::uint64Value(rules.product("barracks")->cost);
                auto& buildings=field(city,"buildings").array;
                buildings.erase(std::remove_if(buildings.begin(),buildings.end(),[](const J& id){return id.str=="barracks";}),buildings.end());
                if (mode=="completion_multiple") {
                    auto other=city;field(other,"id").number=20;field(other,"x").number=30;field(other,"name").str="Other";
                    field(other,"buildings").array.clear();cities.push_back(other);
                }
                J commands;if (!scrp::Json::parse(R"([{"order":"trade_rates","luxury":0,"tax":10}])",commands)) throw std::runtime_error("Invalid completion rates");
                field(scenario,"commands")=commands;
                if (mode=="completion_auto") {
                    J units;if (!scrp::Json::parse(R"([{"id":1,"type":"militia","x":40,"y":30}])",units)) throw std::runtime_error("Invalid completion unit");
                    field(field(scenario,"setup"),"units")=units;
                }
            }
            if (mode=="page" || mode=="last_row") {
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
            if (choices.size()<2 || choices[0]!="settlers" || ((mode=="page" || mode=="last_row") && choices.size()<=17)) throw std::runtime_error("Invalid production UI fixture");
            scrp::Localization selectionLanguage;
            if (!selectionLanguage.load("data/localization.json",&error)) throw std::runtime_error(error);
            firstdawn::ChoiceMenu menu;
            const auto& town=expected.cities().front();const auto amount=expected.cityOutput(town.id).shields;
            const bool split=choices.size()>29;std::vector<std::string> page;
            menu.heading={selectionLanguage.text("production.question",{{"city",town.name}})};
            for (const auto& id:choices) if (!split || rules.unit(id)>=0) {
                page.push_back(id);menu.items.push_back(firstdawn::productionChoiceText(rules,id,town.shields,amount,selectionLanguage));
            }
            if (split) menu.items.push_back("More...");
            menu.layout(80,8,split || menu.items.size()>=20 ? 6 : 8,0,true,[](const auto& line){return scrp::MicroFont::textWidth(line.c_str());});
            const auto selected=(mode=="cancel" || mode=="help_cancel" || mode=="help_mouse") ? "settlers" : mode=="page" && split ? *std::find_if(choices.begin(),choices.end(),[&](const auto& id){return rules.unit(id)<0;}) : mode=="page" ? page[std::min(size_t(menu.visible),page.size()-1)] : mode=="last_row" ? page.back() : choices[1];
            if (mode!="page" && mode!="last_row" && choices[1]!="militia") throw std::runtime_error("Early city unexpectedly offers an advanced unit");
            std::string inputError;
            std::thread input([&]() {
                try {
                for (int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
                if(!SDL_WasInit(SDL_INIT_VIDEO)) throw std::runtime_error("Production UI video initialization timed out");
                const auto eventType=SDL_RegisterEvents(1);
                if(eventType==Uint32(-1)) throw std::runtime_error(SDL_GetError());
                auto barrier=[&]() {
                    SDL_Event event{};event.type=eventType;
                    if(SDL_PushEvent(&event)!=1) throw std::runtime_error("Cannot queue production UI barrier");
                    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
                    while(SDL_HasEvent(eventType)) {
                        if(std::chrono::steady_clock::now()>=deadline) throw std::runtime_error("Production UI event processing timed out");
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                    }
                };
                barrier();
                auto key=[](SDL_Keycode value) {SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=value;e.key.keysym.scancode=SDL_GetScancodeFromKey(value);SDL_PushEvent(&e);};
                auto click=[](int x,int y) {SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;SDL_PushEvent(&e);};
                if (completion) {
                    key(SDLK_SPACE); // End turn directly, or automatically after the last unit waits.
                    // These fixtures have no replay actions. Submit the production
                    // choice after the turn boundary has consumed old confirmations.
                    barrier();
                    key(SDLK_c);key(SDLK_HOME);key(SDLK_DOWN);
                    key(mode=="completion_cancel" ? SDLK_ESCAPE : SDLK_RETURN);
                    key(SDLK_ESCAPE);
                    if (mode=="completion_multiple") {key(SDLK_c);key(SDLK_HOME);key(SDLK_DOWN);key(SDLK_RETURN);key(SDLK_ESCAPE);}
                    key(SDLK_LEFTBRACKET);SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);return;
                }
                if (mode=="city") {key(SDLK_ESCAPE);key(SDLK_c);}
                click(4,140);key(SDLK_b); // Outside clicks and purchase keys stay inside the modal.
                if (mode=="help_mouse") {click(160+menu.x+menu.w-6,80+menu.y+menu.h-3);click(340,260);key(SDLK_b);click(200,280);key(SDLK_ESCAPE);}
                else if (mode=="help_cancel" || mode=="help_confirm") {
                    key(SDLK_HOME);key(SDLK_DOWN);key(SDLK_h);key(SDLK_PAGEDOWN);key(SDLK_END);click(340,260);key(SDLK_b);
                    key(SDLK_RETURN);key(mode=="help_cancel" ? SDLK_ESCAPE : SDLK_RETURN);
                }
                else if (mode=="mouse") click(160+menu.x+8,80+menu.rowY(1));
                else if (mode=="page") {key(SDLK_PAGEDOWN);key(SDLK_RETURN);if (split) key(SDLK_RETURN);}
                else if (mode=="last_row") click(menu.x+8,menu.rowY(int(page.size())-1)); // Last row must not overlap the help hit area.
                else {key(SDLK_HOME);key(SDLK_DOWN);key(mode=="cancel" ? SDLK_ESCAPE : SDLK_RETURN);}
                key(SDLK_ESCAPE);key(SDLK_LEFTBRACKET);SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
                } catch(const std::exception& e) {inputError=e.what();SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);}
            });
            int result=1;try {result=firstdawn::play(options);} catch (const std::exception& e) {error=e.what();}
            input.join();if (result || !inputError.empty()) throw std::runtime_error("Production UI failed: "+mode+" "+(inputError.empty() ? error : inputError));
            const auto saved=read(options.saveDirectory+"/first-city.json");const auto& game=saved.contains("payload") ? saved["payload"] : saved;
            if (completion) {
                firstdawn::Game resultGame(rules,limits);if (!resultGame.restore(game,error)) throw std::runtime_error(error);
                if (resultGame.turn()!=1 || resultGame.units().size()!=size_t(mode=="completion_auto")) throw std::runtime_error("Completion UI advanced an extra turn");
                for (const auto& city:resultGame.cities()) {
                    const bool pending=mode=="completion_cancel";
                    if (!city.buildings.count("barracks") || city.shields || city.production!=(pending ? "barracks" : "militia") || resultGame.needsProductionChoice(city.id)!=pending)
                        throw std::runtime_error("Unexpected completion choice: "+mode);
                }
                continue;
            }
            const auto& city=game["cities"].at(0);uint64_t shields=0,money=0,turn=0;
            if (!scrp::Json::readUInt64(city["shields"],shields) || !scrp::Json::readUInt64(game["money"],money) || !scrp::Json::readUInt64(game["turn"],turn) ||
                city["production"].str!=selected || shields!=7 || money!=1000 || turn!=0)
                throw std::runtime_error("Unexpected production UI result: "+mode);
        }
        scrp::Vfs::unmountAll();std::cout<<"Production UI: catalog facts and 13 input replays passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
