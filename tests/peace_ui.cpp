#define SDL_MAIN_HANDLED
#include "game/Play.h"
#include "game/MeetingArt.h"
#include "core/civ1/Resources.h"
#include <algorithm>
#include <map>
#include "game/Game.h"
#include "scrp/Json.h"
#include "scrp/Vfs.h"
#include <SDL.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <thread>
#include <vector>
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
// Recompose the original draw calls independently, then compare the SDL framebuffer.
void courtComparisons(const char* folder) {
    using namespace firstdawn;
    auto require=[](bool ok,const std::string& why){if (!ok) throw std::runtime_error(why);};
    scrp::Vfs::unmountAll();scrp::Vfs::mountDir("assets");
    if (folder) require(scrp::Vfs::mountDir(folder),"Cannot mount original resources");
    Rules rules;Visuals visuals;std::string error;
    require(rules.load(error) && visuals.load(rules,error),error);
    const auto& v=visuals.meeting;
    const auto fonts=read("assets/data/campaign.json")["audience_fonts"];
    // Font numbers returned by the DOS audience are one-based.
    const std::pair<const char*,int> leaderFonts[]={{"romans",8},{"babylonians",9},{"germans",3},{"egyptians",9},
        {"americans",3},{"greeks",8},{"indians",9},{"russians",3},{"zulus",8},{"french",3},{"aztecs",9},
        {"chinese",8},{"english",3},{"mongols",9}};
    for (const auto& [nation,id]:leaderFonts)
        require(visuals.fonts.at(fonts[nation].str).index==id-1,"Incorrect original audience font");
    const char* governments[]={"anarchy","monarchy","republic","anarchy","monarchy","republic","communism"};
    SDL_Window* window=nullptr;SDL_Renderer* renderer=nullptr;
    civ1::ViewerConfig config;std::map<std::string,scrp::IndexedImage> sources;
    if (folder) {
        require(civ1::loadViewerConfig(config,error),error);require(SDL_Init(SDL_INIT_VIDEO)==0,SDL_GetError());
        window=SDL_CreateWindow("court",0,0,320,200,SDL_WINDOW_HIDDEN);
        renderer=window ? SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE) : nullptr;require(renderer,SDL_GetError());
    }
    auto source=[&](const std::string& file)->const scrp::IndexedImage& {
        if (!sources.count(file)) {
            civ1::PicImage pic;std::string provenance;
            require(civ1::loadImage(file,config,pic,provenance,error),error);
            sources.emplace(file,std::move(pic.image));
        }
        return sources.at(file);
    };
    const auto rows=read("tests/fixtures/diplomatic_courts.json");
    scrp::Gfx gfx;
    if (folder) {
        gfx.configure(read("assets/data/game.json")["gfx"]);
        require(gfx.init(renderer,320,200) && gfx.assets().loadRegistry(),"Cannot initialize court comparison");
    }
    for (const auto& row:rows.array) {
        const int portrait=row.at(0).asInt(),layout=row.at(1).asInt();
        const std::string file="KING"+std::string(portrait<10 ? "0" : "")+std::to_string(portrait)+".PIC";
        const auto leader=std::find_if(v.portraits.begin(),v.portraits.end(),[&](const auto& e){return e.second==file;});
        require(leader!=v.portraits.end(),"Missing bound ruler");
        const auto& back=v.backgrounds.at(governments[layout])[layout>=3 && layout!=6];
        const auto& court=v.courts.at(back);
        int figure=0;
        for (const auto& call:row.at(5).array) {
            const int id=call.at(0).asInt(),x=call.at(1).asInt(),y=call.at(2).asInt();
            if (id<100) {
                const auto& body=row.at(4).at(size_t(figure++));const auto& offset=court.offsets.at(size_t((id-10)/3));
                require(x==body.at(1).asInt()+offset[0] && y==body.at(2).asInt()+offset[1],"Council coordinates differ");
            } else require(x==v.faces.at(file)[0] && y==v.faces.at(file)[1]+(id>=300 ? 20 : 0),"Portrait coordinates differ");
        }
        if (!folder) continue;
        auto expected=source(back);const auto& king=source(file);const auto& guards=source(court.file);
        auto palette=[&](const std::string& stem) {
            auto p=expected.palette;std::vector<uint8_t> bytes;
            require(scrp::Vfs::read(stem.substr(0,stem.find('.'))+".PAL",bytes) && civ1::decodePalette(bytes,p,error),"Missing original scene palette");
            return p;
        };
        expected.palette=palette(back);const auto kingColors=palette(file);
        std::copy(kingColors.begin()+64,kingColors.begin()+144,expected.palette.begin()+64);
        auto stamp=[&](const J& call) {
            int id=call.at(0).asInt(),x=call.at(1).asInt(),y=call.at(2).asInt();
            const auto& sprite=id<100 ? guards : king;
            int sx=181,sy=67,w=139,h=133;
            if (id<4) {sx=80*id+1;sy=101;w=78;h=99;}
            else if (id<100) {sx=161+29*((id-10)%3);sy=1+25*((id-10)/3);w=28;h=24;}
            else if (id>=200) {
                const int n=id%100,cell=n+2*(n>=8)+2*(n>=11);
                sx=1+60*(cell%5);sy=1+50*(cell/5)+(id>=300 ? 20 : 0);w=59;h=id>=300 ? 29 : 20;
            }
            for (int j=0;j<h;++j) for (int i=0;i<w;++i) {
                const auto pixel=sprite.pixels.at(size_t(sy+j)*sprite.width+sx+i);
                if (pixel) expected.pixels.at(size_t(y+j)*320+x+i)=pixel;
            }
        };
        MeetingArt art;
        for (int phase=0;phase<2;++phase) {
            for (const auto& call:row.at(size_t(4+phase)).array) stamp(call);
            gfx.beginFrame();
            require(art.draw(gfx,v,leader->first,governments[layout],layout>=3 && layout!=6,0,0,error,
                {row.at(2).asInt(),row.at(3).asInt(),1,false,uint64_t(100+phase*12*167),"hello"}),error);
            std::vector<uint8_t> pixels(320*200*4);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_RGBA32,pixels.data(),320*4)==0,SDL_GetError());
            require(pixels==expected.rgba(),"Court frame differs for "+file+" / "+back+" phase "+std::to_string(phase));
            const SDL_Rect choice{39,167,225,8};
            require(art.highlight(gfx,choice,choice.x,choice.y),"Cannot draw court choice");
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_RGBA32,pixels.data(),320*4)==0,SDL_GetError());
            auto selected=expected;
            for (int y=choice.y;y<choice.y+choice.h;++y) for (int x=choice.x;x<choice.x+choice.w;++x) {
                auto& value=selected.pixels[size_t(y)*320+x];
                if (value==7) value=11;
                else if (value==8) value=3;
            }
            require(pixels==selected.rgba(),"Court choice differs for "+file+" / "+back);
        }
    }
    if (folder) {gfx.shutdown();SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();}
    scrp::Vfs::unmountAll();
}
int main(int argc,char** argv){try{
    SDL_SetMainReady();SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    const auto run=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    paletteIsolation(run);courtComparisons(argc>1 ? argv[1] : nullptr);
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
        std::string inputError;
        std::thread input([&](){
            try {
                auto wait=[&](auto ready,const char* stage) {
                    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
                    while(!ready()) {
                        if(std::chrono::steady_clock::now()>=deadline)throw std::runtime_error(std::string("Peace UI input timed out: ")+stage);
                        std::this_thread::sleep_for(std::chrono::milliseconds(5));
                    }
                };
                wait([](){return SDL_WasInit(SDL_INIT_VIDEO)!=0;},"video initialization");
                const auto fence=SDL_RegisterEvents(1);
                if(fence==Uint32(-1))throw std::runtime_error(SDL_GetError());
                auto keys=[&](std::initializer_list<SDL_Keycode> batch) {
                    std::vector<SDL_Event> events;
                    for(const auto key:batch) {SDL_Event event{};event.type=SDL_KEYDOWN;event.key.keysym.sym=key;event.key.keysym.scancode=SDL_GetScancodeFromKey(key);events.push_back(event);}
                    // These scenes have no deferred movement. The main loop consumes
                    // this event after the keys, including synchronous save/load and
                    // modal input flushing. File timestamps cannot establish that order.
                    SDL_Event event{};event.type=fence;events.push_back(event);
                    // Queue a repeated confirmation atomically so its flush cannot
                    // race a second key being inserted by this input thread.
                    if(SDL_PeepEvents(events.data(),int(events.size()),SDL_ADDEVENT,0,0)!=int(events.size()))throw std::runtime_error("Cannot queue peace UI input");
                    wait([&](){return !SDL_HasEvent(fence);},"event processing");
                };
                keys({}); // Wait for initialization and the first modal to finish drawing.
                keys({SDLK_y});
                if(mode!="reject" && mode!="senate") keys({SDLK_DOWN,SDLK_RETURN});
                else keys({SDLK_RETURN});
                keys({SDLK_LEFTBRACKET});keys({SDLK_RIGHTBRACKET});
                if(mode=="tribute") keys({SDLK_DOWN,SDLK_RETURN});
                // A second queued confirmation must be discarded by the modal.
                if(mode=="accept" || mode=="senate" || mode=="tribute") keys({SDLK_RETURN,SDLK_RETURN});
                keys({SDLK_LEFTBRACKET});
            } catch(const std::exception& e) {inputError=e.what();}
            SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
        });
        int result=1;try{result=firstdawn::play(options);}catch(const std::exception& e){error=e.what();}input.join();
        if(!inputError.empty())throw std::runtime_error(inputError+": "+mode);
        if(result)throw std::runtime_error("Peace UI failed: "+mode+" "+error);
        const auto saved=read(options.saveDirectory+"/first-city.json");const auto& payload=saved.contains("payload") ? saved["payload"] : saved;
        firstdawn::Game actual(rules,limits);if(!actual.restore(payload,error))throw std::runtime_error(error);
        std::string a,b;scrp::Json::stringify(actual.snapshot(),a);scrp::Json::stringify(expected.snapshot(),b);
        if(a!=b) {
            write(std::filesystem::path(options.saveDirectory)/"actual.json",actual.snapshot());
            write(std::filesystem::path(options.saveDirectory)/"expected.json",expected.snapshot());
            throw std::runtime_error("Peace UI changed state: "+mode+" (snapshots in "+options.saveDirectory+")");
        }
    }
    std::cout<<"Peace UI: 98 court layouts, palette isolation and 6 input replays passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Peace UI failure: "<<e.what()<<'\n';return 1;}}
