#include "game/ChoiceMenu.h"
#include "game/CreationStory.h"
#include "game/Startup.h"
#include "game/WorldGeneration.h"
#include "scrp/Vfs.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
namespace fs=std::filesystem;
namespace {
#define CHECK(v) do {if (!(v)) throw std::runtime_error("Startup campaign line "+std::to_string(__LINE__)+": " #v);} while(false)
std::string encoded(const J& value) {std::string result;CHECK(scrp::Json::stringify(value,result));return result;}
J read(const char* file) {J result;CHECK(scrp::Json::parseAsset(file,result));return result;}
J& field(J& node,const char* key) {
    for (auto& entry:node.object) if (entry.first==key) return entry.second;
    throw std::runtime_error(std::string("Missing field: ")+key);
}
std::string terrainDigest(const Rules& r,const GeneratedWorld& world) {
    const char* ids[]={"desert","plains","grassland","forest","hills","mountains","tundra","arctic","swamp","jungle","ocean","river"};
    std::map<int,int> index;for (int i=0;i<12;++i) index.emplace(r.terrain(ids[i]),i);
    uint64_t hash=14695981039346656037ull;
    for (int t:world.terrain) hash=(hash^uint64_t(index.at(t)))*1099511628211ull;
    std::ostringstream result;result<<std::hex<<hash;return result.str();
}
void original(const Rules& rules,const Limits& limits,const J& cases,WorldSettings settings) {
    Game g(rules,limits);
    for (const auto& row:cases["earth"].array) {
        const uint32_t seed=uint32_t(row["seed"].number);
        auto w=generateWorld(rules,seed,settings);
        CHECK(terrainDigest(rules,w)==cases["earth_terrain"].str);
        const auto tribe=[&](int id){return rules.competition.slots.at(size_t(id%8-1)).at(size_t(id/8));};
        const auto id=tribe(row["human"].asInt());const auto count=row["count"].asInt();
        w=prepareCivilizations(rules,seed,std::move(w),id,count,true);
        CHECK(terrainDigest(rules,w)==row["terrain"].str);
        CHECK(w.randomState==uint32_t(row["state"].number));
        CHECK(w.civilizations.size()==row["players"].size());
        for (size_t i=0;i<w.civilizations.size();++i) {
            const auto& actual=w.civilizations[i];const auto& p=row["players"].at(i);
            CHECK(actual.slot==p.at(0).asInt() && actual.civilization==tribe(p.at(1).asInt()));
            CHECK(actual.x==p.at(2).asInt() && actual.y==p.at(3).asInt());
        }
        g.newGame(seed,id,2,"",settings,count,"",true);
        CHECK(g.participants().size()==w.civilizations.size());
    }
    for (int level=0;level<5;++level) {
        std::string message;
        g.newGame(19,"romans",level,"",settings,3,"",true);
        const auto settler=std::find_if(g.units().begin(),g.units().end(),[](const Unit& u){return !u.owner;});
        CHECK(settler!=g.units().end() && g.apply({Order::FoundCity,settler->id,0,0,"Rome"},message));
        CHECK(g.apply({Order::TradeRates,0,0,0},message));
        for (int turn=0;turn<15 && !g.researchPhasePaused();++turn) CHECK(g.apply({Order::EndTurn},message));
        CHECK(g.researchPhasePaused() && g.cityAt(36,19) && !g.researchChoices().empty());
        Game resumed(rules,limits);CHECK(resumed.restore(g.snapshot(),message));
        const auto id=rules.technologies[g.researchChoices().back()].id;
        CHECK(resumed.apply({Order::Research,0,0,0,id},message) && resumed.researchTarget()==id);
    }
}
void syntheticMap(const fs::path& dir,uint8_t color) {
    // Each 81-pixel scanline ends in an invalid color outside the 80-column map.
    std::vector<uint8_t> bytes={'X','0',0,0,81,0,50,0,9};
    uint32_t bits=0;int available=0;
    for (int y=0;y<50;++y) for (int n:{int(color),144,80,0}) {
        bits|=uint32_t(n)<<available;available+=9;
        while (available>=8) {bytes.push_back(uint8_t(bits));bits>>=8;available-=8;}
    }
    if (available) bytes.push_back(uint8_t(bits));
    bytes[2]=uint8_t(bytes.size()-4);bytes[3]=uint8_t((bytes.size()-4)>>8);
    std::ofstream out(dir/"MAP.PIC",std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());CHECK(out.good());
}
void synthetic(const Rules& rules,const Limits& limits,const J& fixture,WorldSettings earth,const fs::path& dir) {
    Game game(rules,limits);game.newGame(73,"romans",4);
    const auto old=encoded(game.snapshot());
    auto reject=[&](WorldSettings s) {
        try {game.newGame(1,"romans",0,"",s);return false;}
        catch (const std::exception&) {return encoded(game.snapshot())==old;}
    };
    CHECK(reject(earth));
    CHECK(scrp::Vfs::mountDir(dir.u8string()));
    syntheticMap(dir,4);CHECK(reject(earth));
    syntheticMap(dir,10);
    auto wide=earth;wide.width=120;wide.height=75;CHECK(reject(wide));
    const auto w=generateWorld(rules,42,earth);CHECK(w.terrain.size()==4000 && w.randomState==42);
    CHECK(std::all_of(w.terrain.begin(),w.terrain.end(),[&](int t){return t==rules.terrain("grassland");}));
    for (size_t i=1;i<fixture["starts"].size();++i) if (i!=8) {
        const auto& id=rules.competition.slots[(i%8)-1][i/8];const auto& point=fixture["starts"].at(i);
        game.newGame(42,id,2,"",earth,7,"",true);
        CHECK(game.participant(0)->x==point.at(0).asInt() && game.participant(0)->y==point.at(1).asInt());
    }
    const auto id=game.customIdentity(93,earth,3);
    game.newGame(93,id,2,"Alexey",earth,3,"Aurorans",true);
    const auto saved=game.snapshot();
    scrp::Vfs::unmountAll();CHECK(scrp::Vfs::mountDir("assets"));
    Game restored(rules,limits);std::string error;
    CHECK(restored.restore(saved,error) && restored.worldSettings().earth && restored.tribeName()=="Aurorans");
    CHECK(encoded(restored.snapshot())==encoded(saved));
    Startup menu;menu.begin(restored,true);menu.selected=2;menu.choose(rules,limits);
    CHECK(menu.world.earth && menu.step==Startup::Step::Difficulty && menu.selected==0);
    CHECK(menu.competition==7 && menu.tribe.empty());
    menu.customIdentity(rules,id);menu.input("123456789012",limits);CHECK(menu.tribe=="12345678901");
    menu.choose(rules,limits);menu.input("abcdefghijklmX",limits);CHECK(menu.leader=="abcdefghijklm");
    menu.moveCaret(-2);menu.eraseCharacter(false);menu.input("X",limits);CHECK(menu.leader=="abcdefghijkX");
}
void presentation() {
    ChoiceMenu m;m.heading={"Choose","one"};for (int i=0;i<30;++i) m.items.push_back("item "+std::to_string(i));
    m.layout(80,64,9,19,true,[](const auto& t){return int(t.size()*4);});
    CHECK(m.line==8 && m.visible<30 && m.rowY(19)<200 && m.hit(m.x+3,m.rowY(19))==19);
    CHECK(m.hit(m.x-1,m.rowY(19))==-1 && m.hit(m.x+3,m.rowY(m.first)-2)==-1);
    CreationStory story;const auto binding=read("data/campaign.json");
    story.load({{"Short caption","A much longer caption for timing."},{"End."}},binding);
    CHECK(story.at(0)->page==0 && story.at(3199)->text=="Short caption" && story.at(3200)->text!="Short caption");
    CHECK(story.at(5600)->page==1 && !story.at(10400));
    auto palette=scrp::diagnosticPalette();for (size_t i=0;i<256;++i) palette[i].r=uint8_t(i);
    CHECK(story.palette(palette,0,233)[146].r==146);
    const auto next=story.palette(palette,0,234);
    auto colony=palette;
    cycleDosPalette(colony,41,47,300,43);
    CHECK(colony[41].r==41);
    cycleDosPalette(colony,41,47,300,44);
    CHECK(colony[41].r==47 && colony[42].r==41);
    auto wide=palette;
    cycleDosPalette(wide,57,79,20,20);
    CHECK(wide[57].r==72 && wide[73].r==73 && wide[79].r==79);
    CHECK(next[0].r==0 && next[146].r==152 && next[153].r==153 && palette[146].r==146);
}
void researchPhase(const Rules& rules,const Limits& limits) {
    std::ifstream in("tests/scenarios/first_research.json");J script;
    CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(in),{}),script));
    for (int level=0;level<5;++level) {
        Game game(rules,limits),loaded(rules,limits);std::string error;
        game.newGame(93,"romans",level,"",{},1,"",true);
        CHECK(game.scenario(script,error));
        const auto mid=game.snapshot();
        CHECK(game.researchPhasePaused() && game.turn()==1 && game.research()==0);
        CHECK((!game.scienceRecommendation().empty())==(level==0));
        CHECK(game.cityAt(16,25)->shields>0 && game.cityAt(20,25)->shields==0);
        const auto firstShields=game.cityAt(16,25)->shields;
        CHECK(loaded.restore(mid,error));
        CHECK(loaded.scienceRecommendation()==game.scienceRecommendation());
        CHECK(!loaded.apply({Order::EndTurn},error) && encoded(loaded.snapshot())==encoded(mid));
        auto corrupt=mid;field(field(field(corrupt,"knowledge"),"city_phase"),"next_slot")=scrp::Json::uint64Value(99);
        CHECK(!loaded.restore(corrupt,error) && encoded(loaded.snapshot())==encoded(mid));
        const auto tech=rules.technologies.at(game.researchChoices().front()).id;
        const auto science=game.cityOutput(3).science;
        CHECK(science>0 && game.apply({Order::Research,0,0,0,tech},error));
        CHECK(loaded.apply({Order::Research,0,0,0,tech},error));
        CHECK(!game.researchPhasePaused() && game.research()==science && game.cityAt(20,25)->shields>0);
        CHECK(game.cityAt(16,25)->shields==firstShields && encoded(loaded.snapshot())==encoded(game.snapshot()));
        auto funded=game.snapshot();field(funded,"research")=scrp::Json::uint64Value(game.researchCost()-1);
        CHECK(game.restore(funded,error) && game.apply({Order::EndTurn},error));
        CHECK(game.knows(tech) && game.researchPhasePaused() && game.research()==0 && game.technologyOrigin(tech)==0);
        CHECK(loaded.restore(game.snapshot(),error));
        const auto next=rules.technologies.at(loaded.researchChoices().front()).id;
        CHECK(loaded.apply({Order::Research,0,0,0,next},error) && loaded.research()>0);
    }
}
void governmentAndHistorian(const Rules& rules,const Limits& limits) {
    std::string error;
    J scenario;
    CHECK(scrp::Json::parse(R"({"setup":{"default_terrain":"grassland","turn":5,
        "known_technologies":[],"foreign_knowledge":[{"owner":2,"known":["the_republic"]}],
        "units":[{"id":1,"type":"settlers","x":12,"y":25}],
        "cities":[{"id":2,"name":"Delhi","x":12,"y":25,"population":8,"production":"militia","buildings":["palace"]},
                  {"id":3,"name":"Ur","owner":2,"x":30,"y":25,"population":2,"production":"militia","buildings":["marketplace"]}],
        "capital":2},"commands":[{"order":"trade_rates","luxury":0,"tax":10}]})",scenario));
    for (int level=0;level<5;++level) {
        Game game(rules,limits);game.newGame(93,"indians",level,"",{},7,"",true);
        if (!game.scenario(scenario,error)) throw std::runtime_error(error);
        auto before=game.snapshot();field(field(before,"setup"),"next_historian")=scrp::Json::uint64Value(6);
        CHECK(game.restore(before,error));
        Game loaded(rules,limits);CHECK(loaded.restore(before,error));
        for (auto* model:{&game,&loaded}) {
            CHECK(model->apply({Order::EndTurn},error));
            CHECK(model->government(2)=="republic");
            CHECK(model->palaceAwards()==1);
            uint64_t next=0;
            CHECK(scrp::Json::readUInt64(model->snapshot()["setup"]["next_historian"],next));
            CHECK(next>=26 && next<66);
            const auto& events=model->turnEvents();
            const auto it=std::find_if(events.begin(),events.end(),[](const auto& e){return e.key=="world.historian";});
            CHECK(it!=events.end());
            const auto visible=std::count_if(it->arguments.begin(),it->arguments.end(),[](const auto& a){return a.first.rfind("rank.",0)==0;});
            const auto living=std::count_if(model->participants().begin(),model->participants().end(),[&](const auto& p){return !model->eliminated(p.owner);});
            CHECK(living>=2 && visible==(level ? 1 : living));
        }
        CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    }
}
void difficultyEvents(const Rules& rules,const Limits& limits,const J& fixture) {
    const auto& policy=rules.campaignDifficulty;
    Game initial(rules,limits);
    initial.newGame(93,"indians",2,"",{},7,"",true);
    for (const auto& row:fixture["wonder_draws"].array) {
        const auto value=[&](size_t i){return row.at(i).asInt();};
        Game g=initial;std::string error;
        J script;CHECK(scrp::Json::parse(R"({
            "setup":{"default_terrain":"grassland","random_state":0,"known_technologies":[],"foreign_knowledge":[{"owner":2,"known":[]}],
            "foreign_economies":[{"owner":2,"government":"despotism","trade_rates":[0,0,10],"unrest":false}],
            "units":[{"id":1,"type":"settlers","x":12,"y":25}],
            "cities":[{"id":2,"name":"Capital","x":12,"y":25,"planning_slot":121,"population":2,"production":"militia"},
                      {"id":3,"name":"Candidate","owner":2,"x":30,"y":25,"planning_slot":1,"population":4,"production":"militia"}]},
            "commands":[]})",script));
        auto saved=g.snapshot();field(field(saved,"setup"),"difficulty").number=value(0);CHECK(g.restore(saved,error));
        auto& setup=field(script,"setup");
        field(setup,"random_state")=scrp::Json::uint64Value(uint64_t(row.at(1).number));
        auto& towns=field(setup,"cities").array;
        field(towns[1],"population")=scrp::Json::uint64Value(value(2));
        field(towns[1],"planning_slot")=scrp::Json::uint64Value(value(3));
        auto& rivals=field(field(setup,"foreign_knowledge").array[0],"known").array;
        auto& human=field(setup,"known_technologies").array;
        const auto string=[](const std::string& id){J item;item.type=J::Type::String;item.str=id;return item;};
        const uint32_t first=uint32_t(row.at(1).number)*214013u+2531011u;
        const auto sample=((first>>16)&32767u)*policy.wonderDraws.size()/32768;
        std::set<std::string> knowledge;
        for (int index:{policy.wonderDraws[sample].second,policy.specialWonder}) {
            const auto& tech=rules.buildings[size_t(index)].required;
            knowledge.insert(tech.begin(),tech.end());
        }
        if (value(5)) knowledge.insert(policy.specialAdvance);else knowledge.erase(policy.specialAdvance);
        for (const auto& id:knowledge) rivals.push_back(string(id));
        if (value(4)) human.push_back(string(policy.specialAdvance));
        field(field(setup,"foreign_economies").array[0],"unrest").boolean=value(6)!=0;
        if (value(7)) {
            const auto& project=rules.buildings[size_t(policy.wonderDraws.at(size_t(value(7)-1)).second)];
            field(towns[0],"production")=string(project.id);
            towns[0].object.emplace_back("shields",scrp::Json::uint64Value(17));
            for (const auto& t:project.required) human.push_back(string(t));
        }
        if (!g.scenario(script,error)) throw std::runtime_error("Wonder fixture level "+std::to_string(value(0))+", project "+std::to_string(value(7))+": "+error);
        CHECK(g.apply({Order::EndTurn},error));
        const int winner=value(9);
        if (winner && winner==value(7)) {
            auto news=std::find_if(g.turnEvents().begin(),g.turnEvents().end(),[](const auto& e){return e.key=="world.rival_wonder";});
            CHECK(news!=g.turnEvents().end());
            const auto review=std::find_if(news+1,g.turnEvents().end(),[](const auto& e){return e.key=="world.wonder_lost";});
            CHECK(review!=g.turnEvents().end() && review->focus==std::make_optional(std::make_pair(12,25)));
            Game reloaded(rules,limits);CHECK(reloaded.restore(g.snapshot(),error));
            CHECK(reloaded.needsProductionChoice(2));
            const auto stored=reloaded.cities().front().shields;CHECK(stored>=17);
            CHECK(reloaded.apply({Order::Production,0,0,0,"settlers",2},error));
            CHECK(reloaded.cities().front().shields==stored && !reloaded.needsProductionChoice(2));
        }
        for (size_t i=0;i<policy.wonderDraws.size();++i) {
            const auto& id=rules.buildings[size_t(policy.wonderDraws[i].second)].id;
            if (g.hasWonder(id,2)!=(int(i+1)==winner))
                throw std::runtime_error("Unexpected wonder "+id+" on level "+std::to_string(value(0))+" with project "+std::to_string(value(7)));
        }
    }
}
}
int main(int argc,char** argv) {
    const auto tmp=fs::temp_directory_path()/("firstdawn-startup-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        CHECK(scrp::Vfs::mountDir("assets"));CHECK(scrp::Vfs::mountDir("tests/fixtures"));
        Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
        const auto fixture=read("startup_campaign.json");WorldSettings earth;earth.earth=true;
        if (argc==2) {CHECK(scrp::Vfs::mountDir(argv[1]));original(rules,limits,fixture,earth);}
        else {fs::create_directories(tmp);synthetic(rules,limits,fixture,earth,tmp);presentation();researchPhase(rules,limits);
            difficultyEvents(rules,limits,fixture);governmentAndHistorian(rules,limits);fs::remove_all(tmp);}
        std::cout<<"Startup campaign comparisons passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
