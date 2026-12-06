#define SDL_MAIN_HANDLED
#include "game/Game.h"
#include "game/Play.h"
#include "SyntheticDosSave.h"
#include "scrp/Gfx.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <thread>

using namespace firstdawn;
using J=scrp::JsonValue;
namespace fs=std::filesystem;
namespace {
template<class Test> void waitFor(Test test,const std::string& stage) {
    const auto end=SDL_GetTicks64()+12000;
    while (!test()) {if (SDL_GetTicks64()>end) throw std::runtime_error("Timeout: "+stage);SDL_Delay(10);}
}
J payload(const fs::path& path) {
    std::ifstream file(path);J data;
    if (file) scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),data);
    return data.contains("payload") ? data["payload"] : data;
}
template<class Input> void drive(PlayOptions options,const Input& action) {
    std::exception_ptr failure;
    std::thread input([&](){
        try {
            waitFor([](){return SDL_WasInit(SDL_INIT_VIDEO) && SDL_GetWindowFromID(1);},"startup window");
            const Uint32 fence=SDL_RegisterEvents(1);
            auto key=[&](SDL_Keycode code,SDL_Keymod modifiers=KMOD_NONE) {
                SDL_Event events[2]{};events[0].type=SDL_KEYDOWN;events[0].key.keysym.sym=code;
                events[0].key.keysym.mod=modifiers;
                events[0].key.keysym.scancode=SDL_GetScancodeFromKey(code);events[1].type=fence;
                if (SDL_PeepEvents(events,2,SDL_ADDEVENT,0,0)!=2) throw std::runtime_error("Cannot queue startup input");
                waitFor([&](){return !SDL_HasEvent(fence);},"startup input");
            };
            action(key);
        } catch (...) {failure=std::current_exception();}
        SDL_Event done{};done.type=SDL_QUIT;SDL_PushEvent(&done);
    });
    try {if (play(options)) throw std::runtime_error("Startup session failed");}
    catch (...) {input.join();throw;}
    input.join();if (failure) std::rethrow_exception(failure);
}
void captureFileScreens(PlayOptions opt,const fs::path& dir) {
    const std::vector<std::string> names={"load-drive","load-error","load-slots","save-drive","save-slots","save-receipt",
        "save-drive-second","save-slots-second","save-receipt-second","absent-slots","absent-error","absent-receipt"};
    std::atomic<int> requested{-1};
    opt.onFrame=[&](scrp::Gfx& gfx) {
        const int index=requested.load();
        if (index<0) return;
        std::string error;
        if (!gfx.captureBmp((dir/(names.at(size_t(index))+".bmp")).u8string(),&error)) throw std::runtime_error(error);
        requested.store(-1);
    };
    drive(opt,[&](auto key) {
        auto frame=[&](int n) {
            requested.store(n);
            waitFor([&](){return requested.load()<0;},names[size_t(n)]);
        };
        key(SDLK_l);frame(0);key(SDLK_a);key(SDLK_RETURN);frame(1);
        key(SDLK_RETURN);key(SDLK_l);key(SDLK_c);key(SDLK_RETURN);frame(2);
        for (int n=0;n<3;++n) key(SDLK_DOWN);
        key(SDLK_RETURN);
        auto saveMenu=[&](){key(SDLK_s,KMOD_SHIFT);};
        auto cancelTwice=[&](){for (int i=0;i<2;++i) {saveMenu();key(SDLK_ESCAPE);}};
        for (int first:{3,6}) {
            if (first==6) cancelTwice();
            saveMenu();frame(first);key(SDLK_RETURN);frame(first+1);key(SDLK_RETURN);frame(first+2);key(SDLK_RETURN);
        }
        cancelTwice();saveMenu();key(SDLK_d);key(SDLK_RETURN);frame(9);key(SDLK_RETURN);frame(10);key(SDLK_RETURN);frame(11);
        uint64_t turn=0;
        if (!scrp::Json::readUInt64(payload(fs::path(opt.saveDirectory)/"manual-3.json")["turn"],turn) || turn!=432)
            throw std::runtime_error("Expected the original 1882 save in the fourth manual slot");
    });
}
}
int main(int argc,char** argv) {
    try {
        SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        if (!scrp::Vfs::mountDir("assets")) throw std::runtime_error("Cannot mount test data");
        PlayOptions opt;opt.diagnostic=true;opt.base=fs::current_path().u8string();opt.resources="unavailable-originals";
        const auto base=fs::path("build")/("firstdawn-ui-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        opt.saveDirectory=(base/"setup").u8string();opt.setupScreen="main";opt.seed=123;
        if (argc==3) {
            opt.diagnostic=false;opt.resources=argv[1];
            if (!scrp::Vfs::mountDir(opt.resources)) throw std::runtime_error("Cannot mount DOS fixtures");
            fs::create_directories(argv[2]);captureFileScreens(opt,argv[2]);fs::remove_all(base);
            std::cout<<"DOS file screens captured\n";return 0;
        }
        drive(opt,[&](auto key){
            key(SDLK_c);key(SDLK_TAB);key(SDLK_DOWN);key(SDLK_RETURN);
            key(SDLK_UP);key(SDLK_RETURN);key(SDLK_DOWN);key(SDLK_RETURN);key(SDLK_RETURN);key(SDLK_RETURN);
            key(SDLK_ESCAPE); // Difficulty cancel selects Chieftain.
            key(SDLK_ESCAPE);key(SDLK_DOWN);key(SDLK_RETURN); // Competition stays open after Escape.
            key(SDLK_ESCAPE);key(SDLK_RETURN);key(SDLK_RETURN); // Random tribe, its name and its leader.
            key(SDLK_RETURN);key(SDLK_RETURN);key(SDLK_LEFTBRACKET); // Welcome and Chieftain's first-turn guide.
            waitFor([&](){const auto setup=payload(base/"setup"/"first-city.json")["setup"];const auto& world=setup["world"];
                return setup["difficulty"].asInt(-1)==0 && setup["competition"].asInt()==6 &&
                    world["width"].asInt()==120 && world["land_mass"].asInt(-1)==0 && world["temperature"].asInt()==2 &&
                    !setup["tribe"].asString().empty();},"customized game save");
        });
        opt.setupScreen.clear();opt.saveDirectory=(base/"research").u8string();
        opt.script="tests/scenarios/first_research.json";
        const auto saved=base/"research"/"first-city.json";
        drive(opt,[&](auto key){
            key(SDLK_LEFTBRACKET);waitFor([&](){return payload(saved).contains("knowledge");},"pending research save");
            const auto before=payload(saved);Rules r;Limits limits;std::string error;
            if (!r.load(error) || !limits.load(error)) throw std::runtime_error(error);
            Game model(r,limits);if (!model.restore(before,error)) throw std::runtime_error(error);
            const auto offered=model.researchChoices();
            if (!model.researchPhasePaused() || !model.needsResearchChoice() || offered.size()<2) throw std::runtime_error("Missing research decision");
            key(SDLK_DOWN);key(SDLK_F1);key(SDLK_ESCAPE);key(SDLK_RETURN);key(SDLK_F6);key(SDLK_ESCAPE);key(SDLK_LEFTBRACKET);
            waitFor([&](){return payload(saved)["knowledge"]["target"].str==r.technologies[offered[1]].id;},"Civilopedia returns to the selected row");
            if (!model.save(scrp::SaveStore(opt.saveDirectory),"first-city.json",error)) throw std::runtime_error(error);
            key(SDLK_RIGHTBRACKET);key(SDLK_DOWN);key(SDLK_ESCAPE);key(SDLK_LEFTBRACKET);
            waitFor([&](){return payload(saved)["knowledge"]["target"].str==r.technologies[offered[0]].id;},"mandatory Escape after load");
        });
        // The title menu offers all ten slots even with a single manual save.
        opt.script.clear();opt.setupScreen="main";
        fs::rename(saved,base/"research"/"manual-2.json");
        drive(opt,[&](auto key){
            key(SDLK_l);key(SDLK_RETURN);key(SDLK_RETURN); // Empty slot zero returns to the title.
            key(SDLK_l);key(SDLK_RETURN);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);key(SDLK_LEFTBRACKET);
            waitFor([&](){return payload(saved)["cities"].size()==2;},"load manual slot two from the title");
        });
        // A mounted DOS slot and a local save can occupy the same row. Escape must
        // return to that row, and choosing either source must preserve the other.
        const auto dos=base/"dos";fs::create_directories(dos);
        auto writeBytes=[&](const char* name,const std::vector<uint8_t>& bytes) {
            std::ofstream out(dos/name,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
            if (!out) throw std::runtime_error("Could not write DOS fixture");
        };
        writeBytes("CIVIL2.SVE",test::dos::state());writeBytes("CIVIL2.MAP",test::dos::mapPage(true));
        writeBytes("CIVIL4.SVE",test::dos::state());writeBytes("CIVIL4.MAP",test::dos::mapPage(true));
        if (!scrp::Vfs::mountDir(dos.u8string())) throw std::runtime_error("Could not mount DOS fixture");
        drive(opt,[&](auto key){
            key(SDLK_l);key(SDLK_RETURN);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);key(SDLK_ESCAPE);
            key(SDLK_RETURN);key(SDLK_DOWN);key(SDLK_RETURN);key(SDLK_LEFTBRACKET);
            waitFor([&](){return payload(saved)["setup"]["leader"].str=="Tester";},"choose DOS source and save locally");
        });
        drive(opt,[&](auto key){
            key(SDLK_l);key(SDLK_RETURN);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);key(SDLK_RETURN);key(SDLK_LEFTBRACKET);
            waitFor([&](){return payload(saved)["cities"].size()==2;},"choose FirstDawn source in the same slot");
        });
        drive(opt,[&](auto key){
            key(SDLK_l);key(SDLK_b);key(SDLK_RETURN);key(SDLK_RETURN);
            key(SDLK_l);key(SDLK_f);key(SDLK_ESCAPE);
            key(SDLK_l);key(SDLK_RETURN);for (int i=0;i<4;++i) key(SDLK_DOWN);
            key(SDLK_RETURN);key(SDLK_s,KMOD_SHIFT);key(SDLK_RETURN);key(SDLK_RETURN);
            const auto manual=base/"research"/"manual-3.json";
            waitFor([&](){return payload(manual)["setup"]["leader"].str=="Tester";},"save after a DOS autosave uses the fourth manual slot");
            key(SDLK_RETURN);key(SDLK_LEFTBRACKET);
            waitFor([&](){return payload(saved)["setup"]["leader"].str=="Tester";},"dismiss the write receipt and return to the game");
            key(SDLK_s,KMOD_SHIFT);key(SDLK_d);key(SDLK_RETURN);key(SDLK_UP);key(SDLK_RETURN);
            key(SDLK_RETURN);key(SDLK_RETURN);
            if (payload(base/"research"/"manual-2.json")["cities"].size()!=2)
                throw std::runtime_error("An unavailable DOS drive overwrote a local slot");
        });
        fs::remove_all(base);std::cout<<"Startup and first research SDL input passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
