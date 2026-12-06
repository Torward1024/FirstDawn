#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
namespace {
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__)); } while(false)
J read(const char* path) {
    std::ifstream file(path);
    J value;
    CHECK(file && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),value));
    return value;
}
J& field(J& obj,const char* key) {
    for (auto& entry:obj.object) if (entry.first==key) return entry.second;
    throw std::runtime_error(std::string("Missing field ")+key);
}
void erase(J& obj,const char* key) {
    obj.object.erase(std::remove_if(obj.object.begin(),obj.object.end(),[&](const auto& p){return p.first==key;}),obj.object.end());
}
std::string encode(const J& value) {std::string s;CHECK(scrp::Json::stringify(value,s));return s;}
void restore(Game& game,const J& save) {
    std::string error;
    if (!game.restore(save,error)) throw std::runtime_error(error);
}
void order(Game& g,const Command& command) {
    std::string message;
    if (!g.apply(command,message)) throw std::runtime_error(message);
}
const Command lastCapture{Order::Move,6,1,0};
const Command reward{Order::Research,0,0,0,"writing"};

Game lastRival(const Rules& rules,const Limits& limits,const J& script) {
    Game g(rules,limits);
    g.newGame(1);
    std::string error;
    if (!g.scenario(script,error)) throw std::runtime_error(error);
    return g;
}

void requireFrozen(Game& g) {
    const auto saved=encode(g.snapshot());
    std::string message;
    for (const Command& c:{Command{Order::EndTurn},lastCapture,reward,Command{Order::RenameCity,0,0,0,"Test",10}}) {
        CHECK(!g.apply(c,message) && message=="notice.world_conquered");
    }
    CHECK(!g.hasReadyUnit() && !g.turnPending() && encode(g.snapshot())==saved);
    restore(g,g.snapshot());
    CHECK(encode(g.snapshot())==saved);
}

void compareGates(const Rules& rules,const Limits& limits,const J& prototype,const J& cases) {
    for (const auto& row:cases.array) {
        int human=row.at(0).asInt(),victim=row.at(1).asInt(),mask=row.at(2).asInt();
        auto scene=prototype;
        erase(scene,"expect");field(scene,"commands").array.clear();
        auto& setup=field(scene,"setup");
        field(setup,"foreign_knowledge").array.clear();
        auto& units=field(setup,"units").array;units.resize(1);
        auto& cities=field(setup,"cities").array;cities.resize(2);
        field(cities.back(),"owner").number=victim;
        Game g(rules,limits);g.newGame(1,rules.competition.slots.at(size_t(human-1))[0],0,{},std::nullopt,7);
        auto saved=g.snapshot();
        if (!(mask&1)) {
            field(field(saved,"setup"),"campaign_turns").boolean=true;
            J flags;flags.type=J::Type::Number;flags.number=0;
            J barbarian;barbarian.type=J::Type::Bool;barbarian.boolean=false;
            saved.object.emplace_back("dos_tribe_flags",flags);
            saved.object.emplace_back("dos_barbarian_slot_active",barbarian);
        }
        auto& players=field(field(saved,"setup"),"participants").array;
        players.erase(std::remove_if(players.begin(),players.end(),[&](const J& p){return !(mask & (1<<p["slot"].asInt()));}),players.end());
        auto& starters=field(saved,"units").array;
        starters.erase(std::remove_if(starters.begin(),starters.end(),[&](const J& u){return u["owner"].asInt() && !(mask & (1<<u["owner"].asInt()));}),starters.end());
        restore(g,saved);
        std::string error;if (!g.scenario(scene,error)) throw std::runtime_error(error);
        order(g,{Order::Move,1,1,0});
        int survivors=mask&1;
        for (const auto& p:g.participants()) if (!g.eliminated(p.owner)) survivors|=1<<p.slot;
        CHECK(survivors==row.at(3).asInt());
        CHECK(g.gameOver()==bool(row.at(4).asInt()));
        CHECK((g.outcome()==GameOutcome::Conquest)==bool(row.at(5).asInt()));
        restore(g,g.snapshot());
        CHECK(g.gameOver()==bool(row.at(4).asInt()));
    }
}
}

