#define SDL_MAIN_HANDLED
#include "core/civ1/Resources.h"
#include "core/civ1/Speaker.h"
#include "game/CampaignPreferences.h"
#include "game/CombatAudio.h"
#include "game/MapArt.h"
#include "game/MeetingArt.h"
#include "game/Play.h"
#include "game/CityScreen.h"
#include "game/EndgameView.h"
#include "game/Civilopedia.h"
#include <filesystem>
#include "game/MapView.h"
#include "game/UnitMotion.h"
#include "scrp/Vfs.h"
#include "scrp/Config.h"
#include <SDL.h>
#include <array>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>

using namespace firstdawn;
namespace {
using J=scrp::JsonValue;
void check(bool condition,const std::string& why) {if (!condition) throw std::runtime_error(why);}
uint32_t hashByte(uint32_t h,uint8_t value) {return (h^value)*16777619u;}
constexpr uint32_t start=2166136261u;
void match(uint32_t actual,const J& expected,const std::string& sample) {
    uint64_t value=0;
    check(scrp::Json::readUInt64(expected,value),"Missing comparison "+sample);
    check(actual==value,sample+" got "+std::to_string(actual)+" expected "+std::to_string(value));
}
struct Canvas {
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface{SDL_CreateRGBSurfaceWithFormat(0,320,200,32,SDL_PIXELFORMAT_RGBA32),SDL_FreeSurface};
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer{surface ? SDL_CreateSoftwareRenderer(surface.get()) : nullptr,SDL_DestroyRenderer};
    scrp::Gfx gfx;
    MapArt art;
    Canvas(const Visuals& v) {
        J config;std::string error;
        check(renderer && scrp::loadConfig("data/game.json",config,&error),error);
        gfx.configure(config["gfx"]);
        check(gfx.init(renderer.get(),320,200) && gfx.assets().loadRegistry() && art.load(gfx,v,error),error);
    }
    uint32_t pixels(uint32_t hash) {
        std::array<Uint8,16*16*3> rgb{};
        const SDL_Rect rect{0,0,16,16};
        check(SDL_RenderReadPixels(renderer.get(),&rect,SDL_PIXELFORMAT_RGB24,rgb.data(),48)==0,SDL_GetError());
        for (const auto value:rgb) hash=hashByte(hash,value);
        return hash;
    }
};
constexpr std::array<const char*,12> terrains{"desert","plains","grassland","forest","hills","mountains","tundra","arctic","swamp","jungle","ocean","river"};
void terrain(Canvas& c,const Visuals& v,const J& facts) {
    auto tile=[&](uint32_t h,int t,int mask,bool alt=false,int flags=0,int road=0,int rails=0,bool resource=false,bool hut=false,int mouth=0) {
        const auto& id=terrains[t];const auto& visual=v.terrains.at(id);
        std::array<std::string,8> neighbors;
        for (size_t i=0;i<neighbors.size();++i) neighbors[i]=mask&(1<<i) ?
            (mouth&(1<<i) ? "river" : t==10 ? "grassland" : id) : (t==10 ? "ocean" : t==6 ? "arctic" : "tundra");
        c.gfx.beginFrame(c.art.paletteColor(0));
        const auto layers=v.tileLayers(id,neighbors,alt);
        for (size_t i=0;i<layers.size();++i) {
            check(c.art.draw(c.gfx,layers[i],0,0,16),SDL_GetError());
            if ((flags&2) && t!=10 && i+1==visual.base.size()) check(c.art.draw(c.gfx,v.improvements.irrigation,0,0,16),SDL_GetError());
        }
        if (visual.shieldMark) check(c.art.draw(c.gfx,*visual.shieldMark,0,0,16),SDL_GetError());
        check(c.art.drawImprovements(c.gfx,v.improvements,flags&8,flags&4,flags&64,flags&16,flags&32,hut,
              road,(flags&16) ? rails : 0,resource && visual.resource ? &*visual.resource : nullptr,0,0,16),SDL_GetError());
        return c.pixels(h);
    };
    for (int t=0;t<12;++t) {
        auto h=start;
        for (int mask=0;mask<(t==10 ? 256 : 16);++mask)
            for (int alt=0;alt<(t==11 ? 2 : 1);++alt) h=tile(h,t,mask,alt);
        match(h,facts[std::to_string(t).c_str()],terrains[t]);
    }
    auto h=start;
    for (int coast=0;coast<256;++coast) for (int mouth=0;mouth<16;++mouth)
        if (!(mouth&~coast)) h=tile(h,10,coast,false,0,0,0,false,false,mouth);
    match(h,facts["mouths"],"Coasts and mouths");
    h=start;
    for (int t=0;t<12;++t) for (int f=0;f<128;++f)
        h=tile(h,t,5,false,(f&63)*2,0xa5,0x84,f&64,f&32);
    match(h,facts["improvements"],"Improvements");
    h=start;
    for (int mask=0;mask<256;++mask) for (int rails:{0,mask,mask&0x55}) h=tile(h,3,5,false,24,mask,rails);
    match(h,facts["roads"],"Roads and railroads");
}
void roster(Canvas& c,const Visuals& v,const Rules& rules,const J& facts) {
    constexpr std::array<const char*,8> owners{"barbarians","romans","babylonians","germans","egyptians","americans","greeks","indians"};
    for (int slot=0;slot<8;++slot) {
        auto h=start;
        for (size_t type=0;type<rules.units.size();++type) for (const int flags:{0,1,4,8,32,256,2,64,128,192,130}) {
            const bool work=bool(flags&194);
            if (work && type!=0) continue;
            const char* mark=flags==4 || flags==192 ? "F" : flags==256 ? "G" : flags==2 ? "R" :
                flags==64 ? "I" : flags==128 ? "M" : flags==130 ? "P" : "";
            c.gfx.beginFrame(c.art.paletteColor(3));
            check(c.art.drawUnit(c.gfx,v.units.at(rules.units[type].id),v.unitActivity,flags&1,flags&8,
                  0,0,16,owners[slot],mark,work,slot==1 ? 9 : 15),SDL_GetError());
            h=c.pixels(h);
        }
        match(h,facts["units"].at(slot),std::string("Units ")+owners[slot]);
        h=start;
        auto angry=v.unhappyCitizens.front();angry.destination={5,2,angry.source.w,angry.source.h};
        for (int size:{1,2,9,10,18,31}) for (int flags=0;flags<8;++flags) {
            c.gfx.beginFrame(c.art.paletteColor(3));
            check(c.art.drawCity(c.gfx,v.city,size,flags&2,flags&1,0,0,16,owners[slot],false,flags&4 ? &angry : nullptr),SDL_GetError());
            h=c.pixels(h);
        }
        match(h,facts["cities"].at(slot),std::string("Cities ")+owners[slot]);
    }
}
void preferencesAndLanguage(const Rules& rules) {
    const auto root=std::filesystem::path("build")/("presentation-"+std::to_string(SDL_GetPerformanceCounter()));
    std::filesystem::create_directories(root);
    scrp::SaveStore store(root.u8string());std::string error;
    CampaignPreferences original;
    for (size_t i=0;i<original.on.size();++i) original.on[i]=i%2;
    original.explicitAdvice=true;original.scale=7;original.volume=30;
    check(original.save(store),"Saving presentation options");
    CampaignPreferences read;
    check(read.load(store,error) && read.scale==7 && read.volume==30 && read.on==original.on && read.explicitAdvice,
          "Reading all eight DOS choices and both extensions");
    check(store.writeAtomic("preferences.json",R"({"scale":2,"volume":122})"),"Writing invalid preferences");
    check(!read.load(store,error) && read.scale==7 && read.volume==30 && read.explicitAdvice,"Partial preferences load");
    check(store.writeAtomic("preferences.json",R"({"sound":false})"),"Writing older options");
    CampaignPreferences legacy;check(legacy.load(store,error) && !legacy.on[CampaignPreferences::Sound] &&
          legacy.volume==100 && !legacy.explicitAdvice && legacy.scale==2,"Older preferences");
    check(store.writeAtomic("presentation-lang.json",R"({"schema_version":1,"messages":{
          "pedia.technology.pottery.text":"Long first line^Second line","pedia.help.HELP1.text":"A note for $US"
    }})"),"Writing translation");
    check(scrp::Vfs::mountDir(root.u8string()),"Mounting language fixture");
    J settings,bindings;check(scrp::Json::parse(R"({"schema_version":1,"language":"test-XX","fallback":"en",
           "catalogues":{"en":"data/locales/en.json","test":"presentation-lang.json"}})",settings),"Language settings");
    scrp::Localization language;check(language.configure(settings,&error),error);
    check(language.text("menu.options")=="Options" && language.text("no.such.entry")=="no.such.entry","Catalogue fallback");
    check(scrp::loadConfig("data/campaign.json",bindings,&error),error);
    Civilopedia book(rules,language,bindings);CampaignDialog dialog;
    book.article(dialog,0,"pottery");
    check(dialog.rows.size()==2 && dialog.rows[1].text=="Second line","Localized article and line break");
    book.note(dialog,"HELP1","Rome");
    check(dialog.rows.size()==1 && dialog.rows[0].text=="A note for Rome","Localized command note");
    std::filesystem::remove(store.path("presentation-lang.json"));std::filesystem::remove(store.path("preferences.json"));
    std::filesystem::remove(root);
}
void gallery(const J& fixture) {
    civ1::ViewerConfig config;std::string error;
    check(civ1::loadViewerConfig(config,error),error);
    const auto names=civ1::imageNames();
    check(names.size()==fixture.size(),"Different DOS image set");
    for (const auto& name:names) {
        const auto& row=fixture[name.c_str()];
        civ1::PicImage picture;std::string source;
        check(civ1::loadImage(name,config,picture,source,error),error);
        const auto& image=picture.image;
        check(image.width==row.at(0).asInt() && image.height==row.at(1).asInt(),"Dimensions of "+name);
        auto indices=start,rgb=start;
        for (auto index:image.pixels) {
            const auto& color=image.palette[index];
            indices=hashByte(indices,index);
            rgb=hashByte(hashByte(hashByte(rgb,color.r),color.g),color.b);
        }
        match(indices,row.at(2),"Indexed pixels of "+name);
        match(rgb,row.at(3),"Displayed palette of "+name);
    }
}
void speaker(const J& fixture) {
    std::vector<uint8_t> bytes;
    check(scrp::Vfs::read("ISOUND.CVL",bytes),"Missing IBM sound driver");
    for (const auto& row:fixture.array) {
        const int cue=row.at(0).asInt(),variant=row.at(1).asInt();
        const auto samples=civ1::speakerPeriods(bytes,cue,variant);
        check(samples.size()==size_t(row.at(2).asInt()),"Cue length "+std::to_string(cue));
        auto hash=start;
        for (auto period:samples) hash=hashByte(hashByte(hash,uint8_t(period)),uint8_t(period>>8));
        match(hash,row.at(3),"Cue "+std::to_string(cue)+" variation "+std::to_string(variant));
    }
}
uint32_t capturedFrameHash(const std::string& path,int logicalWidth=0,int logicalHeight=0) {
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> bmp(SDL_LoadBMP(path.c_str()),SDL_FreeSurface);
    check(bool(bmp),SDL_GetError());
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> rgb(SDL_ConvertSurfaceFormat(bmp.get(),SDL_PIXELFORMAT_RGB24,0),SDL_FreeSurface);
    check(bool(rgb),SDL_GetError());
    const int w=logicalWidth ? std::min(rgb->w*320/logicalWidth,rgb->h*320/logicalHeight) : std::min(rgb->w,rgb->h*320/200);
    const int h=w*200/320;
    auto hash=start;
    for (int y=0;y<200;++y) {
        const int row=(rgb->h-h)/2+(2*y+1)*h/400;
        const auto* pixels=static_cast<Uint8*>(rgb->pixels)+row*rgb->pitch;
        for (int x=0;x<320;++x) {
            const int offset=3*((rgb->w-w)/2+(2*x+1)*w/640);
            for (int channel=0;channel<3;++channel) hash=hashByte(hash,pixels[offset+channel]);
        }
    }
    return hash;
}
void sceneFrames(const char* resources,const std::string& scene,const J& expected) {
    const auto dir=std::filesystem::path("build")/("presentation-"+scene+"-"+std::to_string(SDL_GetPerformanceCounter()));
    std::filesystem::create_directories(dir);
    PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources=resources;
    options.smoke=true;options.capture=(dir/"frame.bmp").u8string();options.saveDirectory=dir.u8string();
    int logicalWidth=0,logicalHeight=0;
    if (scene=="intro") {
        options.setupScreen=scene;
        options.onFrame=[&](scrp::Gfx& gfx){SDL_RenderGetLogicalSize(gfx.raw(),&logicalWidth,&logicalHeight);};
    } else {
        options.report=scene;options.script="tests/scenarios/conquest.json";
    }
    for (const auto& sample:expected.array) {
        options.presentationTick=unsigned(sample.at(0).asInt());
        check(play(options)==0,"Rendering "+scene);
        match(capturedFrameHash(options.capture,logicalWidth,logicalHeight),sample.at(1),scene+" tick "+std::to_string(options.presentationTick));
    }
}
void courtTiming(Canvas& c,const Visuals& v,const J& samples) {
    MeetingArt court;
    std::vector<Uint8> rgb(320*200*3);
    std::string error;
    for (const auto& row:samples.array) {
        const auto tick=uint64_t(row.at(0).asInt());
        auto paint=[&](uint64_t time) {
            c.gfx.beginFrame();
            check(court.draw(c.gfx,v.meeting,"germans","despotism",false,0,0,error,
                             {3,0,1,false,EndgameView::milliseconds(time),"greeting"}),error);
            check(SDL_RenderReadPixels(c.renderer.get(),nullptr,SDL_PIXELFORMAT_RGB24,rgb.data(),320*3)==0,SDL_GetError());
            auto h=start;
            for (const auto value:rgb) h=hashByte(h,value);
            match(h,row.at(1),"Courtiers at tick "+std::to_string(time));
        };
        paint(tick);
        paint(tick+9);
    }
}
void audienceFrames(const char* resources,const J& samples) {
    const auto dir=std::filesystem::path("build")/("presentation-court-"+std::to_string(SDL_GetPerformanceCounter()));
    std::filesystem::create_directories(dir);
    std::ifstream source("tests/scenarios/diplomacy.json");J scenario;
    check(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(source),{}),scenario),"Court scenario");
    auto setup=scenario["setup"];
    setup.object.insert(setup.object.end(),samples["setup"].object.begin(),samples["setup"].object.end());
    PlayOptions options;options.resources=resources;options.base=std::filesystem::current_path().u8string();
    options.civilization="romans";options.competition=7;options.difficulty=2;options.smoke=true;
    options.courtTimeMs=0;
    options.script=(dir/"state.json").u8string();options.saveDirectory=dir.u8string();options.capture=(dir/"court.bmp").u8string();
    int width=0,height=0;
    options.onFrame=[&](scrp::Gfx& gfx){SDL_RenderGetLogicalSize(gfx.raw(),&width,&height);};
    for (const auto& row:samples["frames"].array) {
        auto state=setup;const auto& fields=row.at(1).object;
        state.object.insert(state.object.end(),fields.begin(),fields.end());
        for (auto& f:scenario.object) if (f.first=="setup") f.second=std::move(state);
        std::string json;check(scrp::Json::stringify(scenario,json),"Court scenario encoding");
        std::ofstream(options.script)<<json;
        check(play(options)==0,"Opening diplomatic audience");
        const auto offer=row.at(1)["audience"]["offer"].str;
        match(capturedFrameHash(options.capture,width,height),row.at(0),offer);
        const auto& sequence=samples["sequences"][offer.c_str()].array;
        if (!sequence.empty()) {
            auto visit=options;visit.smoke=false;
            size_t stage=0;int frames=0;uint32_t last=0;
            visit.onFrame=[&](scrp::Gfx&) {
                if (stage==sequence.size()) return;
                const auto& sample=sequence.at(stage);
                const bool fit=sample.size()>3 && sample.at(3).str=="fit";
                last=fit ? capturedFrameHash(visit.capture) : capturedFrameHash(visit.capture,width,height);
                uint64_t expected=0;check(scrp::Json::readUInt64(sequence.at(stage).at(1),expected),"Audience frame");
                SDL_Event event{};
                if (last==expected) {
                    ++stage;frames=0;
                    if (stage<sequence.size()) {
                        event.type=SDL_KEYDOWN;
                        event.key.keysym.sym=SDL_GetKeyFromName(sequence[stage-1].at(2).str.c_str());
                        check(event.key.keysym.sym!=SDLK_UNKNOWN,"Unknown audience replay key");
                        event.key.keysym.scancode=SDL_GetScancodeFromKey(event.key.keysym.sym);
                    } else event.type=SDL_QUIT;
                } else if (++frames==30) event.type=SDL_QUIT;
                if (event.type) SDL_PushEvent(&event);
            };
            check(play(visit)==0,"Playing the "+offer+" audience");
            if (stage<sequence.size()) match(last,sequence[stage].at(1),offer+" transition "+sequence[stage].at(0).str);
        }
    }
    auto pending=setup;J reception;
    check(scrp::Json::parse(R"({"owner":3,"received":false})",reception),"German emissary");
    pending.object.emplace_back("audience",std::move(reception));
    Rules rules;Limits limits;std::string error;
    check(rules.load(error) && limits.load(error),error);
    Game baseline(rules,limits);baseline.newGame(options.seed,options.civilization,options.difficulty);
    std::set<int> compared;
    for (unsigned seed=0;seed<80 && compared.size()<samples["greetings"].size();++seed) {
        auto start=pending;
        for (auto it=start.object.begin();it!=start.object.end();++it) if (it->first=="random_state") {start.object.erase(it);break;}
        start.object.emplace_back("random_state",scrp::Json::uint64Value(seed*65537u));
        for (auto& f:scenario.object) if (f.first=="setup") f.second=start;
        auto game=baseline;
        check(game.scenario(scenario,error,options.scenarioStart),error);
        std::string reply;check(game.apply({Order::Audience,0,3,0,"receive"},reply),reply);
        const int variant=game.audience().greetingVariant;
        if (!compared.insert(variant).second) continue;
        std::string state;check(scrp::Json::stringify(scenario,state),"Emissary scenario encoding");
        std::ofstream(options.script)<<state;
        auto arrival=options;arrival.smoke=false;arrival.courtTimeMs=unsigned(variant)*17;
        uint64_t expected=0;check(scrp::Json::readUInt64(samples["greetings"].at(size_t(variant)),expected),"Greeting frame fingerprint");
        int stage=0,frames=0;
        arrival.onFrame=[&](scrp::Gfx&) {
            SDL_Event event{};SDL_Keycode key=SDLK_UNKNOWN;
            const auto hash=capturedFrameHash(arrival.capture,width,height);
            if (!stage) {key=SDLK_RETURN;++stage;}
            else if (stage==1 && hash==expected) {key=SDLK_LEFTBRACKET;++stage;}
            else if (stage==2) {key=SDLK_RETURN;++stage;}
            else if (stage==3 && hash!=expected) {key=SDLK_RIGHTBRACKET;++stage;}
            else if (stage==4 && hash==expected) {++stage;event.type=SDL_QUIT;}
            if (++frames==50) event.type=SDL_QUIT;
            if (key!=SDLK_UNKNOWN) {
                event.type=SDL_KEYDOWN;event.key.keysym.sym=key;event.key.keysym.scancode=SDL_GetScancodeFromKey(key);
            }
            if (event.type) SDL_PushEvent(&event);
        };
        check(play(arrival)==0 && stage==5,"Save and restore the German greeting "+std::to_string(variant));
    }
    check(compared.size()==samples["greetings"].size(),"Campaign RNG did not select every greeting");
    std::ifstream campaign("tests/fixtures/independent_turns.json");
    check(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(campaign),{}),scenario),"Intervention scenario");
    options.competition=3;
    auto field=[](J& object,const std::string& key)->J& {
        for (auto& f:object.object) if (f.first==key) return f.second;
        return object.object.emplace_back(key,J{}).second;
    };
    auto& start=field(scenario,"setup");
    field(start,"turn")=scrp::Json::uint64Value(8);
    J frontier;frontier.type=J::Type::Number;frontier.number=39;
    field(field(start,"cities").array.at(2),"x")=frontier;
    for (auto item:std::initializer_list<std::pair<const char*,const char*>>{
        {"peace_treaties","[[0,3]]"},{"foreign_treasuries",R"([{"owner":2,"money":600}])"},
        {"hostilities","[[2,3,true,false],[3,2,true,false]]"}})
        check(scrp::Json::parse(item.second,field(start,item.first)),"Intervention relations");
    auto& defender=field(start,"units").array.at(2);
    field(defender,"x")=frontier;
    auto& unitType=field(defender,"type");
    check(scrp::Json::parse(R"([{"order":"end_turn"},{"order":"audience","dx":2,"name":"receive"}])",field(scenario,"commands")),"Intervention orders");
    for (const auto& row:samples["interventions"].array) {
        unitType=row.at(0);
        std::string json;check(scrp::Json::stringify(scenario,json),"Intervention scenario encoding");
        std::ofstream(options.script)<<json;
        check(play(options)==0,"Receiving rival emissary");
        match(capturedFrameHash(options.capture,width,height),row.at(1),"Rival intervention "+unitType.str);
    }
}
void palaceFrames(const char* resources,const J& samples) {
    const auto dir=std::filesystem::path("build")/("presentation-palace-"+std::to_string(SDL_GetPerformanceCounter()));
    std::filesystem::create_directories(dir);
    PlayOptions options;options.base=std::filesystem::current_path().u8string();options.resources=resources;
    options.smoke=true;options.report="palace";options.script=(dir/"state.json").u8string();
    options.saveDirectory=dir.u8string();options.capture=(dir/"palace.bmp").u8string();
    for (const auto& row:samples.array) {
        const auto& heights=row.at(0);const auto& styles=row.at(1);
        J sections;sections.type=J::Type::Array;int awards=0;
        for (size_t i=0;i<heights.size();++i) {
            J part;part.type=J::Type::Object;part.object={{"height",heights.at(i)},{"style",styles.at(i)}};
            sections.array.push_back(std::move(part));awards+=std::max(0,heights.at(i).asInt());
        }
        J setup;setup.type=J::Type::Object;setup.object={{"palace_awards",scrp::Json::uint64Value(unsigned(awards))},{"palace_sections",std::move(sections)}};
        J scenario;scenario.type=J::Type::Object;J commands;commands.type=J::Type::Array;
        scenario.object={{"setup",setup},{"commands",std::move(commands)}};
        std::string json;check(scrp::Json::stringify(scenario,json),"Palace scenario");std::ofstream(options.script)<<json;
        check(play(options)==0,"Rendering palace");match(capturedFrameHash(options.capture),row.at(2),"Complete VGA palace");
        Rules rules;Limits limits;std::string error;
        check(rules.load(error) && limits.load(error),error);
        Game game(rules,limits);game.newGame(1,"romans",2,"",{},3);
        setup.object.front().second=scrp::Json::uint64Value(unsigned(awards+1));
        scenario.object.front().second=std::move(setup);
        check(game.scenario(scenario,error),error);
        scrp::SaveStore saves(dir.u8string());
        auto preview=options;preview.smoke=false;preview.report.clear();
        for (const auto& sample:row.at(3).array) {
            TurnEvent event{"world.palace_award",{},{}};
            std::string phase=sample.at(0).str;
            if (phase.empty()) {
                phase=std::to_string(sample.at(0).asInt());
                event.arguments={{"section",phase}};
            } else if (phase=="sections") event.arguments={{"phase",phase}};
            check(game.save(saves,"first-city.json",error,{event}),error);
            uint64_t expected=0;check(scrp::Json::readUInt64(sample.at(1),expected),"Invalid palace frame fingerprint");
            int frames=0;
            preview.onFrame=[&](scrp::Gfx&) {
                ++frames;
                if (frames==5) {
                    SDL_Event key{};key.type=SDL_KEYDOWN;key.key.keysym.sym=SDLK_RIGHTBRACKET;
                    key.key.keysym.scancode=SDL_SCANCODE_RIGHTBRACKET;SDL_PushEvent(&key);
                } else if (frames>5 && (capturedFrameHash(preview.capture)==expected || frames==24)) {
                    SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
                }
            };
            check(play(preview)==0,"Opening palace style selector");
            match(capturedFrameHash(preview.capture),sample.at(1),"Palace award "+phase);
        }
    }
}
void dockFrame(const char* resources,const J& expected) {
    const auto dir=std::filesystem::path("build")/("presentation-dock-"+std::to_string(SDL_GetPerformanceCounter()));
    std::filesystem::create_directories(dir);
    std::ifstream file("tests/scenarios/spaceflight.json");J scenario;
    check(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),scenario),"Dock scenario");
    for (auto& field:scenario.object) {
        if (field.first=="commands") field.second.array.clear();
        if (field.first=="setup") field.second.object.emplace_back("random_state",scrp::Json::uint64Value(43));
    }
    std::string json;check(scrp::Json::stringify(scenario,json),"Dock state");
    const auto state=dir/"state.json";std::ofstream(state)<<json;
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    PlayOptions options;options.base=std::filesystem::current_path().u8string();options.civilization="romans";
    options.script=state.u8string();options.resources=resources;options.saveDirectory=dir.u8string();
    options.report="spaceship";options.smoke=true;options.capture=(dir/"dock.bmp").u8string();
    check(play(options)==0,"Rendering the dock");
    match(capturedFrameHash(options.capture),expected,"Complete VGA dock frame "+dir.u8string());
}
void clippedFonts(Canvas& c,const Visuals& visuals,const J& answers) {
    for (const auto& binding:visuals.fonts) {
        auto hash=start;
        for (int width:{1,4,7,12,16}) {
            c.gfx.beginFrame({0,0,0,255});
            check(c.art.drawText(c.gfx,0,1,"Will it fit?",{255,255,255,255},width,binding.first),SDL_GetError());
            hash=c.pixels(hash);
        }
        match(hash,answers.at(binding.second.index),binding.first+" clipped text");
    }
}

