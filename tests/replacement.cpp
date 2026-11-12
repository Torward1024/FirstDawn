#include "game/Game.h"
#include "game/WorldReplay.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace firstdawn;using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do{++checks;if(!(x))throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));}while(false)
J parse(const char* s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;j.object.emplace_back(key,J{});return j.object.back().second;}
void erase(J& j,const char* key){j.object.erase(std::remove_if(j.object.begin(),j.object.end(),[&](const auto& p){return p.first==key;}),j.object.end());}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
uint64_t wide(const J& j){uint64_t n=0;CHECK(scrp::Json::readUInt64(j,n));return n;}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    std::ifstream input("tests/fixtures/replacement_search.json");J fixture;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(input),{}),fixture));
    for(const auto& row:fixture.array) {
        std::vector<int> terrain(4000,rules.terrain("grassland"));WorldSites sites;
        sites.quality.assign(4000,row["quality"].asInt());sites.region.resize(4000);
        for(const auto& n:row["counts"].array)sites.siteCounts.push_back(size_t(n.asInt()));
        for(int y=0;y<50;++y)for(int x=0;x<80;++x) {
            const size_t i=size_t(y)*80+x;sites.region[i]=size_t(x/40);
            if(row["land"].asString()=="none" || (row["land"].asString()=="point" && (x!=row["point"].at(0).asInt() || y!=row["point"].at(1).asInt())))terrain[i]=rules.terrain("ocean");
        }
        std::vector<std::array<int,2>> cities;for(const auto& c:row["cities"].array)cities.push_back({c.at(0).asInt(),c.at(1).asInt()});
        auto state=uint32_t(wide(row["state"]));const auto& expected=row["expected"];
        const auto r=findReplacementSite(rules,uint32_t(row["seed"].asInt()),terrain,sites,cities,wide(row["turn"]),row["year"].asInt(),state);
        CHECK(r.x==expected["x"].asInt() && r.y==expected["y"].asInt() && r.attempts==wide(expected["attempts"]));
        CHECK(state==wide(expected["state"]));
        const bool success=r.found && !row["used"].boolean && !permanentRivalLoss(rules.rivalElimination,wide(row["turn"]),row["difficulty"].asInt(),false,false,false);
        CHECK(success==expected["success"].boolean);
        CHECK((row["identity"].asInt()^(success ? 8 : 0))==expected["identity"].asInt());
    }
    auto large=rules;large.width=160;large.height=100;
    std::vector<int> expanded(16000,rules.terrain("grassland"));WorldSites expandedSites;
    expandedSites.quality.assign(16000,0);expandedSites.region.assign(16000,0);expandedSites.siteCounts={0};
    uint32_t expandedState=7;const auto expandedStart=findReplacementSite(large,13,expanded,expandedSites,{},UINT64_MAX,-1,expandedState);
    CHECK(expandedStart.found && expandedStart.attempts>=384 && expandedStart.x>=8 && expandedStart.x<152 && expandedStart.y>=8 && expandedStart.y<92);
    const auto script=parse(R"({"commands":[],"setup":{"default_terrain":"grassland","turn":100,"year":-1000,"government":"anarchy","known_technologies":[],
      "foreign_knowledge":[{"owner":3,"known":[]}],"foreign_treasuries":[{"owner":3,"money":333}],
      "foreign_exploration":[{"owner":3,"cells":[0,1,100]}],"peace_treaties":[[2,3]],
      "units":[{"id":1,"type":"armor","x":9,"y":10},{"id":30,"type":"militia","owner":3,"x":45,"y":30},{"id":31,"type":"settlers","owner":3,"x":47,"y":30,"activity":"sentry"}],
      "cities":[{"id":20,"name":"Target","owner":3,"x":10,"y":10,"population":3,"production":"barracks"},{"id":40,"name":"Home","x":5,"y":5,"population":2,"production":"barracks"}]}})");
    Game prototype(rules,limits);prototype.newGame(1);
    auto setup=[&](const J& s){auto g=prototype;if(!g.scenario(s,error))throw std::runtime_error(error);++checks;return g;};
    auto capture=[&](Game& g){if(!g.apply({Order::Move,1,1,0},error))throw std::runtime_error(error);++checks;};
    auto roundTrip=[&](const Game& g){Game next(rules,limits);if(!next.restore(g.snapshot(),error))throw std::runtime_error(error);CHECK(encoded(next.snapshot())==encoded(g.snapshot()));return next;};
    auto g=setup(script);const auto previous=g.participant(3)->civilization;capture(g);
    CHECK(!g.eliminated(3) && !g.unit(30) && !g.unit(31));CHECK(g.participant(3)->civilization!=previous && g.money(3)==0 && g.researchAdvanceCount(3)==1);
    CHECK(std::count_if(g.units().begin(),g.units().end(),[](const Unit& u){return u.owner==3;})==1);
    const auto saved=g.snapshot();CHECK(saved["replacements"].size()==1 && saved["replacements"].at(0)["previous"].asString()==previous);
    const auto settler=*std::find_if(g.units().begin(),g.units().end(),[](const Unit& u){return u.owner==3;});
    CHECK(rules.units[size_t(settler.type)].foundCity && !settler.home && settler.activity==Activity::Active);
    CHECK(settler.x==g.participant(3)->x && settler.y==g.participant(3)->y && !g.canMeet(3));
    auto loaded=roundTrip(g);CHECK(g.apply({Order::EndTurn},error));CHECK(loaded.apply({Order::EndTurn},error));CHECK(encoded(g.snapshot())==encoded(loaded.snapshot()));
    // The paired variant can appear once; a second loss is permanent, even early.
    auto again=roundTrip(setup(script));capture(again);CHECK(again.scenario(script,error));capture(again);
    CHECK(again.eliminated(3) && again.snapshot()["eliminations"].at(0)["reason"].asString()=="variant_used");roundTrip(again);
    // After AD 0 this single occupied continent offers no replacement site.
    auto ad=script;field(field(ad,"setup"),"year")=parse("1");auto failed=setup(ad);capture(failed);
    CHECK(failed.eliminated(3) && failed.snapshot()["eliminations"].at(0)["reason"].asString()=="no_site");roundTrip(failed);
    auto late=script;field(field(late,"setup"),"turn")=parse("401");auto expired=setup(late);capture(expired);CHECK(expired.eliminated(3) && !expired.snapshot().contains("replacements"));roundTrip(expired);
    auto small=script;field(field(field(small,"setup"),"cities").array[0],"population")=parse("1");
    field(field(small,"setup"),"units").array.push_back(parse("{\"id\":2,\"type\":\"militia\",\"owner\":3,\"home\":20,\"x\":10,\"y\":10}"));
    field(field(small,"setup"),"diplomatic_contacts")=parse("[{\"owner\":3,\"turn\":100,\"received\":true,\"defer_turns\":16}]");
    auto battle=setup(small);capture(battle);CHECK(!battle.cityAt(10,10) && !battle.eliminated(3) && battle.snapshot()["replacements"].size()==1);
    CHECK(std::any_of(battle.noticeArguments().begin(),battle.noticeArguments().end(),[](const auto& p){return p.first=="count" && p.second=="3";}));roundTrip(battle);
    // Capture choice delays cleanup and candidate RNG; reload resumes identically.
    auto choice=script;field(field(choice,"setup"),"foreign_knowledge")=parse("[{\"owner\":3,\"known\":[\"physics\"]}]");
    auto pending=setup(choice);capture(pending);CHECK(pending.conquestChoice() && pending.unit(31) && pending.snapshot().contains("pending_elimination"));
    auto resumed=roundTrip(pending);CHECK(pending.apply({Order::Research,0,0,0,"physics"},error));CHECK(resumed.apply({Order::Research,0,0,0,"physics"},error));CHECK(encoded(pending.snapshot())==encoded(resumed.snapshot()));CHECK(!pending.eliminated(3));roundTrip(pending);
    // Successful spawning overwrites the borrowed-advance count, not knowledge.
    auto educated=script;J all=parse("[]"),origins=parse("[]");
    for(const auto& tech:rules.technologies) if(!tech.repeatable) {
        J id;id.type=J::Type::String;id.str=tech.id;all.array.push_back(id);
        auto origin=parse("{\"technology\":\"\",\"owner\":2}");field(origin,"technology")=id;origins.array.push_back(origin);
    }
    field(field(educated,"setup"),"known_technologies")=all;field(field(educated,"setup"),"discovery_origins")=origins;
    auto borrowed=setup(educated);capture(borrowed);CHECK(!borrowed.eliminated(3) && borrowed.researchAdvanceCount(3)==1);
    CHECK(!borrowed.snapshot()["starting_knowledge"].array.empty());roundTrip(borrowed);
    auto wideIds=setup(script).snapshot();field(wideIds,"next_id")=scrp::Json::uint64Value(9007199254740995ULL);
    CHECK(loaded.restore(wideIds,error));capture(loaded);CHECK(loaded.unit(9007199254740995ULL) && loaded.unit(9007199254740995ULL)->owner==3);roundTrip(loaded);
    auto overflow=setup(script).snapshot();field(overflow,"next_id")=scrp::Json::uint64Value(UINT64_MAX);
    CHECK(loaded.restore(overflow,error));const auto beforeOverflow=encoded(loaded.snapshot());CHECK(!loaded.apply({Order::Move,1,1,0},error));CHECK(encoded(loaded.snapshot())==beforeOverflow);
    // Rival capture pauses at contact after committing the new unit. Replay must
    // hide that addition until the same action removes the previous civilization.
    auto replay=script;auto& rs=field(replay,"setup");field(rs,"peace_treaties")=parse("[]");
    field(rs,"units")=parse("[{\"id\":1,\"type\":\"militia\",\"x\":11,\"y\":11},{\"id\":10,\"type\":\"armor\",\"owner\":2,\"home\":40,\"x\":9,\"y\":10},{\"id\":30,\"type\":\"militia\",\"owner\":3,\"x\":45,\"y\":30},{\"id\":31,\"type\":\"settlers\",\"owner\":3,\"x\":47,\"y\":30,\"activity\":\"sentry\"}]");
    field(field(rs,"cities").array[1],"owner")=parse("2");auto stopped=setup(replay);CHECK(stopped.apply({Order::EndTurn},error));
    CHECK(stopped.turnPending() && !stopped.eliminated(3) && stopped.audience().owner==2 && stopped.snapshot()["replacements"].size()==1);
    EntityId spawned=0;for(const auto& u:stopped.units())if(u.owner==3)spawned=u.id;CHECK(spawned);
    WorldReplay frames;frames.begin(stopped,100,100,100,true);
    CHECK(std::none_of(frames.units().begin(),frames.units().end(),[&](const auto& u){return u.id==spawned;}));
    for(uint64_t tick=100;frames.active();tick+=100)frames.advance(tick);
    CHECK(frames.units().size()==stopped.units().size() && std::any_of(frames.units().begin(),frames.units().end(),[&](const auto& u){return u.id==spawned;}));
    auto contact=roundTrip(stopped);CHECK(stopped.apply({Order::Audience,0,2,0,"decline"},error));CHECK(contact.apply({Order::Audience,0,2,0,"decline"},error));CHECK(encoded(stopped.snapshot())==encoded(contact.snapshot()));
    // Cache is saved independently of later terrain edits, with strict atomic validation.
    auto changed=saved;field(changed,"tiles").array[0].array[0]=parse("\"ocean\"");
    CHECK(loaded.restore(changed,error));CHECK(encoded(loaded.snapshot()["replacement_sites"])==encoded(saved["replacement_sites"]));roundTrip(loaded);
    // Use a legacy cache omission instead of changing unrelated terrain improvements.
    auto legacy=saved;erase(legacy,"replacement_sites");CHECK(loaded.restore(legacy,error));CHECK(loaded.snapshot().contains("replacement_sites"));roundTrip(loaded);
    auto oldPolicy=saved;erase(field(oldPolicy,"rules"),"replacement_search");CHECK(loaded.restore(oldPolicy,error));roundTrip(loaded);
    const auto stable=encoded(loaded.snapshot());
    for(int mode=0;mode<7;++mode) {
        auto bad=saved;
        if(mode==0)field(field(bad,"replacement_sites"),"cells").array.pop_back();
        if(mode==1)field(field(bad,"replacement_sites"),"cells").array[0].array[1]=parse("9999999");
        if(mode==2)field(bad,"replacements").array.push_back(bad["replacements"].at(0));
        if(mode==3)field(field(bad,"replacements").array[0],"civilization")=parse("\"romans\"");
        if(mode==4)field(field(bad,"replacements").array[0],"turn")=parse("0");
        if(mode==5)field(field(bad,"replacements").array[0],"owner")=parse("0");
        if(mode==6)field(field(bad,"replacements").array[0],"previous")=bad["replacements"].at(0)["civilization"];
        CHECK(!loaded.restore(bad,error));CHECK(encoded(loaded.snapshot())==stable);
    }
    // A mod may assign zero quality to eligible land. Its positive site count
    // must survive reload independently of the quality values.
    auto zeroRules=rules;zeroRules.generation.start.qualityBase=0;zeroRules.generation.start.qualityDivisor=32767;
    auto& finalization=field(field(zeroRules.source,"generator"),"finalization");field(finalization,"quality_base")=parse("0");field(finalization,"quality_divisor")=parse("32767");
    Game zero(zeroRules,limits);zero.newGame(1);CHECK(zero.scenario(script,error));capture(zero);CHECK(!zero.eliminated(3));
    const auto zeroSaved=zero.snapshot();Game zeroReload(zeroRules,limits);CHECK(zeroReload.restore(zeroSaved,error));CHECK(encoded(zeroReload.snapshot())==encoded(zeroSaved));
    for(const auto& cell:zeroSaved["replacement_sites"]["cells"].array)CHECK(cell.at(0).asInt()==0);
    const auto& counts=zeroSaved["replacement_sites"]["site_counts"].array;
    CHECK(std::any_of(counts.begin(),counts.end(),[](const J& n){return n.asInt()>0;}));
    for(const auto* key:{"turn_relaxation","empty_continent_after_year","money"}) {
        auto source=rules.source;field(field(source,"replacement_search"),key)=parse("-1000001");Rules rejected;CHECK(!rejected.parse(source,error));
    }
    std::cout<<"Replacement: "<<checks<<" checks; "<<fixture.size()<<" native search/gate cases passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Replacement failure: "<<e.what()<<'\n';return 1;}}