int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));
    Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error) && limits.load(error));
    const auto scene=read("tests/scenarios/conquest.json"),native=read("tests/fixtures/conquest.json");
    compareGates(rules,limits,scene,native["gates"]);
    auto g=lastRival(rules,limits,scene);
    CHECK(g.eliminations().size()==5 && !g.conquestReady() && !g.gameOver());
    const auto before=g.snapshot();
    order(g,lastCapture);
    CHECK(g.conquestChoice() && !g.gameOver() && !g.eliminated(7) && g.turn()==401);
    const auto pending=g.snapshot();
    CHECK(!g.apply({Order::EndTurn},error) && !g.apply({Order::Research,0,0,0,"physics"},error));
    order(g,reward);
    CHECK(g.knownTechnologies().count("writing") && g.outcome()==GameOutcome::Conquest && !g.defeated());
    CHECK(g.turn()==402 && g.year()==1802 && g.conquestScore()==1296);
    requireFrozen(g);
    const auto won=g.snapshot();
    restore(g,pending);order(g,reward);CHECK(encode(g.snapshot())==encode(won));

    // Set up two surviving slots under each competition setting. Keep the selected
    // opponent count independent of the number of rivals that actually placed.
    auto duel=scene;erase(duel,"expect");field(duel,"commands").array.clear();
    auto& dueling=field(duel,"setup");
    auto& army=field(dueling,"units").array;const J attacker=army.back();army={attacker};
    auto& towns=field(dueling,"cities").array;const J home=towns.front(),target=towns.back();towns={home,target};
    field(towns.back(),"owner").number=2;
    for (auto& town:towns) field(town,"y").number=3;
    field(army.front(),"y").number=3;
    field(field(dueling,"foreign_knowledge").array.front(),"owner").number=2;
    auto duelSave=lastRival(rules,limits,duel).snapshot();
    // Each DOS fixture starts a separate campaign at its own turn.
    erase(duelSave,"campaign_history");
    auto& roster=field(field(duelSave,"setup"),"participants").array;
    roster.erase(std::remove_if(roster.begin(),roster.end(),[](const J& p){return p["owner"].asInt()>2;}),roster.end());
    for (const auto& row:native["scores"].array) {
        auto saved=duelSave;
        field(field(saved,"setup"),"competition").number=row.at(2).asInt()+1;
        field(saved,"turn")=row.at(0);field(saved,"year")=row.at(1);
        // Before AD 1 keep all land outside the replacement search band.
        if (row.at(1).asInt()<1) {
            for (auto& tile:field(saved,"tiles").array) tile.array[0].str="ocean";
            for (const auto& city:saved["cities"].array) field(saved,"tiles").array[size_t(city["y"].asInt())*rules.width+city["x"].asInt()].array[0].str="grassland";
            field(saved,"tiles").array[3*rules.width+39].array[0].str="grassland";
            erase(saved,"replacement_sites");
        }
        restore(g,saved);order(g,lastCapture);order(g,reward);
        CHECK(g.outcome()==GameOutcome::Conquest && g.turn()==uint64_t(row.at(3).asInt()));
        CHECK(g.year()==row.at(4).asInt() && g.conquestScore()==uint64_t(row.at(5).asInt()));
    }
    restore(g,won);
    for (int i=0;i<4;++i) {
        auto bad=i==2 ? before : won;
        if (i==0) erase(bad,"outcome");
        if (i==1) field(field(bad,"outcome"),"turn")=scrp::Json::uint64Value(401);
        if (i==2) bad.object.emplace_back("outcome",won["outcome"]);
        if (i==3) field(field(bad,"outcome"),"kind").str="defeat";
        CHECK(!g.restore(bad,error) && encode(g.snapshot())==encode(won));
    }
    auto legacy=won;erase(legacy,"outcome");erase(field(legacy,"rules"),"conquest_victory");
    field(legacy,"turn")=scrp::Json::uint64Value(420);
    restore(g,legacy);CHECK(g.gameOver() && g.turn()==420 && g.conquestScore()==1296);requireFrozen(g);
    field(legacy,"turn")=scrp::Json::uint64Value(401);field(legacy,"year")=scrp::Json::uint64Value(1800);
    restore(g,legacy);CHECK(encode(g.snapshot())==encode(won));
    // Replacement continues the same campaign even with only a founder and no foreign cities.
    auto early=scene;erase(early,"expect");auto& s=field(early,"setup");
    field(s,"turn")=scrp::Json::uint64Value(100);field(s,"year").number=-1000;
    auto earlyGame=lastRival(rules,limits,early);order(earlyGame,lastCapture);order(earlyGame,reward);
    CHECK(!earlyGame.gameOver() && !earlyGame.conquestReady() && earlyGame.snapshot()["replacements"].size()==6);
    // An unattributed starvation callback during an existing round must tick the clock once.
    auto hungry=scene;erase(hungry,"expect");
    auto& dying=field(field(hungry,"setup"),"cities").array.back();
    field(dying,"population").number=1;dying.object.emplace_back("food_deficit",scrp::Json::uint64Value(1));
    auto famine=lastRival(rules,limits,hungry);order(famine,{Order::EndTurn});
    CHECK(famine.outcome()==GameOutcome::Conquest && famine.eliminations().back().captor==-1 && !famine.conquestChoice());
    CHECK(famine.turn()==402 && famine.year()==1802 && famine.conquestScore()==1296);requireFrozen(famine);
    auto siege=before;
    auto& squad=field(siege,"units").array;
    field(squad.back(),"type").str="armor";
    J defender=squad.front();field(defender,"id")=scrp::Json::uint64Value(99);
    field(defender,"owner").number=7;field(defender,"x").number=40;
    squad.push_back(std::move(defender));field(siege,"next_id")=scrp::Json::uint64Value(100);
    field(field(siege,"cities").array.back(),"population")=scrp::Json::uint64Value(1);
    field(siege,"random_state")=scrp::Json::uint64Value(1);
    restore(g,siege);order(g,lastCapture);
    CHECK(g.audience().owner==7);order(g,{Order::Audience,0,7,0,"decline"});order(g,lastCapture);
    CHECK(!g.cityAt(40,20) && !g.conquestChoice() && g.outcome()==GameOutcome::Conquest);
    requireFrozen(g);
    // Wide and mod-capped counters cannot wrap or prevent the final capture.
    auto wide=before;field(wide,"turn")=scrp::Json::uint64Value(UINT64_MAX);
    restore(g,wide);order(g,lastCapture);order(g,reward);CHECK(g.turn()==UINT64_MAX && g.conquestScore()==0);requireFrozen(g);
    auto capped=limits;capped.turns=401;
    auto limited=lastRival(rules,capped,scene);order(limited,lastCapture);order(limited,reward);
    CHECK(limited.turn()==401 && limited.conquestScore()==1296);requireFrozen(limited);
    auto mod=rules.source;auto& policy=field(mod,"conquest_victory");
    field(policy,"enabled").boolean=false;Rules changed;CHECK(changed.parse(mod,error));
    auto sandbox=lastRival(changed,limits,scene);order(sandbox,lastCapture);order(sandbox,reward);
    CHECK(sandbox.conquestReady() && !sandbox.gameOver());order(sandbox,{Order::EndTurn});
    field(policy,"points_lost_per_turn").number=-1;CHECK(!changed.parse(mod,error));
    field(policy,"points_lost_per_turn").number=0;CHECK(changed.parse(mod,error));CHECK(changed.conquestVictory.score(UINT64_MAX,6)==2100);
    g.newGame(1,{},0,{},std::nullopt,1);CHECK(!g.gameOver() && !g.conquestReady());
    std::cout<<"World conquest: "<<native["gates"].size()<<" native masks, 27 native closing rounds and totals, campaign/save boundaries passed\n";
    return 0;
} catch (const std::exception& e) {std::cerr<<"Conquest failure: "<<e.what()<<'\n';return 1;}}
