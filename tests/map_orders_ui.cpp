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
void checkSaved(const Game& expected,const std::string& directory,const char* step,const char* unread=nullptr) {
    const auto wanted=encode(expected.snapshot());
    const auto expectedReport=unread ? encode(json(unread)) : std::string{};
    const auto path=std::filesystem::path(directory)/"first-city.json";
    std::error_code fileError;
    auto lastRead=std::filesystem::last_write_time(path,fileError);
    key(SDLK_LEFTBRACKET);
    const auto start=std::chrono::steady_clock::now();
    auto retry=start+600ms;
    while (std::chrono::steady_clock::now()<start+12s) {
        std::this_thread::sleep_for(100ms);
        const auto now=std::chrono::steady_clock::now();
        if (now>=retry) {key(SDLK_LEFTBRACKET);retry=now+1s;}
        // Wait for atomic publication before opening the file. A Windows reader can block replacement.
        const auto written=std::filesystem::last_write_time(path,fileError);
        if (fileError || written==lastRead) continue;
        std::string bytes;
        {std::ifstream file(path);if (file) bytes.assign(std::istreambuf_iterator<char>(file),{});}
        J saved;
        if (scrp::Json::parse(bytes,saved)) {
            lastRead=written;
            auto& payload=saved.contains("payload") ? field(saved,"payload") : saved;
            erase(payload,"fame_id"); // Save metadata is outside the model snapshot.
            const bool reportMatches=!unread || (payload.contains("unread_reports") && encode(payload["unread_reports"])==expectedReport);
            if (unread) erase(payload,"unread_reports");
            if (reportMatches && encode(payload)==wanted) return;
        }
    }
    throw std::runtime_error(std::string("Map orders UI checkpoint failed at ")+step);
}