// Exercise the same SDL device and mixer as the game with the licensed driver or a local bank.
void audioOutput(const std::string& recording,bool synthetic=false) {
    SDL_setenv("SDL_AUDIODRIVER","disk",1);
    SDL_setenv("SDL_DISKAUDIOFILE",recording.c_str(),1);
    {
        DosAudio voice;
        const auto old=voice.play("ISOUND.CVL",3,0);
        const auto current=voice.play("ISOUND.CVL",3,0);
        check(old && current>old,"Starting both original cues");
        voice.stop(old);
        SDL_Delay(synthetic ? 130 : 600);
        if (synthetic) {
            voice.volume(50);SDL_Delay(130);
            check(voice.play("ISOUND.CVL",33)>current,"Starting an audience interlude");
            SDL_Delay(320);
        }
        voice.volume(0);
        SDL_Delay(200);
        voice.stop(current);
    }
    std::ifstream stream(recording,std::ios::binary);
    std::vector<char> pcm((std::istreambuf_iterator<char>(stream)),{});
    check(pcm.size()>8192 && std::any_of(pcm.begin(),pcm.end(),[](char v){return v!=0;}),
          "SDL produced no audible samples");
    check(std::all_of(pcm.end()-4096,pcm.end(),[](char v){return v==0;}),"SDL mute left audible samples");
}
void fonts(const J& fixture) {
    std::vector<uint8_t> bytes;check(scrp::Vfs::read("FONTS.CV",bytes),"Missing fonts");
    for (int i=0;i<9;++i) {
        civ1::FontImage font;std::string error;check(civ1::decodeFont(bytes,i,font,error),error);
        auto h=start;
        for (int code=32;code<128;++code) {
            const auto& g=font.glyphs[code];h=hashByte(h,uint8_t(g.advance));
            for (int y=0;y<24;++y) for (int x=0;x<24;++x) {
                const bool ink=x<g.width && y<font.height && font.image.pixels[size_t(g.y+y)*font.image.width+g.x+x];
                h=hashByte(h,ink ? 15 : 0);
            }
        }
        match(h,fixture.at(i),"Font "+std::to_string(i+1));
    }
}
}
int main(int argc,char** argv) {try {
    SDL_SetMainReady();
    if (argc>=4 && (std::string(argv[1])=="--audio" || std::string(argv[1])=="--mixer")) {
        check(scrp::Vfs::mountDir(argv[2]),"Missing original resources");
        if (argc==5) check(scrp::Vfs::mountDir(argv[4]),"Missing audio bank");
        audioOutput(argv[3],std::string(argv[1])=="--mixer");
        std::cout<<"SDL playback comparison passed\n";
        return 0;
    }
    check(scrp::Vfs::mountDir("assets"),"Missing game data");
    Rules rules;Visuals v;std::string error;
    check(rules.load(error) && v.load(rules,error),error);
    if (argc==3 && std::string(argv[1])=="--court") {
        check(scrp::Vfs::mountDir(argv[2]),"Missing licensed installation");
        std::ifstream source("tests/fixtures/presentation.json");J facts;
        check(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(source),{}),facts),"Missing court comparisons");
        audienceFrames(argv[2],facts["court_dialogues"]);
        std::cout<<"Court comparisons passed\n";return 0;
    }
    check(civ1::saveMapPage("civil0.map") && civ1::saveMapPage("dir/CIVIL9.MAP") &&
        !civ1::saveMapPage("MAP.PIC") && !civ1::saveMapPage("custom.map"),"DOS save page classification");
    preferencesAndLanguage(rules);
    Game campaign(rules),restored(rules);
    campaign.newGame(263);
    campaign.randomizeLeaders();
    auto saved=campaign.snapshot();
    check(saved["leader_traits"].size()==rules.civilizations.size(),"Leader options must include both tribe banks");
    check(restored.restore(saved,error),error);
    for (const auto& civ:rules.civilizations) check(campaign.leaderTraits(civ)==restored.leaderTraits(civ),"Saved leader traits");
    for (int y=0;y<rules.height;++y) for (int x=0;x<rules.width;++x)
        check(campaign.tile(x,y)->alternateRiver==restored.tile(x,y)->alternateRiver,"Saved river geometry");
    restored.newGame(263);
    check(!restored.snapshot().contains("leader_traits"),"New campaigns keep historical personalities");
    UnitMotion motion{1,25,170,-1,1};
    for (int tick=0;tick<17;++tick) {
        auto p=motion.offset(25+tick*10,16);
        check(p.x==16-tick && p.y==tick-16,"Native movement frame");
    }
    check(!motion.active(195) && selectionVisible(166,167,true) && !selectionVisible(167,167,true),"Blink and movement boundary");
    J dockFacts;
    std::ifstream dockFile("tests/fixtures/presentation.json");
    check(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(dockFile),{}),dockFacts),"Missing dock comparisons");
    DockStars stars;uint32_t seed=43,starHash=start;
    auto roll=[&](int n){seed=seed*214013u+2531011u;return int(((seed>>16)&32767)*n/32768);};
    stars.start(roll);
    for (int sample=0;sample<=512;++sample) {
        for (const auto& p:stars.positions) starHash=hashByte(starHash,uint8_t(p.x));
        for (const auto& p:stars.positions) starHash=hashByte(starHash,uint8_t(p.y));
        for (const auto& row:dockFacts["dock_stars"].array) if (row.at(0).asInt()==sample) {
            match(starHash,row.at(1),"Dock star positions");match(seed,row.at(2),"Dock random stream");
        }
        stars.step(roll);
    }
    check(EndgameView::ticks(167)==10 && EndgameView::ticks(334)==20,"DOS timer calibration");
    std::vector<std::string> captions{"one","two!","three"};
    check(EndgameView::archaeologyLine(captions,199)==0 && EndgameView::archaeologyLine(captions,200)==2 &&
          EndgameView::archaeologyLine(captions,400)==3,"DOS ending caption intervals");
    if (argc==2) {
        check(scrp::Vfs::mountDir(argv[1]),"Missing licensed installation");
        std::ifstream source("tests/fixtures/presentation.json");J facts;
        check(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(source),{}),facts),"Missing presentation comparisons");
        {
            Canvas canvas(v);
            clippedFonts(canvas,v,facts["clipping"]);gallery(facts["art"]);speaker(facts["speaker"]);fonts(facts["fonts"]);
            terrain(canvas,v,facts["terrain"]);roster(canvas,v,rules,facts);
            courtTiming(canvas,v,facts["court_timing"]);
        }
        dockFrame(argv[1],facts["dock_frame"]);
        sceneFrames(argv[1],"intro",facts["intro_frames"]);
        sceneFrames(argv[1],"conquerors",facts["conquest_frames"]);
        palaceFrames(argv[1],facts["palace_frames"]);
        audienceFrames(argv[1],facts["court_dialogues"]);
    }
    std::cout<<"Presentation comparisons passed\n";return 0;
} catch (const std::exception& failure) {std::cerr<<failure.what()<<'\n';return 1;}}
