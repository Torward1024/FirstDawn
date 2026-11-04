#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "game/MeetingArt.h"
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
J read(const std::string& path){std::ifstream f(path);J j;if(!f || !scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j))throw std::runtime_error("Cannot read peace UI fixture");return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
void write(const std::filesystem::path& path,const J& j){std::filesystem::create_directories(path.parent_path());std::string s;if(!scrp::Json::stringify(j,s))throw std::runtime_error("Invalid peace UI fixture");std::ofstream f(path);f<<s;}
void paletteIsolation(const std::string& run) {
    const auto dir=std::filesystem::path("build")/("meeting-art-"+run);std::filesystem::create_directories(dir);
    auto bytes=[&](const char* name,const std::vector<uint8_t>& data){std::ofstream f(dir/name,std::ios::binary);f.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));};
    auto le16=[](std::vector<uint8_t>& data,unsigned value){data.push_back(uint8_t(value));data.push_back(uint8_t(value>>8));};
    // Explicit literal/RLE codes; no decoder or image encoder is used as an oracle.
    std::vector<unsigned> codes{1};for(unsigned left=63999;left;) {const auto count=std::min(255u,left+1);codes.push_back(0x90);codes.push_back(count);left-=count-1;}
    std::vector<uint8_t> payload;le16(payload,320);le16(payload,200);payload.push_back(11);
    uint32_t bits=0;int available=0,width=9,count=0,threshold=256;
    for(const auto code:codes){bits|=code<<available;available+=width;while(available>=8){payload.push_back(uint8_t(bits));bits>>=8;available-=8;}if(++count==threshold){count=0;threshold*=2;if(++width>11){width=9;threshold=256;}}}
    if(available)payload.push_back(uint8_t(bits));
    std::vector<uint8_t> pic{'X','0'};le16(pic,unsigned(payload.size()));pic.insert(pic.end(),payload.begin(),payload.end());
    const std::vector<uint8_t> blue{'M','0',5,0,1,1,0,0,63},red{'M','0',5,0,1,1,63,0,0};
    pic.insert(pic.end(),blue.begin(),blue.end());bytes("BG.PIC",pic);bytes("LEADER.PIC",pic);bytes("LEADER.PAL",red);bytes("SP257.PAL",blue);
    scrp::Vfs::unmountAll();scrp::Vfs::mountDir("assets");scrp::Vfs::mountDir(dir.string());
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("palette",0,0,320,200,SDL_WINDOW_HIDDEN);auto* renderer=window ? SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE) : nullptr;
    if(!renderer)throw std::runtime_error(SDL_GetError());
    {
        scrp::Gfx gfx;gfx.configure(read("assets/data/game.json")["gfx"]);if(!gfx.init(renderer,320,200) || !gfx.assets().loadRegistry())throw std::runtime_error("Cannot initialize palette fixture");
        firstdawn::MeetingVisual v;v.backgroundAtlas="meeting_background";v.leaderAtlas="meeting_leader";v.portraits["test"]="LEADER.PIC";v.backgrounds["test"]={"BG.PIC","BG.PIC"};
        firstdawn::MeetingArt art;std::string error;gfx.beginFrame();if(!art.draw(gfx,v,"test","test",false,0,0,error))throw std::runtime_error(error);
        std::vector<uint32_t> pixels(320*200);if(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_RGBA32,pixels.data(),320*4))throw std::runtime_error(SDL_GetError());
        auto* format=SDL_AllocFormat(SDL_PIXELFORMAT_RGBA32);Uint8 r,g,b,a;
        SDL_GetRGBA(pixels[0],format,&r,&g,&b,&a);if(r!=0 || b!=255)throw std::runtime_error("Leader palette changed the background");
        SDL_GetRGBA(pixels[90],format,&r,&g,&b,&a);if(r!=255 || b!=0)throw std::runtime_error("Leader palette was not applied");
        SDL_FreeFormat(format);gfx.shutdown();
    }
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();scrp::Vfs::unmountAll();
}
int main(){try{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    paletteIsolation(run);
    for(const std::string mode:{"accept","signed","reject","senate","tribute","paid"}) {
        firstdawn::PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources="unavailable-originals";options.diagnostic=true;options.saveDirectory="build/peace-ui-"+run+"-"+mode;
        options.script=options.saveDirectory+"/scenario.json";
        const bool tribute=mode=="tribute" || mode=="paid";options.difficulty=tribute ? 4 : 0;
        auto script=read(tribute ? "tests/scenarios/peace_tribute.json" : "tests/scenarios/diplomacy.json");field(script,"commands").array.clear();
        field(script,"commands").array.push_back([](){J j;scrp::Json::parse(R"({"order":"move","unit":1,"dx":1,"dy":0})",j);return j;}());
        if(mode=="senate") {J government;scrp::Json::parse("\"republic\"",government);field(script,"setup").object.emplace_back("government",government);}
        write(options.script,script);auto config=read("assets/data/game.json");
        field(field(config,"turn_flow"),"confirm_end_of_turn").boolean=false;
        const auto mod=std::filesystem::path(options.saveDirectory)/"mod";write(mod/"data"/"game.json",config);
        firstdawn::Rules rules;firstdawn::Limits limits;std::string error;
        scrp::Vfs::unmountAll();scrp::Vfs::mountDir("assets");if(!rules.load(error)||!limits.load(error))throw std::runtime_error(error);
        firstdawn::Game expected(rules,limits);expected.newGame(1,{},options.difficulty);if(!expected.scenario(script,error))throw std::runtime_error(error);
        auto answer=[&](firstdawn::Order order,const char* action){if(!expected.apply({order,0,3,0,action},error))throw std::runtime_error(error);};
        answer(firstdawn::Order::Audience,"receive");
        answer(firstdawn::Order::Peace,(mode=="reject" || mode=="senate") ? "reject" : "accept");
        if(mode=="tribute") answer(firstdawn::Order::Peace,"accept");
        if(mode=="accept" || mode=="senate" || mode=="tribute") answer(firstdawn::Order::Audience,"leave");
        if(!scrp::Vfs::mountDir(mod.string()))throw std::runtime_error("Cannot mount action UI configuration");
        bool inputReady=true;
        std::thread input([&](){
            for(int i=0;i<100 && !SDL_WasInit(SDL_INIT_VIDEO);++i)std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            auto key=[](SDL_Keycode k){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=k;e.key.keysym.scancode=SDL_GetScancodeFromKey(k);SDL_PushEvent(&e);};
            auto pause=[](int ms=120){std::this_thread::sleep_for(std::chrono::milliseconds(ms));};
            auto loaded=[&]() {
                const auto save=std::filesystem::path(options.saveDirectory)/"first-city.json";
                auto stamp=[&]() {std::error_code ec;auto t=std::filesystem::last_write_time(save,ec);return ec ? std::filesystem::file_time_type::min() : t;};
                const auto before=stamp();key(SDLK_F9);
                for(int i=0;i<100;++i) {key(SDLK_F5);pause(50);if(stamp()!=before)return;}
                inputReady=false;
            };
            key(SDLK_y);pause();
            if(mode!="reject" && mode!="senate") key(SDLK_DOWN);
            key(SDLK_RETURN);pause();key(SDLK_F5);pause();loaded();
            if(mode=="tribute") {key(SDLK_DOWN);key(SDLK_RETURN);pause();}
            if(mode=="accept" || mode=="senate" || mode=="tribute") {key(SDLK_RETURN);key(SDLK_RETURN);pause();}
            key(SDLK_F5);pause();
            SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
        });
        int result=1;try{result=firstdawn::play(options);}catch(const std::exception& e){error=e.what();}input.join();
        if(!inputReady)throw std::runtime_error("Peace UI load barrier timed out");
        if(result)throw std::runtime_error("Peace UI failed: "+mode+" "+error);
        const auto saved=read(options.saveDirectory+"/first-city.json");const auto& payload=saved.contains("payload") ? saved["payload"] : saved;
        firstdawn::Game actual(rules,limits);if(!actual.restore(payload,error))throw std::runtime_error(error);
        std::string a,b;scrp::Json::stringify(actual.snapshot(),a);scrp::Json::stringify(expected.snapshot(),b);
        if(a!=b)throw std::runtime_error("Peace UI changed state: "+mode);
    }
    std::cout<<"Peace UI: palette isolation and 6 input replays passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Peace UI failure: "<<e.what()<<'\n';return 1;}}
