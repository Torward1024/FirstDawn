#include "game/Game.h"
#include "DevelopmentWorld.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace firstdawn;using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do{++checks;if(!(x))throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));}while(false)
J parse(const char* s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;j.object.emplace_back(key,J{});return j.object.back().second;}
void erase(J& j,const char* key){j.object.erase(std::remove_if(j.object.begin(),j.object.end(),[&](const auto& p){return p.first==key;}),j.object.end());}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
J text(const std::string& value){J j;j.type=J::Type::String;j.str=value;return j;}
J origin(const std::string& id,int owner){auto j=parse("{\"technology\":\"\",\"owner\":null}");field(j,"technology")=text(id);if(owner>=0){auto& v=field(j,"owner");v.type=J::Type::Number;v.number=owner;}return j;}
void roundTrip(const Game& g,const Rules& r,const Limits& l){Game next(r,l);std::string error;CHECK(next.restore(g.snapshot(),error));CHECK(encoded(next.snapshot())==encoded(g.snapshot()));}
void capture(Game& g){std::string error;CHECK(g.apply({Order::Move,1,1,0},error));}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    // Keep the native borrowing oracle independent of the subsequent site search.
    rules.replacementSearch.enabled=false;field(field(rules.source,"replacement_search"),"enabled").boolean=false;
    std::ifstream input("tests/fixtures/discovery_origins.json");J fixture;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(input),{}),fixture));
    auto dev=rules;useDevelopmentWorld(dev);Game prototype(dev,limits);prototype.newGame(1,"romans",0);
    auto base=prototype.snapshot();field(base,"units").array.clear();field(base,"cities").array.clear();field(base,"capital")=scrp::Json::uint64Value(0);
    field(base,"starting_knowledge").array.clear();field(base,"free_advances")=scrp::Json::uint64Value(1);
    // Execute the public acquisition path against native first-discoverer writes.
    for(const auto& row:fixture["grants"].array) {
        const int index=rules.research.offerOrder.at(size_t(row["advance"].asInt()));CHECK(index>=0);
        const auto& tech=rules.technologies[size_t(index)];auto saved=base;
        field(saved,"turn")=row["turn"];auto& known=field(field(saved,"knowledge"),"known").array;known.clear();
        for(const auto& t:rules.technologies) if((!t.repeatable && t.id!=tech.id) || (t.id==tech.id && row["known"].boolean))known.push_back(text(t.id));
        const int previous=row["flags"].asInt()&7,human=row["owner"].asInt();auto& origins=field(saved,"discovery_origins").array;origins.clear();
        if(previous)origins.push_back(origin(tech.id,previous==human ? 0 : previous));
        Game g(dev,limits);if(!g.restore(saved,error))throw std::runtime_error(error+" grant="+encoded(row));
        CHECK(g.apply({Order::Research,0,0,0,tech.id},error)==(!row["known"].boolean || tech.repeatable));
        const int result=row["result"].asInt()&7;const auto actual=g.technologyOrigin(tech.id);
        CHECK(result ? actual && *actual==(result==human ? 0 : result) : !actual);
        CHECK(g.snapshot()["discovery_origins"].size()==size_t(result!=0));roundTrip(g,dev,limits);
    }
    Game native(rules,limits);native.newGame(1,"romans",0);
    const auto scenario=parse(R"({"commands":[],"setup":{"default_terrain":"grassland","turn":401,"year":1800,"government":"anarchy","known_technologies":[],
      "foreign_knowledge":[{"owner":2,"known":[]},{"owner":3,"known":[]}],"discovery_origins":[],
      "diplomatic_contacts":[{"owner":3,"turn":0,"received":true,"defer_turns":16}],
      "units":[{"id":1,"type":"armor","x":9,"y":10,"moves":3},{"id":30,"type":"militia","owner":3,"x":45,"y":30}],
      "cities":[{"id":20,"name":"Target","owner":3,"x":10,"y":10,"population":3,"production":"barracks"},
                {"id":40,"name":"Home","x":5,"y":5,"population":2,"production":"barracks"}]}})");
    for(const auto& row:fixture["borrows"].array) {
        auto script=scenario;auto& setup=field(script,"setup");field(setup,"turn")=row["turn"];field(setup,"random_state")=row["pre_capture_seed"];
        auto& known=field(setup,"known_technologies").array;auto& origins=field(setup,"discovery_origins").array;
        for(const auto& item:row["items"].array) {
            const int index=rules.research.offerOrder.at(size_t(item.at(0).asInt()));CHECK(index>=0);const auto& id=rules.technologies[size_t(index)].id;
            if(item.at(2).boolean)known.push_back(text(id));
            const int source=item.at(1).asInt()&7;
            if(source)origins.push_back(origin(id,source==1 ? 0 : source));
        }
        Game g=native;CHECK(g.scenario(script,error));capture(g);
        CHECK(g.eliminated(3)==(row["turn"].asInt()!=0));CHECK(!g.conquestChoice());
        uint64_t state=0;CHECK(scrp::Json::readUInt64(g.snapshot()["random_state"],state));CHECK(state==uint64_t(row["state"].number));
        for(const auto& item:row["items"].array) {
            const int id=item.at(0).asInt();const auto& name=rules.technologies[size_t(rules.research.offerOrder[size_t(id)])].id;
            const bool borrowed=std::any_of(row["result"].array.begin(),row["result"].array.end(),[&](const auto& value){return value.asInt()==id;});
            CHECK(g.knows(name,3)==borrowed);
        }
        if(g.eliminated(3))CHECK(g.researchAdvanceCount(3)==row["result"].size());
        CHECK(!g.unit(30) || !g.eliminated(3));roundTrip(g,rules,limits);
    }
    // A captured advance retains its first discoverer across the saved human chooser.
    auto pending=scenario;auto& setup=field(pending,"setup");field(setup,"random_state")=scrp::Json::uint64Value(2708534849u);
    field(field(setup,"foreign_knowledge").array[1],"known").array.push_back(text("physics"));
    field(setup,"discovery_origins").array.push_back(origin("physics",3));
    Game g=native;CHECK(g.scenario(pending,error));capture(g);CHECK(g.conquestChoice() && !g.eliminated(3));roundTrip(g,rules,limits);
    Game loaded(rules,limits);CHECK(loaded.restore(g.snapshot(),error));
    CHECK(g.apply({Order::Research,0,0,0,"physics"},error));CHECK(loaded.apply({Order::Research,0,0,0,"physics"},error));
    CHECK(encoded(g.snapshot())==encoded(loaded.snapshot()));CHECK(g.technologyOrigin("physics")==3 && g.technologySource(0,"physics")==3 && g.eliminated(3));roundTrip(g,rules,limits);
    // Borrowing also participates in the original two-owner Great Library grant.
    auto shared=scenario;auto& share=field(shared,"setup");field(share,"random_state")=scrp::Json::uint64Value(2708534849u);
    field(share,"known_technologies").array.push_back(text("physics"));field(share,"discovery_origins").array.push_back(origin("physics",3));
    field(share,"cities").array.push_back(parse("{\"id\":60,\"name\":\"Library\",\"owner\":2,\"x\":30,\"y\":10,\"population\":2,\"buildings\":[\"great_library\"]}"));
    g=native;CHECK(g.scenario(shared,error));capture(g);CHECK(g.knows("physics",3) && g.knows("physics",2));CHECK(g.technologyOrigin("physics")==3);roundTrip(g,rules,limits);
    CHECK(g.apply({Order::EndTurn},error));CHECK(g.knows("physics",3) && g.eliminated(3));roundTrip(g,rules,limits);
    const auto stable=g.snapshot();
    // History alone does not obsolete a wonder: native wonder queries scan knowledge.
    auto world=scenario;auto& ws=field(world,"setup");field(ws,"discovery_origins").array.push_back(origin("electricity",3));
    field(field(ws,"cities").array[1],"buildings")=parse("[\"colossus\"]");
    g=native;CHECK(g.scenario(world,error));CHECK(g.technologyOrigin("electricity")==3);CHECK(g.cityEffect(*g.cityAt(5,5),"trade_bonus")==1);
    field(ws,"known_technologies").array.push_back(text("electricity"));CHECK(g.scenario(world,error));CHECK(g.cityEffect(*g.cityAt(5,5),"trade_bonus")==0);
    // Missing provenance migrates as unknown, never a fabricated first discoverer.
    auto old=stable;erase(old,"discovery_origins");erase(old,"advance_sources");auto& oldKnown=field(old,"foreign_knowledge").array;oldKnown.erase(std::remove_if(oldKnown.begin(),oldKnown.end(),[](const auto& n){return n["owner"].asInt()==3;}),oldKnown.end());CHECK(g.restore(old,error));CHECK(!g.technologyOrigin("physics"));
    auto oldActive=base;field(oldActive,"turn")=scrp::Json::uint64Value(1);field(field(oldActive,"knowledge"),"known")=parse("[\"alphabet\"]");erase(oldActive,"discovery_origins");
    Game migrated(dev,limits);CHECK(migrated.restore(oldActive,error));CHECK(!migrated.technologyOrigin("alphabet"));CHECK(migrated.snapshot()["discovery_origins"].size()==1);roundTrip(migrated,dev,limits);
    auto legacy=native.snapshot();erase(field(legacy,"rules"),"replacement_knowledge");CHECK(g.restore(legacy,error));
    // Unknown origins are skipped without drawing, while a modded bound remains deterministic.
    auto unknown=shared;field(field(unknown,"setup"),"discovery_origins").array[0]=origin("physics",-1);
    g=native;CHECK(g.scenario(unknown,error));capture(g);CHECK(!g.knows("physics",3));
    auto mod=rules;mod.replacementKnowledge.randomRange=1;field(field(mod.source,"replacement_knowledge"),"random_range")=parse("1");
    Game modded(mod,limits);modded.newGame(1,"romans",0);CHECK(modded.scenario(shared,error));capture(modded);CHECK(modded.knows("physics",3));roundTrip(modded,mod,limits);
    auto wide=rules;wide.replacementKnowledge.initialCount=9007199254740993ULL;field(field(wide.source,"replacement_knowledge"),"initial_advance_count")=scrp::Json::uint64Value(wide.replacementKnowledge.initialCount);
    Game exact(wide,limits);exact.newGame(1,"romans",0);CHECK(exact.scenario(shared,error));capture(exact);CHECK(exact.researchAdvanceCount(3)==9007199254740994ULL);roundTrip(exact,wide,limits);
    wide.replacementKnowledge.initialCount=UINT64_MAX;field(field(wide.source,"replacement_knowledge"),"initial_advance_count")=scrp::Json::uint64Value(UINT64_MAX);
    Game overflow(wide,limits);overflow.newGame(1,"romans",0);CHECK(overflow.scenario(shared,error));const auto unchanged=encoded(overflow.snapshot());
    CHECK(!overflow.apply({Order::Move,1,1,0},error));CHECK(encoded(overflow.snapshot())==unchanged);
    // All history/borrow validation is atomic, including dead owners retained by native initialization.
    CHECK(g.restore(stable,error));const auto before=encoded(g.snapshot());
    for(int mode=0;mode<8;++mode) {
        auto bad=stable;auto& origins=field(bad,"discovery_origins").array;
        if(mode==0)origins.push_back(origins.front());
        if(mode==1)field(origins.front(),"technology")=text("missing");
        if(mode==2)field(origins.front(),"owner")=parse("-1");
        if(mode==3)field(origins.front(),"owner")=parse("true");
        if(mode==4)field(origins.front(),"extra")=parse("0");
        if(mode==5)field(origins.front(),"owner")=parse("0");
        if(mode==6)field(field(bad,"knowledge"),"known").array.clear();
        if(mode==7)field(origins.front(),"owner")=parse("99");
        CHECK(!g.restore(bad,error));CHECK(encoded(g.snapshot())==before);
    }
    for(const char* key:{"random_range","winning_value","initial_advance_count"}) {auto bad=rules.source;field(field(bad,"replacement_knowledge"),key)=parse("-1");Rules rejected;CHECK(!rejected.parse(bad,error));}
    g.newGame(2,"romans",0);CHECK(g.snapshot()["discovery_origins"].size()==0);
    std::cout<<"Discovery origins: "<<checks<<" checks, 64 native grants and 64 borrowing loops passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Discovery origins failure: "<<e.what()<<'\n';return 1;}}