enum class Mission { Recall, Strike, UnloadKey, UnloadMenu, Escape, Hold, Watch, Embassy, Inspect, Villages, Uprising };
void playMission(const Rules& rules,const Limits& limits,const std::string& resources,Mission mission) {
    const bool landing=mission==Mission::UnloadKey || mission==Mission::UnloadMenu;
    const bool lookout=mission==Mission::Escape || mission==Mission::Hold;
    PlayOptions options;options.base=std::filesystem::current_path().u8string();
    options.resources=resources.empty() ? "build/absent-originals" : resources;
    options.diagnostic=resources.empty();options.civilization="romans";options.competition=3;
    options.scenarioStart=true;options.script=mission==Mission::Uprising ? "tests/scenarios/land_uprising.json" :
        mission==Mission::Villages ? "tests/scenarios/five_villages.json" :
        mission==Mission::Embassy || mission==Mission::Inspect ? "tests/scenarios/foreign_missions.json" :
        mission==Mission::Watch ? "tests/scenarios/sentry_watch.json" : lookout ? "tests/scenarios/coastal_lookout.json" :
        landing ? "tests/scenarios/frontier_patrol.json" : "tests/scenarios/carrier_strike.json";
    options.saveDirectory="build/map-order-input-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    auto expected=start(rules,limits,read(options.script.c_str()),true);
    std::string failure;
    std::thread input([&] {
        try {
            for (int n=0;n<100 && !SDL_WasInit(SDL_INIT_VIDEO);++n) std::this_thread::sleep_for(50ms);
            std::this_thread::sleep_for(250ms);
            checkSaved(expected,options.saveDirectory,"opening");
            auto order=[&](Command cmd){std::string error;if (!expected.apply(cmd,error)) throw std::runtime_error(error);};
            if (mission==Mission::Uprising) {
                key(SDLK_RETURN);advance(expected);
                CHECK(std::any_of(expected.turnEvents().begin(),expected.turnEvents().end(),[](const TurnEvent& e){
                    return e.key=="world.uprising" && e.focus==std::make_pair(40,25);
                }));
                std::this_thread::sleep_for(1100ms);
                constexpr auto report=R"([{"key":"world.uprising","focus":{"x":40,"y":25},"arguments":[["city","Rome"]]}])";
                checkSaved(expected,options.saveDirectory,"uprising near Rome",report);
                key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);
                checkSaved(expected,options.saveDirectory,"saved raiders and leader",report);
            } else if (mission==Mission::Villages) {
                auto dismiss=[](){std::this_thread::sleep_for(250ms);key(SDLK_ESCAPE);};
                key(SDLK_RIGHT);order({Order::Move,1,1,0});dismiss();
                checkSaved(expected,options.saveDirectory,"village awaiting a name");
                key(SDLK_ESCAPE);std::this_thread::sleep_for(150ms);
                key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(300ms);
                SDL_Event text{};text.type=SDL_TEXTINPUT;SDL_strlcpy(text.text.text,"Veii",sizeof(text.text.text));
                CHECK(SDL_PushEvent(&text)==1);key(SDLK_RETURN);order({Order::FoundCity,1,0,0,"Veii"});
                dismiss();dismiss();checkSaved(expected,options.saveDirectory,"restored tribe accepts its city name");
                for (EntityId id=2;id<=5;++id) {
                    key(SDLK_RIGHT);order({Order::Move,id,1,0});dismiss();
                    if (id==4) dismiss(); // The scroll precedes its discovery announcement.
                    checkSaved(expected,options.saveDirectory,"village patrol");
                }
            } else if (mission==Mission::Inspect) {
                key(SDLK_RIGHT);key(SDLK_DOWN);key(SDLK_RETURN);
                key(SDLK_b);key(SDLK_c);key(SDLK_s);key(SDLK_r);key(SDLK_a);
                key(SDLK_ESCAPE);order({Order::Investigate,1,1,0});
                checkSaved(expected,options.saveDirectory,"foreign city inspection");
                key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);
                checkSaved(expected,options.saveDirectory,"return from investigation");
            } else if (mission==Mission::Embassy) {
                key(SDLK_F12);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);
                key(SDLK_DOWN);key(SDLK_RETURN);key(SDLK_RETURN);key(SDLK_ESCAPE);
                const auto preferences=std::filesystem::path(options.saveDirectory)/"preferences.json";
                bool autosaved=false;
                for (int n=0;n<60 && !autosaved;++n) {
                    std::this_thread::sleep_for(50ms);
                    std::ifstream file(preferences);J state;
                    autosaved=file && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),state) && state["autosave"].boolean;
                }
                CHECK(autosaved);
                key(SDLK_RIGHT);key(SDLK_RETURN);order({Order::Embassy,1,1,0});
                key(SDLK_ESCAPE);
                checkSaved(expected,options.saveDirectory,"embassy and dossier");
                click(132,4);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);key(SDLK_2);key(SDLK_ESCAPE);key(SDLK_ESCAPE);
                key(SDLK_RIGHT);order({Order::Trade,2,1,0});key(SDLK_RETURN);
                checkSaved(expected,options.saveDirectory,"caravan delivery");
            } else if (mission==Mission::Watch) {
                key(SDLK_RIGHT);order({Order::Move,1,1,0});checkSaved(expected,options.saveDirectory,"outer watch");
                CHECK(expected.unit(6)->activity==Activity::Active && expected.unit(5)->activity==Activity::Sentry);
                key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);
                key(SDLK_RIGHT);order({Order::Move,1,1,0});checkSaved(expected,options.saveDirectory,"close watch");
                CHECK(expected.unit(5)->activity==Activity::Active && expected.unit(8)->activity==Activity::Sentry);
                key(SDLK_RETURN);advance(expected);checkSaved(expected,options.saveDirectory,"Roman transport on watch");
                CHECK(expected.unit(2)->activity==Activity::Active && expected.unit(3)->activity==Activity::Sentry);
                if (expected.researchTarget().empty() && expected.research()>0) {
                    const auto offers=expected.researchChoices();CHECK(!offers.empty());
                    key(SDLK_RETURN);order({Order::Research,0,0,0,rules.technologies[offers.front()].id});
                    checkSaved(expected,options.saveDirectory,"Ostia research choice");
                }
                key(SDLK_TAB);key(SDLK_UP);order({Order::Move,2,0,-1});checkSaved(expected,options.saveDirectory,"settlers in Ostia");
            } else if (lookout) {
                key(SDLK_UP);order({Order::Move,1,0,-1});checkSaved(expected,options.saveDirectory,"submarine sighting");
                key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);
                if (mission==Mission::Escape) for (int step=0;step<3;++step) {
                    key(SDLK_RIGHT);order({Order::Move,1,1,0});checkSaved(expected,options.saveDirectory,"eastern passage");
                }
                key(SDLK_RETURN);advance(expected);
                constexpr auto loss=R"([{"key":"world.stack_destroyed","focus":{"x":32,"y":22},"arguments":[["item","transport"],["count","2"]]}])";
                checkSaved(expected,options.saveDirectory,"fleet response",mission==Mission::Hold ? loss : nullptr);
                if (mission==Mission::Hold) {
                    key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);
                    checkSaved(expected,options.saveDirectory,"restored transport and passenger loss",loss);
                }
                CHECK(mission==Mission::Escape ? expected.unit(2) && expected.unit(5)->followingReport : !expected.unit(1) && !expected.unit(2));
                if (mission==Mission::Escape) {
                    key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);
                    if (expected.researchTarget().empty() && expected.research()>0) {
                        const auto offers=expected.researchChoices();CHECK(!offers.empty());
                        key(SDLK_RETURN);order({Order::Research,0,0,0,rules.technologies[offers.front()].id});
                        checkSaved(expected,options.saveDirectory,"coastal research choice");
                    }
                    key(SDLK_RETURN);advance(expected);checkSaved(expected,options.saveDirectory,"cruiser at last sighting");
                    CHECK(expected.unit(5)->x==32 && expected.unit(5)->y==22 && expected.unit(2)->transport==1);
                }
            } else if (landing) {
                key(SDLK_g);
                for (int step=0;step<3;++step) key(SDLK_KP_9);
                key(SDLK_UP);key(SDLK_RETURN);order({Order::GoTo,1,31,16});advance(expected);
                checkSaved(expected,options.saveDirectory,"patrol crossing");
                key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);
                if (mission==Mission::UnloadKey) key(SDLK_u);
                else {click(68,4);for (int row=0;row<4;++row) key(SDLK_DOWN);key(SDLK_RETURN);}
                order({Order::Unload,1});checkSaved(expected,options.saveDirectory,"passenger ready");
                key(SDLK_RIGHT);order({Order::Move,2,1,0});
                checkSaved(expected,options.saveDirectory,"settler ashore");
                if (mission==Mission::UnloadKey) {
                    key(SDLK_RETURN);advance(expected);
                    checkSaved(expected,options.saveDirectory,"settler ready to found");
                    key(SDLK_TAB);key(SDLK_b);key(SDLK_RETURN);
                    order({Order::FoundCity,2,0,0,expected.suggestedCityName()});
                    key(SDLK_ESCAPE);key(SDLK_ESCAPE);
                    checkSaved(expected,options.saveDirectory,"coastal city founded");
                }
            } else if (mission==Mission::Strike) {
                // The carrier and bomber share the focus tile. Both can be selected in a single visit.
                click(360,192);key(SDLK_DOWN);key(SDLK_SPACE);order({Order::Activate,2});
                key(SDLK_UP);key(SDLK_RETURN);order({Order::Activate,1});
                click(40,100);
                click(68,4);for (int row=0;row<3;++row) key(SDLK_DOWN);key(SDLK_RETURN); // GoTo on a hostile square orders a sortie.
                for (int i=0;i<5;++i) key(SDLK_RIGHT);
                key(SDLK_RETURN);order({Order::AirStrike,1,25,20});
                checkSaved(expected,options.saveDirectory,"bomber waiting after attack");
                key(SDLK_RIGHTBRACKET);std::this_thread::sleep_for(250ms);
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
    const bool landing=argc>1 && std::string(argv[1])=="--landing";
    const bool lookout=argc>1 && std::string(argv[1])=="--lookout";
    const bool watch=argc>1 && std::string(argv[1])=="--watch";
    const bool embassy=argc>1 && std::string(argv[1])=="--embassy";
    const bool villages=argc>1 && std::string(argv[1])=="--villages";
    const bool raids=argc>1 && std::string(argv[1])=="--raids";
    const int resourceArg=landing || lookout || watch || embassy || villages || raids ? 2 : 1;
    const std::string resources=argc>resourceArg ? argv[resourceArg] : "";
    if (!resources.empty()) CHECK(scrp::Vfs::mountDir(resources));
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    if (watch) {playMission(rules,limits,resources,Mission::Watch);return 0;}
    if (embassy) {
        playMission(rules,limits,resources,Mission::Embassy);
        playMission(rules,limits,resources,Mission::Inspect);
        return 0;
    }
    if (villages) {playMission(rules,limits,resources,Mission::Villages);return 0;}
    if (raids) {playMission(rules,limits,resources,Mission::Uprising);return 0;}
    playMission(rules,limits,resources,lookout ? Mission::Escape : landing ? Mission::UnloadKey : Mission::Recall);
    playMission(rules,limits,resources,lookout ? Mission::Hold : landing ? Mission::UnloadMenu : Mission::Strike);
    std::cout<<"Map orders, keyboard and saved game passed\n";return 0;
} catch (const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
