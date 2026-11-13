#include "game/Game.h"
#include "game/WorldReplay.h"
#include "scrp/Vfs.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace firstdawn;
namespace {
using J=scrp::JsonValue;
#define CHECK(v) do { if (!(v)) throw std::runtime_error(std::string(#v)+" at line "+std::to_string(__LINE__)); } while (false)
J parse(const std::string& text) { J j;CHECK(scrp::Json::parse(text,j));return j; }
J read(const char* path) {std::ifstream f(path);CHECK(f);return parse(std::string(std::istreambuf_iterator<char>(f),{}));}
J& field(J& j,const char* name) {
    for (auto& p:j.object) if (p.first==name) return p.second;
    return j.object.emplace_back(name,J{}).second;
}
void erase(J& j,const char* name) {
    j.object.erase(std::remove_if(j.object.begin(),j.object.end(),[&](const auto& p){return p.first==name;}),j.object.end());
}
std::string encoded(const J& j) {std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
uint64_t number(const J& j) {uint64_t n;CHECK(scrp::Json::readUInt64(j,n));return n;}
Game scene(Game g,const J& script) {std::string err;if (!g.scenario(script,err)) throw std::runtime_error(err);return g;}
Game load(Game g,const J& saved) {std::string err;if (!g.restore(saved,err)) throw std::runtime_error(err);return g;}
Game roundTrip(const Game& g) {auto s=g.snapshot();auto copy=load(g,s);CHECK(encoded(copy.snapshot())==encoded(s));return copy;}
void reject(Game& g,const J& bad) {auto before=encoded(g.snapshot());std::string err;CHECK(!g.restore(bad,err));CHECK(encoded(g.snapshot())==before);}
std::string capture(Game& g) {
    std::string msg;if (!g.apply({Order::Move,1,1,0},msg)) throw std::runtime_error(msg);return msg;
}
void tick(Game& g) {std::string msg;if (!g.apply({Order::EndTurn},msg)) throw std::runtime_error(msg);}
void town(J& script,int owner) {
    auto c=parse(R"({"id":200,"name":"Port","owner":2,"x":10,"y":35})");
    field(c,"id")=scrp::Json::uint64Value(200+owner);
    field(c,"owner").number=owner;field(c,"x").number=5*owner;
    field(field(script,"setup"),"cities").array.push_back(std::move(c));
}
void verifyFinance(const Game& base,const J& input,const J& oracle) {
    for (const auto& row:oracle["finance"].array) {
        auto s=input;
        field(field(field(s,"setup"),"foreign_treasuries").array[0],"money")=row.at(0);
        auto g=scene(base,s);
        CHECK(capture(g)=="notice.city_captured_civil_war" && g.civilWars().size()==1);
        CHECK(g.money(2)==number(row.at(6)) && g.money(3)==number(row.at(7)) && g.money()==10+number(row.at(8)));
        CHECK(g.research(2)==number(row.at(9)) && g.government(2)==g.rules().governments.at(size_t(row.at(10).asInt())).id);
        CHECK(g.researchAdvanceCount(2)==g.researchAdvanceCount(3) && g.knows("writing",2) && g.knows("masonry",2));
        CHECK((g.tradeRates(2)==std::array<int,3>{2,4,4}));
        CHECK(g.cityAt(35,20)->owner==2 && g.cityAt(35,20)->buildings.count("palace") && g.cityAt(35,20)->buildings.count("granary"));
        CHECK(g.cityAt(25,20)->owner==3 && g.cityAt(25,20)->buildings.count("palace"));
        CHECK(g.cityAt(20,20)->owner==0 && g.cityAt(20,20)->population==3 && !g.cityAt(20,20)->buildings.count("palace"));
        CHECK(!g.unit(2) && !g.contactDue(2) && g.conquestChoice() && g.turnEvents().back().key=="notice.civil_war");
        if (row.at(0).asInt()!=101) continue;
        auto contact=g.snapshot();field(contact,"turn")=parse("107");CHECK(!load(base,contact).contactDue(2));
        field(contact,"turn")=parse("108");CHECK(load(base,contact).contactDue(2));
        for (const auto& expected:oracle["units"].array) {
            const auto it=std::find_if(g.units().begin(),g.units().end(),[&](const Unit& u){
                return u.owner==expected.at(0).asInt() && u.x==expected.at(1).asInt() && u.y==expected.at(2).asInt() && u.type==expected.at(3).asInt();
            });
            CHECK(it!=g.units().end() && it->home==number(expected.at(4)));
            const int flags=(it->veteran ? 32 : 0)+(it->activity==Activity::Fortified ? 8 : it->activity==Activity::Sentry ? 4 : 0);
            CHECK(flags==expected.at(5).asInt());
        }
        auto replay=roundTrip(g);
        for (auto* game:{&g,&replay}) {
            std::string msg;CHECK(game->apply({Order::Research,0,0,0,"writing"},msg));
            tick(*game);
        }
        CHECK(encoded(g.snapshot())==encoded(replay.snapshot()));
        auto bad=g.snapshot();field(field(bad,"civil_wars").array[0],"parent")=parse("2");reject(g,bad);
        bad=g.snapshot();auto& war=field(bad,"civil_wars").array[0];field(war,"civilization")=war["previous"];reject(g,bad);
    }
}
void verifyIdentities(const Rules& rules,const Limits& limits,const J& input,const J& oracle) {
    for (const auto& row:oracle["identity"].array) {
        const int slot=row.at(0).asInt(),count=row.at(1).asInt(),old=row.at(2).asInt();
        const int parent=slot==3 ? 2 : 3;
        const auto& pair=rules.competition.slots.at(size_t(slot-1));
        Game base(rules,limits);base.newGame(1,"romans",2,"",std::nullopt,count);
        auto s=input;auto& setup=field(s,"setup");
        field(setup,"units").array.resize(1);
        field(setup,"random_state")=row.at(3);
        field(setup,"known_technologies")=parse("[]");field(setup,"foreign_knowledge")=parse("[]");
        field(setup,"discovery_origins")=parse("[]");
        for (auto& c:field(setup,"cities").array) if (c["owner"].asInt()==3) field(c,"owner").number=parent;
        for (int i=2;i<slot;++i) if (i!=parent) town(s,i);
        auto g=scene(base,s);
        if (old) {
            auto saved=g.snapshot();
            for (auto& p:field(field(saved,"setup"),"participants").array) if (p["slot"].asInt()==slot) field(p,"civilization").str=pair[old>=8];
            g=load(base,saved);CHECK(g.participant(slot) && g.participant(slot)->civilization==pair[old>=8]);
        } else CHECK(!g.participant(slot));
        CHECK(capture(g)=="notice.city_captured_civil_war");
        CHECK(g.civilWars().back().owner==slot && g.participant(slot)->civilization==pair[row.at(4).asInt()>=8]);
        // Ordinary capture draws the building-survival group after the split.
        CHECK(number(g.snapshot()["random_state"])==uint32_t(uint32_t(number(row.at(5)))*214013u+2531011u));
        roundTrip(g);
        if (!old) {auto bad=g.snapshot();erase(bad,"civil_wars");reject(g,bad);}
    }
}
void verifyFallback(const Game& base,const J& input) {
    auto s=input;auto& setup=field(s,"setup");field(setup,"units").array.resize(1);
    field(setup,"foreign_knowledge")=parse("[]");
    for(int i:{2,4,5,6,7}) town(s,i);
    auto& target=field(setup,"cities").array[3];field(target,"shields")=scrp::Json::uint64Value(350);
    auto g=scene(base,s);CHECK(!g.civilWarPlan(20));CHECK(capture(g)=="notice.city_captured");
    const auto* palace=g.cityAt(30,20);
    CHECK(g.civilWars().empty() && palace->production=="palace" && palace->shields==350 && !palace->buildings.count("palace"));
    g=roundTrip(g);tick(g);CHECK(g.cityAt(30,20)->buildings.count("palace"));roundTrip(g);
    field(setup,"power_rankings")=parse("[7,6,1,5,4,3,2]");
    g=scene(base,s);capture(g);CHECK(g.cityAt(30,20)->production!="palace");
}
void verifyReactivation(const Game& base,const J& input) {
    auto s=input;auto& setup=field(s,"setup");field(setup,"turn")=parse("401");
    auto& units=field(setup,"units").array;
    units.erase(std::remove_if(units.begin(),units.end(),[](const auto& u){return u["owner"].asInt()==2;}),units.end());
    auto saved=scene(base,s).snapshot();
    for (const char* key:{"foreign_knowledge","foreign_economies","foreign_treasuries","foreign_research","starting_knowledge","foreign_exploration"}) {
        auto& values=field(saved,key).array;
        values.erase(std::remove_if(values.begin(),values.end(),[](const auto& j){return j["owner"].asInt()==2;}),values.end());
    }
    field(saved,"eliminations")=parse(R"([{"owner":2,"captor":0,"turn":400}])");
    auto inactive=load(base,saved);CHECK(inactive.eliminated(2));const auto oldId=inactive.participant(2)->civilization;
    // When only the parent remained, the split revives slot 2. The historical
    // loss cannot end the campaign while this new generation is alive.
    auto finalParent=saved;
    auto& roster=field(field(finalParent,"setup"),"participants").array;
    roster.erase(std::remove_if(roster.begin(),roster.end(),[](const J& p){return p["owner"].asInt()>3;}),roster.end());
    auto campaign=load(base,finalParent);capture(campaign);
    std::string result;CHECK(campaign.apply({Order::Research,0,0,0,"writing"},result));
    CHECK(!campaign.eliminated(2) && !campaign.gameOver() && campaign.civilWars().size()==1);
    campaign=scene(campaign,parse(R"({"commands":[],"setup":{
        "units":[{"id":1,"type":"militia","x":19,"y":20},{"id":2,"type":"militia","x":29,"y":20}],
        "cities":[{"id":100,"name":"Rome","x":5,"y":5},{"id":20,"name":"Parent","owner":3,"x":20,"y":20},{"id":22,"name":"Successor","owner":2,"x":30,"y":20}]}})"));
    capture(campaign);CHECK(campaign.eliminated(3) && !campaign.gameOver());
    roundTrip(campaign);CHECK(campaign.apply({Order::Move,2,1,0},result));
    CHECK(campaign.outcome()==GameOutcome::Conquest && campaign.eliminations().back().generation==1);
    roundTrip(campaign);
    capture(inactive);CHECK(!inactive.eliminated(2) && inactive.eliminations().size()==1 && inactive.civilWars().back().previous==oldId);
    roundTrip(inactive);
    std::string msg;CHECK(inactive.apply({Order::Research,0,0,0,"writing"},msg));
    auto last=parse(R"({"commands":[],"setup":{"units":[{"id":1,"type":"militia","x":19,"y":20}],
        "cities":[{"id":100,"name":"Rome","x":5,"y":5},{"id":20,"name":"Last","owner":2,"x":20,"y":20}]}})");
    inactive=scene(inactive,last);capture(inactive);
    CHECK(inactive.eliminated(2) && inactive.eliminations().size()==2 && inactive.eliminations().back().generation==1);
    roundTrip(inactive);inactive=scene(inactive,s);capture(inactive);
    CHECK(!inactive.eliminated(2) && inactive.civilWars().size()==2 && inactive.participant(2)->civilization==oldId);
    roundTrip(inactive);
    auto prior=parse(R"({"owner":2,"captor":0,"x":2,"y":2,"turn":100,"previous":"","civilization":""})");
    const auto& pair=base.rules().competition.slots[1];
    field(prior,"previous").str=pair[oldId==pair[0]];field(prior,"civilization").str=oldId;
    for (auto& p:field(field(saved,"setup"),"participants").array) if (p["owner"].asInt()==2) {
        field(prior,"x")=p["x"];field(prior,"y")=p["y"];
    }
    field(saved,"replacements")=parse("[]");field(saved,"replacements").array.push_back(prior);
    auto reused=load(base,saved);capture(reused);CHECK(reused.snapshot()["replacements"].size()==1);
    roundTrip(reused);
    auto bad=reused.snapshot();field(field(bad,"eliminations").array[0],"generation")=parse("1");reject(reused,bad);
}
void verifyCargo(const Game& base,const J& input) {
    for (const bool shipFirst:{false,true}) {
        auto s=input;auto& setup=field(s,"setup");field(setup,"tiles")=parse(R"([{"x":32,"y":18,"terrain":"ocean"}])");
        auto ship=parse(R"({"id":12,"owner":3,"type":"trireme","x":32,"y":18,"home":22})");
        auto cargo=parse(R"({"id":11,"owner":3,"type":"settlers","x":32,"y":18,"home":22,"transport":12})");
        if (shipFirst) field(ship,"id")=field(cargo,"transport")=parse("10");
        field(setup,"units").array.push_back(ship);field(setup,"units").array.push_back(cargo);
        auto g=scene(base,s);capture(g);
        const Unit* aboard=nullptr;const Unit* vessel=nullptr;
        for (const auto& u:g.units()) if (u.x==32 && u.y==18) {
            CHECK(u.owner==2);if (u.type==g.rules().unit("settlers")) aboard=&u;else vessel=&u;
        }
        CHECK(vessel && (shipFirst ? !aboard : aboard && aboard->transport==vessel->id));roundTrip(g);
    }
}
void verifyRivalReplay(const Game& base,J input) {
    auto& setup=field(input,"setup");
    field(setup,"units")=parse(R"([{"id":1,"owner":4,"type":"armor","x":19,"y":20,"home":204,"land_destination":{"x":20,"y":20}}])");
    town(input,4);
    auto g=scene(base,input);tick(g);CHECK(g.civilWars().size()==1 && g.cityAt(20,20)->owner==4);
    const auto action=std::find_if(g.worldActions().begin(),g.worldActions().end(),[](const auto& a){return a.kind==WorldActionKind::Capture;});
    CHECK(action!=g.worldActions().end() && action->citiesBefore.size()==5 && action->citiesAfter.size()==5);
    WorldReplay replay;replay.begin(g,0,1,1,true);
    uint64_t time=0;
    while (replay.active() && replay.current()->kind!=WorldActionKind::Capture) replay.advance(++time);
    CHECK(replay.active() && replay.cityAt(35,20)->owner==3 && !replay.cityAt(25,20)->buildings.count("palace"));
    replay.advance(++time);
    CHECK(replay.cityAt(35,20)->owner==2 && replay.cityAt(25,20)->buildings.count("palace"));
    CHECK(std::any_of(g.turnEvents().begin(),g.turnEvents().end(),[](const auto& e){return e.key=="notice.civil_war";}));roundTrip(g);
}
void verifyLimitsAndRazing(const Rules& rules,Limits limits,J input) {
    auto& setup=field(input,"setup");
    field(setup,"money")=scrp::Json::uint64Value(90);limits.money=110;
    Game limited(rules,limits);limited.newGame(1);limited=scene(limited,input);
    const auto before=encoded(limited.snapshot());std::string msg;
    CHECK(!limited.apply({Order::Move,1,1,0},msg) && msg=="notice.money_limit");
    CHECK(encoded(limited.snapshot())==before);
    field(setup,"money")=parse("10");field(field(setup,"cities").array[1],"population")=parse("1");
    auto razed=scene(limited,input);CHECK(capture(razed)=="notice.city_razed_civil_war");
    CHECK(!razed.cityAt(20,20) && razed.civilWars().size()==1);roundTrip(razed);
}
void verifyInheritance(const Game& base,J input) {
    auto g=scene(base,input);auto modern=g.snapshot(),legacy=modern;
    erase(field(legacy,"rules"),"civil_war");
    auto migrated=load(base,legacy);capture(migrated);capture(g);
    CHECK(encoded(migrated.snapshot())==encoded(g.snapshot()));
    const auto wide=UINT64_C(9007199254740993);
    field(field(modern,"foreign_treasuries").array[0],"money")=scrp::Json::uint64Value(wide);
    field(field(modern,"foreign_research").array[0],"future_technologies")=parse("3");
    field(modern,"starting_knowledge").array.push_back(parse(R"({"owner":3,"known":["masonry"]})"));
    g=load(base,modern);capture(g);
    CHECK(g.money(2)==wide/2 && g.money()-10==((wide-wide/2)/6)*4 && g.money(3)==wide-g.money(2)-(g.money()-10));
    CHECK(g.researchAdvanceCount(2)==g.researchAdvanceCount(3));roundTrip(g);
    auto& setup=field(input,"setup");
    field(setup,"known_technologies")=parse(R"(["writing"])");
    field(setup,"foreign_knowledge")=parse(R"([{"owner":3,"known":["masonry"]}])");
    field(setup,"discovery_origins")=parse(R"([{"technology":"writing","owner":3}])");
    field(field(setup,"cities").array[2],"buildings")=parse(R"(["great_library"])");
    for (int seed:{1,8192}) {
        field(setup,"random_state")=scrp::Json::uint64Value(seed);
        g=scene(base,input);CHECK(!g.knows("writing",3));capture(g);
        CHECK(g.knows("writing",3)==(seed==1) && g.knows("writing",2)==g.knows("writing",3));
        roundTrip(g);
    }
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string err;
    if (!rules.load(err) || !limits.load(err)) throw std::runtime_error(err);
    Game base(rules,limits);base.newGame(1,"romans",2);
    auto script=read("tests/scenarios/civil_war.json");
    roundTrip(scene(base,script));field(script,"commands").array.clear();erase(script,"expect");
    const auto reference=read("tests/fixtures/civil_war_execution.json");
    verifyFinance(base,script,reference);verifyIdentities(rules,limits,script,reference);
    verifyFallback(base,script);verifyReactivation(base,script);verifyCargo(base,script);verifyRivalReplay(base,script);
    verifyLimitsAndRazing(rules,limits,script);
    verifyInheritance(base,script);
    std::cout<<"Capital capture, succession history, native transfers and replay passed\n";return 0;
} catch(const std::exception& e) {std::cerr<<"Civil war failure: "<<e.what()<<'\n';return 1;}}
