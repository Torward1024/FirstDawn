#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "scrp/Vfs.h"
#include "scrp/Gfx.h"
#include "scrp/Json.h"
#include <condition_variable>
#include <mutex>
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <memory>
#include <set>
#include <stdexcept>

namespace fs=std::filesystem;
using namespace std::chrono_literals;
namespace {
void compareFrame(SDL_Surface& frame,const scrp::JsonValue& expected,const std::string& tag) {
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> rgb(
        SDL_ConvertSurfaceFormat(&frame,SDL_PIXELFORMAT_RGB24,0),SDL_FreeSurface);
    if (!rgb) throw std::runtime_error(SDL_GetError());
    const int w=std::min(frame.w,frame.h*320/200),h=w*200/320;
    const int left=(frame.w-w)/2,top=(frame.h-h)/2;
    uint32_t hash=2166136261u;
    for (const auto& box:expected["rectangles"].array)
        for (int y=box.at(1).asInt();y<box.at(3).asInt();++y) {
            const auto* row=static_cast<Uint8*>(rgb->pixels)+(top+(2*y+1)*h/400)*rgb->pitch;
            for (int x=box.at(0).asInt();x<box.at(2).asInt();++x) {
                const auto* p=row+3*(left+(2*x+1)*w/640);
                for (int k=0;k<3;++k) hash=(hash^p[k])*16777619u;
            }
        }
    uint64_t wanted=0;
    if (!scrp::Json::readUInt64(expected["rgb_fnv1a"],wanted) || hash!=wanted)
        throw std::runtime_error("DOS pixel comparison failed for "+tag);
}
void deliver(SDL_Event input) {
    static const Uint32 fence=SDL_RegisterEvents(1);
    SDL_Event events[2]{input,{}};
    events[1].type=fence;
    if (fence==Uint32(-1) || SDL_PeepEvents(events,2,SDL_ADDEVENT,0,0)!=2)
        throw std::runtime_error("Cannot submit report input");
    const auto timeout=std::chrono::steady_clock::now()+10s;
    while (SDL_HasEvent(fence)) {
        if (std::chrono::steady_clock::now()>=timeout) throw std::runtime_error("Report input timed out");
        std::this_thread::sleep_for(5ms);
    }
}
void key(SDL_Keycode sym,SDL_Keymod mod=KMOD_NONE) {
    SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=sym;e.key.keysym.scancode=SDL_GetScancodeFromKey(sym);e.key.keysym.mod=mod;deliver(e);
}
void type(const char* text) {
    SDL_Event e{};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,text,sizeof(e.text.text));deliver(e);
}
void click(int x,int y) {
    SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;deliver(e);
}
}
int dosAdvisorPages(const char* resources,const char* saves,const fs::path& directory) {
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if (!scrp::Vfs::mountDir("assets") || !scrp::Vfs::mountDir(resources) || !scrp::Vfs::mountDir(saves))
        throw std::runtime_error("Cannot mount DOS advisor resources or test checkpoint");
    fs::create_directories(directory);
    firstdawn::PlayOptions opt;opt.base=fs::current_path().u8string();opt.resources=resources;
    opt.dosSlot=0;opt.saveDirectory=directory.u8string();
    struct Frame {std::string name;SDL_Keycode key;};
    auto report=[&](const char* name,std::vector<Frame> pages) {
        size_t frame=0;std::string error;opt.report=name;
        const auto fence=SDL_RegisterEvents(1);
        if (fence==Uint32(-1)) throw std::runtime_error(SDL_GetError());
        opt.onFrame=[&](scrp::Gfx& gfx) {
            if (frame==pages.size() || SDL_HasEvent(fence)) return;
            const auto& page=pages[frame++];
            if (!gfx.captureBmp((directory/(page.name+".bmp")).u8string(),&error)) throw std::runtime_error(error);
            SDL_Event event{};
            if (page.key==SDLK_UNKNOWN) event.type=SDL_QUIT;
            else {
                event.type=SDL_KEYDOWN;event.key.keysym.sym=page.key;
                event.key.keysym.scancode=SDL_GetScancodeFromKey(page.key);
            }
            if (SDL_PushEvent(&event)!=1) throw std::runtime_error(SDL_GetError());
            if (page.key!=SDLK_UNKNOWN) {
                SDL_Event marker{};marker.type=fence;
                if (SDL_PushEvent(&marker)!=1) throw std::runtime_error(SDL_GetError());
            }
        };
        if (firstdawn::play(opt)!=0 || frame!=pages.size()) throw std::runtime_error(std::string("Incomplete DOS report replay: ")+name);
    };
    report("intelligence",{{"overview",SDLK_2},{"babylon",SDLK_RETURN},{"return",SDLK_3},{"germany",SDLK_UNKNOWN}});
    for (const auto* name:{"city_status","attitude","trade"})
        report(name,{{name,SDLK_SPACE},{std::string(name)+"-2",SDLK_UNKNOWN}});
    report("wonders",{{"wonders",SDLK_SPACE},{"wonders-2",SDLK_SPACE},{"wonders-3",SDLK_UNKNOWN}});
    return 0;
}
int informationUI(bool licensed,bool keyboard) {
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    scrp::Vfs::mountDir(".");scrp::Vfs::mountDir("assets");if (licensed) scrp::Vfs::mountDir("Source_Resources");
    const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto dir=fs::path("build")/(licensed ? "information-native" : "information-ui-"+run);
    const auto saves=licensed ? dir/("session-"+run) : dir;
    fs::create_directories(saves);
    scrp::JsonValue fixture;
    if (licensed) {
        std::ifstream file("tests/fixtures/information_reports.json");
        if (!scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),fixture) || !fixture["frames"].isObject())
            throw std::runtime_error("Missing DOS report comparisons");
    }
    auto framePath=[&](const std::string& tag){return (dir/((licensed ? tag : "screen")+".bmp")).u8string();};
    const auto scene=dir/"position.json";
    std::ofstream(scene)<<R"({"setup":{"turn":10,"year":-3500,"default_terrain":"grassland","explored":true,
      "units":[{"id":1,"type":"phalanx","x":4,"y":8}],
      "cities":[{"id":10,"name":"Rome","production":"militia","x":4,"y":8,"population":3,"buildings":["palace","pyramids"]}]},"commands":[]})";
    firstdawn::PlayOptions o;o.base=fs::current_path().u8string();o.diagnostic=!licensed;o.resources=licensed ? "Source_Resources" : "unavailable-originals";
    o.keyboardOnly=keyboard;o.saveDirectory=saves.u8string();o.script=scene.u8string();o.scenarioStart=true;o.civilization="romans";o.difficulty=0;
    std::mutex frameMutex;
    std::condition_variable frameReady;
    std::string requested="initial",completed,frameError;
    o.onFrame=[&](scrp::Gfx& gfx) {
        std::lock_guard<std::mutex> lock(frameMutex);
        if (requested.empty()) return;
        if (!gfx.captureBmp(framePath(requested),&frameError) && frameError.empty()) frameError="Cannot capture report frame";
        completed=std::move(requested);requested.clear();frameReady.notify_one();
    };
    std::string failure;
    std::thread input([&](){
        try {
            auto waitForFrame=[&](const std::string& tag,bool request) {
                std::unique_lock<std::mutex> lock(frameMutex);
                if (request) requested=tag;
                if (!frameReady.wait_for(lock,10s,[&](){return completed==tag;}))
                    throw std::runtime_error("Missing rendered report: "+tag);
                if (!frameError.empty()) throw std::runtime_error(frameError);
            };
            waitForFrame("initial",false);
            auto snap=[&](const char* tag) {
                waitForFrame(tag,true);
                std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> bmp(
                    SDL_LoadBMP(framePath(tag).c_str()),SDL_FreeSurface);
                if (!bmp) throw std::runtime_error(std::string("Missing frame: ")+tag);
                if (licensed && fixture["frames"].contains(tag)) compareFrame(*bmp,fixture["frames"][tag],tag);
                uint32_t h=2166136261u;
                for (int y=bmp->h/6;y<bmp->h*5/6;++y) {
                    const auto* p=static_cast<uint8_t*>(bmp->pixels)+y*bmp->pitch;
                    for (int x=0;x<bmp->w*bmp->format->BytesPerPixel;++x) h=(h^p[x])*16777619u;
                }
                return h;
            };
            if (keyboard) {
                key(SDLK_TAB);
                const auto focus=snap("keyboard-focus");
                key(SDLK_RIGHT);snap("keyboard-east");key(SDLK_LEFT);
                key(SDLK_RETURN);
                if (snap("keyboard-city")==focus) throw std::runtime_error("Enter did not inspect the city under the cursor");
                key(SDLK_ESCAPE);key(SDLK_TAB);
                key(SDLK_t);snap("bare-terrain");key(SDLK_RETURN);
                key(SDLK_v,KMOD_ALT);snap("sound-off");key(SDLK_RETURN);
                key(SDLK_r,KMOD_ALT);snap("leaders");key(SDLK_RETURN);
                key(SDLK_LEFTBRACKET);
                for (int i=0;i<60 && !fs::exists(saves/"first-city.json");++i) std::this_thread::sleep_for(25ms);
                auto read=[&](const char* name){
                    scrp::JsonValue result;std::ifstream file(saves/name);
                    if (!scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),result))
                        throw std::runtime_error(std::string("Missing keyboard replay file ")+name);
                    return result;
                };
                const auto saved=read("first-city.json");
                if (saved["units"].at(0)["x"].asInt()!=4 || saved["units"].at(0)["y"].asInt()!=8 ||
                    saved["leader_traits"].size()!=14 || read("preferences.json")["sound"].boolean)
                    throw std::runtime_error("Keyboard cursor, leaders or sound shortcut changed the wrong state");
                SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);return;
            }
            const char* names[]={"cities","military","intelligence","attitude","trade","science","wonders","top","score","map"};
            std::set<uint32_t> frames;uint32_t military=0;
            for (int i=0;i<10;++i) {
                key(SDL_Keycode(SDLK_F1+i));const auto h=snap(names[i]);
                if (i==1) military=h;
                if (!frames.insert(h).second) throw std::runtime_error(std::string("Repeated report: ")+names[i]);
                key(SDLK_RETURN);
                if (i==1) {if (!frames.insert(snap("losses")).second) throw std::runtime_error("Military losses did not open");key(SDLK_RETURN);}
                std::this_thread::sleep_for(80ms);
            }
            key(SDLK_w,KMOD_ALT);for (int i=0;i<4;++i) key(SDLK_DOWN);key(SDLK_RETURN);
            if (!frames.insert(snap("demographics")).second) throw std::runtime_error("Demographics did not open");
            key(SDLK_RETURN);std::this_thread::sleep_for(80ms);
            key(SDLK_a,KMOD_ALT);key(SDLK_RETURN);
            const auto menuCity=snap("advisor-menu-city");key(SDLK_RETURN);std::this_thread::sleep_for(40ms);key(SDLK_F1);
            if (snap("shortcut-city")!=menuCity) throw std::runtime_error("Advisor menu and F1 differ");
            key(SDLK_RETURN);std::this_thread::sleep_for(80ms);
            key(SDLK_c,KMOD_ALT);key(SDLK_RETURN);const auto page=snap("index-1");
            key(SDLK_m);const auto second=snap("index-2");key(SDLK_m);const auto third=snap("index-3");
            if (page==second || second==third || page==third) throw std::runtime_error("Complete index did not page");
            key(SDLK_m);if (snap("index-wrapped")!=page) throw std::runtime_error("Complete index did not wrap");
            key(SDLK_RIGHT);key(SDLK_RETURN);if (snap("article")==page) throw std::runtime_error("Civilopedia item did not open");
            key(SDLK_ESCAPE);key(SDLK_ESCAPE);
            click(130,4);key(SDLK_DOWN);key(SDLK_RETURN);
            if (snap("mouse-military")!=military) throw std::runtime_error("Mouse and F2 military reports differ");
            key(SDLK_RETURN);key(SDLK_RETURN);
            key(SDLK_g,KMOD_ALT);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);
            const auto find=snap("find");type("rOm");key(SDLK_RETURN);
            const auto found=snap("known-city");if (found==find) throw std::runtime_error("Find City did not return to the map");
            key(SDLK_SLASH);type("Absent");key(SDLK_RETURN);
            if (snap("unknown-city")==found) throw std::runtime_error("Missing unknown city notice");
            key(SDLK_RETURN);
            key(SDLK_g,KMOD_ALT);key(SDLK_UP);key(SDLK_UP);key(SDLK_RETURN);key(SDLK_RETURN); // Keep Playing.
            std::this_thread::sleep_for(80ms);key(SDLK_LEFTBRACKET);
            for (int i=0;i<50 && !fs::exists(saves/"first-city.json");++i) std::this_thread::sleep_for(25ms);
            if (!fs::exists(saves/"first-city.json")) throw std::runtime_error("Cancelling Quit did not return to the map");
            if (licensed) {
                key(SDLK_h,KMOD_ALT);const auto a=snap("help1");key(SDLK_RETURN);const auto b=snap("help2");
                if (a==b) throw std::runtime_error("Command help did not advance");
                key(SDLK_RETURN);
            }
        } catch (const std::exception& e) {failure=e.what();}
        SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
    });
    int status=1;
    try {status=firstdawn::play(o);} catch (...) {input.join();throw;}
    input.join();if (!failure.empty()) throw std::runtime_error(failure);return status;
}
