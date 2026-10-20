#include "DevelopmentWorld.h"
#include "game/Game.h"
#include "LegacyRules.h"
#include "game/TurnFlow.h"
#include "data/Visuals.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <filesystem>
#include <chrono>
#include <iostream>
#include <fstream>
#include <stdexcept>

namespace {
using namespace firstdawn;
using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do { ++checks;if (!(x)) throw std::runtime_error(#x); } while(false)
J& field(J& node,const char* name) {
    for (auto& item:node.object) if (item.first==name) return item.second;
    throw std::runtime_error(name);
}
void erase(J& node,const char* name) {
    node.object.erase(std::remove_if(node.object.begin(),node.object.end(),[&](const auto& item){return item.first==name;}),node.object.end());
}
std::string encoded(const J& value) {
    std::string text,error;CHECK(scrp::Json::stringify(value,text,&error));return text;
}
void preResearch(J& save) {
    auto& rules=field(save,"rules");legacyEngineering(rules);
    erase(rules,"civilizations");erase(rules,"default_civilization");erase(save,"civilization");
    erase(rules,"technologies");erase(rules,"research");erase(rules,"buildings");
    for (const auto* key:{"governments","default_government","policies","calendar","combat","capture"}) erase(rules,key);
    for (auto& t:field(rules,"terrains").array) {
        erase(t,"defense_percent");erase(t,"shield_pattern");
        if (t["id"].asString()=="grassland" || t["id"].asString()=="river")
            { auto& value=field(field(t,"yield"),"shields");value.type=J::Type::Number;value.number=0; }
    }
    for (const auto* key:{"railroad_turns","fortress_turns","bridge_technology","railroad_technology","fortress_technology"}) erase(field(rules,"improvements"),key);
    for (const auto* key:{"capital","government","year","random_state","future_technologies","research_catchup","spaceship","built_wonders","foreign_knowledge"}) erase(save,key);
    auto& units=field(rules,"units").array;
    units.erase(std::remove_if(units.begin(),units.end(),[](const J& u){return u["id"].asString()!="settlers" && u["id"].asString()!="militia";}),units.end());
    for (auto& u:units) for (const auto* key:{"requires","obsolete_by","domain","attack","defense","fuel_turns","transport_capacity","ability","requires_wonders","military_support","ignores_walls","submarine","carrier","trireme","intercepts_air","attack_exhausts_movement"}) erase(u,key);
    erase(field(field(rules,"cities"),"economy"),"trade_rates");
    erase(save,"knowledge");erase(save,"trade_rates");
    for (auto& c:field(save,"cities").array) erase(c,"buildings");
}
J& cell(J& save,const Rules& rules,int dx=0,int dy=0) {
    return field(save,"tiles").array[size_t(rules.startY+dy)*rules.width+rules.startX+dx];
}
J flat(Game& game,const Rules& rules,const char* terrain="grassland") {
    game.newGame(1);auto save=game.snapshot();
    for (auto& tile:field(save,"tiles").array) {
        tile.array[0].str=terrain;for (size_t i=2;i<5;++i) tile.array[i].number=0;
    }
    CHECK(save["units"].array[0]["x"].asInt()==rules.startX);return save;
}
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));std::string error;
        Rules rules;Limits limits;Visuals visuals;
        CHECK(rules.load(error));useDevelopmentWorld(rules);CHECK(limits.load(error));CHECK(visuals.load(rules,error));
        CHECK(rules.terrains[size_t(rules.terrain("hills"))].work[2].turns==10);
        CHECK(rules.terrains[size_t(rules.terrain("plains"))].work[2].turns==15);
        CHECK(visuals.improvements.irrigation.source.x==64 && visuals.improvements.mine.source.x==80);
        CHECK(visuals.improvements.roads[4].source.x==16 && visuals.improvements.roads[1].source.x==32);
        Game game(rules,limits),restored(rules,limits);
        auto save=flat(game,rules);CHECK(game.restore(save,error));
        J config;CHECK(scrp::Json::parse(R"({"confirm_end_of_turn":false})",config));
        TurnFlow flow;CHECK(flow.configure(config,error));
        auto dispatch=[&](Command command) {
            const bool ready=game.hasReadyUnit();const bool accepted=game.apply(command,error);
            flow.observe(command.order,accepted,ready,game);return accepted;
        };
        CHECK(dispatch({Order::Road,1}));CHECK(flow.shouldAdvance(game,false));CHECK(!flow.shouldAdvance(game,true));
        CHECK(game.unit(1)->activity==Activity::Working && game.unit(1)->workRemaining==1);
        CHECK(!game.tile(rules.startX,rules.startY)->road && !game.hasReadyUnit());
        City referenceCity;referenceCity.x=rules.startX;referenceCity.y=rules.startY;CHECK(!game.hasGarrison(referenceCity));
        CHECK(!game.apply({Order::Move,1,1,0},error));CHECK(error=="notice.unit_inactive");
        const auto pending=game.snapshot();CHECK(restored.restore(pending,error));
        CHECK(encoded(pending)==encoded(restored.snapshot()));
        CHECK(dispatch({Order::EndTurn}));CHECK(game.turn()==1 && game.tile(rules.startX,rules.startY)->road);
        CHECK(game.unit(1)->activity==Activity::Active && game.unit(1)->moves==0);
        CHECK(!flow.shouldAdvance(game,false));CHECK(game.turnEvents().back().key=="notice.work_complete");
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.unit(1)->moves==3);
        const auto complete=encoded(game.snapshot());CHECK(!game.apply({Order::Road,1},error));
        CHECK(error=="notice.work_exists" && complete==encoded(game.snapshot()));
        CHECK(game.tileYield(rules.startX,rules.startY)[2]==1);

        // Road travel needs both endpoints and supports diagonals/world wrapping.
        save=flat(game,rules);
        for (int x=0;x<4;++x) cell(save,rules,x).array[2].number=1;
        CHECK(game.restore(save,error));
        for (int n=0;n<3;++n) CHECK(game.apply({Order::Move,1,1,0},error));
        CHECK(game.unit(1)->x==rules.startX+3 && game.unit(1)->moves==0);
        save=flat(game,rules);cell(save,rules).array[2].number=cell(save,rules,1,1).array[2].number=1;
        CHECK(game.restore(save,error));CHECK(game.apply({Order::Move,1,1,1},error));CHECK(game.unit(1)->moves==2);
        CHECK(game.apply({Order::Move,1,1,0},error));CHECK(game.unit(1)->moves==0 && game.unit(1)->x==rules.startX+1);
        save=flat(game,rules);field(field(save,"units").array[0],"x").number=rules.width-1;
        field(save,"tiles").array[size_t(rules.startY)*rules.width].array[2].number=1;
        field(save,"tiles").array[size_t(rules.startY)*rules.width+rules.width-1].array[2].number=1;
        CHECK(game.restore(save,error));CHECK(game.apply({Order::Move,1,1,0},error));CHECK(game.unit(1)->x==0 && game.unit(1)->moves==2);

        save=flat(game,rules);CHECK(game.restore(save,error));const auto dry=encoded(game.snapshot());
        CHECK(!game.apply({Order::Irrigate,1},error));CHECK(error=="notice.no_water" && encoded(game.snapshot())==dry);
        cell(save,rules,1,1).array[0].str="ocean";CHECK(game.restore(save,error));CHECK(!game.irrigationWater(rules.startX,rules.startY));
        cell(save,rules,1).array[0].str="ocean";CHECK(game.restore(save,error));CHECK(game.irrigationWater(rules.startX,rules.startY));
        CHECK(game.apply({Order::Irrigate,1},error));CHECK(game.unit(1)->workRemaining==4);
        for (int n=0;n<3;++n) CHECK(game.apply({Order::EndTurn},error));
        CHECK(!game.tile(rules.startX,rules.startY)->irrigation && game.unit(1)->workRemaining==1);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.tile(rules.startX,rules.startY)->irrigation);
        CHECK(game.unit(1)->moves==0 && game.tileYield(rules.startX,rules.startY)[0]==2); // despotism penalty after the bonus
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.unit(1)->moves==3);
        save=flat(game,rules,"plains");cell(save,rules,-1).array[0].str="river";CHECK(game.restore(save,error));
        CHECK(game.apply({Order::Irrigate,1},error));
        for (int n=0;n<4;++n) CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.tileYield(rules.startX,rules.startY)[0]==2);
        CHECK(game.irrigationWater(rules.startX+1,rules.startY)); // irrigation carries the chain

        // Mines and irrigation exclude each other; conversion preserves roads.
        save=flat(game,rules,"desert");cell(save,rules).array[3].number=1;CHECK(game.restore(save,error));
        CHECK(game.apply({Order::Mine,1},error));
        for (int n=0;n<4;++n) CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.tile(rules.startX,rules.startY)->mine && !game.tile(rules.startX,rules.startY)->irrigation);
        CHECK(game.tileYield(rules.startX,rules.startY)[1]==2);
        save=flat(game,rules,"hills");CHECK(game.restore(save,error));CHECK(game.apply({Order::Mine,1},error));
        CHECK(game.unit(1)->workRemaining==9);CHECK(restored.restore(game.snapshot(),error));
        for (int n=0;n<9;++n) CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.tile(rules.startX,rules.startY)->mine);
        const auto baseShield=rules.terrains[size_t(rules.terrain("hills"))].yield[1];
        CHECK(game.tileYield(rules.startX,rules.startY)[1]==baseShield+2);
        for (const auto terrain:{"grassland","plains","swamp","jungle"}) {
            save=flat(game,rules,terrain);cell(save,rules).array[2].number=1;CHECK(game.restore(save,error));
            CHECK(game.apply({Order::Mine,1},error));const auto remaining=game.unit(1)->workRemaining;
            for (uint64_t n=0;n<remaining;++n) CHECK(game.apply({Order::EndTurn},error));
            const auto* t=game.tile(rules.startX,rules.startY);
            CHECK(t->terrain==rules.terrain("forest") && t->road && !t->mine && !t->irrigation);
        }
        for (const auto terrain:{"forest","swamp","jungle"}) {
            save=flat(game,rules,terrain);CHECK(game.restore(save,error));
            CHECK(game.apply({Order::Irrigate,1},error)); // clearing terrain does not require water
            const auto remaining=game.unit(1)->workRemaining;
            for (uint64_t n=0;n<remaining;++n) CHECK(game.apply({Order::EndTurn},error));
            const auto* t=game.tile(rules.startX,rules.startY);
            CHECK(t->terrain==rules.terrain(std::string(terrain)=="forest" ? "plains" : "grassland") && !t->irrigation);
        }

        save=flat(game,rules,"river");CHECK(game.restore(save,error));CHECK(!game.apply({Order::Road,1},error));
        CHECK(error=="notice.work_technology");CHECK(game.irrigationWater(rules.startX,rules.startY));
        CHECK(game.apply({Order::Irrigate,1},error));
        save=flat(game,rules,"mountains");CHECK(game.restore(save,error));CHECK(!game.apply({Order::Irrigate,1},error));
        field(field(save,"units").array[0],"type").str="militia";CHECK(game.restore(save,error));
        CHECK(!game.apply({Order::Mine,1},error));CHECK(error=="notice.not_worker");
        save=flat(game,rules,"hills");CHECK(game.restore(save,error));CHECK(game.apply({Order::Mine,1},error));
        CHECK(game.apply({Order::Activate,1},error));CHECK(game.unit(1)->work==Work::None && game.unit(1)->moves==0);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.apply({Order::Mine,1},error));CHECK(game.unit(1)->workRemaining==9);

        // Multiple independent workers cannot apply a completed bonus twice.
        save=flat(game,rules);auto extra=field(save,"units").array[0];field(extra,"id")=scrp::Json::uint64Value(2);
        field(save,"units").array.push_back(extra);field(save,"next_id")=scrp::Json::uint64Value(3);
        CHECK(game.restore(save,error));CHECK(game.apply({Order::Road,1},error));CHECK(game.apply({Order::Road,2},error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.turnEvents().size()==1 && game.tileYield(rules.startX,rules.startY)[2]==1);
        CHECK(game.unit(1)->work==Work::None && game.unit(2)->work==Work::None);
        CHECK(restored.restore(game.snapshot(),error));

        save=flat(game,rules);CHECK(game.restore(save,error));CHECK(game.apply({Order::FoundCity,1,0,0,"Rome"},error));
        const auto* center=game.tile(rules.startX,rules.startY);CHECK(center->road && center->irrigation);
        CHECK(game.tileYield(rules.startX,rules.startY,true)[2]==1);
        auto legacy=game.snapshot();preResearch(legacy);auto& oldRules=field(legacy,"rules");erase(oldRules,"improvements");
        auto& oldEconomy=field(field(oldRules,"cities"),"economy");
        for (const auto* key:{"specialists","specialist_cycle","population_per_step"}) erase(oldEconomy,key);
        for (auto& node:field(legacy,"cities").array) erase(node,"labor");
        for (auto& node:field(oldRules,"terrains").array) erase(node,"work");
        for (auto& node:field(oldRules,"units").array) erase(node,"work_per_turn");
        for (auto& node:field(legacy,"tiles").array) node.array.resize(2);
        if (!restored.restore(legacy,error)) throw std::runtime_error(error);
        CHECK(restored.tile(rules.startX,rules.startY)->road && restored.tile(rules.startX,rules.startY)->irrigation);
        const auto migrated=encoded(restored.snapshot());field(field(field(legacy,"rules"),"units").array[0],"shield_cost").number=99;
        CHECK(!restored.restore(legacy,error));CHECK(migrated==encoded(restored.snapshot()));

        save=flat(game,rules);CHECK(game.restore(save,error));CHECK(game.apply({Order::Road,1},error));
        const auto working=game.snapshot();CHECK(restored.restore(working,error));const auto unchanged=encoded(restored.snapshot());
        for (int corruption=0;corruption<5;++corruption) {
            auto broken=working;auto& u=field(broken,"units").array[0];auto& task=field(u,"work");
            if (corruption==0) field(task,"remaining")=scrp::Json::uint64Value(0);
            if (corruption==1) field(task,"kind").str="unknown";
            if (corruption==2) field(task,"terrain").str="ocean";
            if (corruption==3) field(u,"moves").number=1;
            if (corruption==4) field(u,"activity").str="active";
            CHECK(!restored.restore(broken,error));CHECK(encoded(restored.snapshot())==unchanged);
        }
        for (int corruption=0;corruption<3;++corruption) {
            auto broken=working;auto& t=cell(broken,rules);
            if (corruption==0) { t.array[3].number=1;t.array[4].number=1; }
            if (corruption==1) t.array[2].number=2;
            if (corruption==2) { t.array[0].str="ocean";t.array[2].number=1; }
            CHECK(!restored.restore(broken,error));CHECK(encoded(restored.snapshot())==unchanged);
        }
        Limits cap=limits;cap.turns=0;Game bounded(rules,cap);CHECK(bounded.restore(working,error));
        const auto cappedState=encoded(bounded.snapshot());CHECK(!bounded.apply({Order::EndTurn},error));
        CHECK(error=="notice.turn_limit" && cappedState==encoded(bounded.snapshot()));
        auto changedRules=rules.source;
        field(field(changedRules,"units").array[0],"work_per_turn")=scrp::Json::uint64Value(UINT64_MAX);
        Rules fast;CHECK(fast.parse(changedRules,error));Game instant(fast,limits);save=flat(instant,fast);CHECK(instant.restore(save,error));
        CHECK(instant.apply({Order::Road,1},error));CHECK(instant.tile(fast.startX,fast.startY)->road && instant.unit(1)->moves==0);
        changedRules=rules.source;auto& grass=field(changedRules,"terrains").array[size_t(rules.terrain("grassland"))];
        field(field(field(grass,"work"),"mine"),"result").str="missing";CHECK(!fast.parse(changedRules,error));
        CHECK(fast.units[0].workPerTurn==UINT64_MAX);
        // Pollution cleanup uses P and four independent worker turns; rounded yields recover afterwards.
        save=flat(game,rules);CHECK(game.restore(save,error));
        CHECK(!game.apply({Order::CleanPollution,1},error) && error=="notice.no_pollution");
        cell(save,rules).array[5].number=1;CHECK(game.restore(save,error));
        CHECK(game.tileYield(rules.startX,rules.startY)==(std::array<uint64_t,3>{1,1,0}));
        CHECK(dispatch({Order::CleanPollution,1}));CHECK(flow.shouldAdvance(game,false));
        CHECK(game.unit(1)->work==Work::Pollution && game.unit(1)->workRemaining==3);
        CHECK(restored.restore(game.snapshot(),error));
        for (int i=0;i<2;++i) CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.tile(rules.startX,rules.startY)->pollution && game.unit(1)->workRemaining==1);
        CHECK(game.apply({Order::EndTurn},error));CHECK(!game.tile(rules.startX,rules.startY)->pollution);
        CHECK(game.tileYield(rules.startX,rules.startY)==(std::array<uint64_t,3>{2,1,0}));
        CHECK(game.unit(1)->work==Work::None && game.unit(1)->moves==0);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.unit(1)->moves==3);
        save=flat(game,rules);cell(save,rules).array[5].number=1;
        extra=field(save,"units").array[0];field(extra,"id")=scrp::Json::uint64Value(2);
        field(save,"units").array.push_back(extra);field(save,"next_id")=scrp::Json::uint64Value(3);
        CHECK(game.restore(save,error));CHECK(game.apply({Order::CleanPollution,1},error));CHECK(game.apply({Order::CleanPollution,2},error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.tile(rules.startX,rules.startY)->pollution);
        CHECK(game.apply({Order::Activate,1},error));CHECK(game.unit(1)->work==Work::None && game.tile(rules.startX,rules.startY)->pollution);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.tile(rules.startX,rules.startY)->pollution);
        CHECK(game.apply({Order::EndTurn},error));CHECK(!game.tile(rules.startX,rules.startY)->pollution);
        auto broken=game.snapshot();cell(broken,rules).array[5].number=2;CHECK(!restored.restore(broken,error));
        // An actual pre-population format has five tile fields and no pollution rules.
        save=flat(game,rules);preResearch(save);auto& previous=field(save,"rules");
        auto& previousEconomy=field(field(previous,"cities"),"economy");
        for (const auto* key:{"specialists","specialist_cycle","population_per_step"}) erase(previousEconomy,key);
        erase(field(previous,"improvements"),"pollution_cleanup_turns");erase(field(previous,"improvements"),"pollution_yield_divisor");
        for (auto& tile:field(save,"tiles").array) tile.array.resize(5);
        CHECK(restored.restore(save,error));CHECK(!restored.tile(rules.startX,rules.startY)->pollution);
        // Research gates, terrain-dependent work, resumable saves and completion.
        auto engineeringKnowledge=[&](J& state) {
            J ids;CHECK(scrp::Json::parse(R"(["bridge_building","rail_road","construction"])",ids));
            field(field(state,"knowledge"),"known")=ids;
        };
        for (const auto kind:{Order::Railroad,Order::Fortress}) {
            save=flat(game,rules);cell(save,rules).array[2].number=1;CHECK(game.restore(save,error));
            const auto initial=encoded(game.snapshot());CHECK(!game.apply({kind,1},error));
            CHECK(error=="notice.work_technology" && initial==encoded(game.snapshot()));
            for (const auto* terrain:{"grassland","hills","mountains"}) {
                save=flat(game,rules,terrain);engineeringKnowledge(save);
                cell(save,rules).array[2].number=1;CHECK(game.restore(save,error));
                const uint64_t move=uint64_t(rules.terrains[size_t(rules.terrain(terrain))].movement);
                const uint64_t duration=kind==Order::Railroad ? 4*move : 4+move;
                flow.reset();CHECK(dispatch({kind,1}));CHECK(flow.shouldAdvance(game,false));
                CHECK(game.unit(1)->workRemaining==duration-1 && !game.unit(1)->moves);
                CHECK(restored.restore(game.snapshot(),error));CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
                for (uint64_t t=1;t<duration;++t) CHECK(game.apply({Order::EndTurn},error));
                CHECK(game.unit(1)->work==Work::None && game.unit(1)->moves==0);
                const auto* tile=game.tile(rules.startX,rules.startY);
                CHECK(kind==Order::Railroad ? tile->railroad : tile->fortress);
                CHECK(restored.restore(game.snapshot(),error));
                CHECK(game.apply({Order::EndTurn},error));CHECK(!game.apply({kind,1},error));CHECK(error=="notice.work_exists");
            }
        }
        CHECK(visuals.improvements.railroads[0].source.x==128 && visuals.improvements.railroads[0].source.y==96);
        CHECK(visuals.improvements.fortress.source.x==225 && visuals.improvements.fortress.source.y==113);
        save=flat(game,rules,"river");engineeringKnowledge(save);CHECK(game.restore(save,error));
        CHECK(game.apply({Order::Road,1},error));CHECK(game.unit(1)->workRemaining==1);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.tile(rules.startX,rules.startY)->road);
        save=flat(game,rules);engineeringKnowledge(save);CHECK(game.restore(save,error));
        CHECK(!game.apply({Order::Railroad,1},error) && error=="notice.railroad_needs_road");
        // Cancellation and invalid progress never produce an obsolete project.
        cell(save,rules).array[2].number=1;CHECK(game.restore(save,error));CHECK(game.apply({Order::Railroad,1},error));
        auto inProgress=game.snapshot();broken=inProgress;cell(broken,rules).array[2].number=0;
        CHECK(!restored.restore(broken,error));broken=inProgress;cell(broken,rules).array[6].number=1;
        CHECK(!restored.restore(broken,error));CHECK(game.apply({Order::Activate,1},error));
        CHECK(game.unit(1)->work==Work::None && !game.unit(1)->moves && !game.tile(rules.startX,rules.startY)->railroad);
        // Road-to-rail entry is free in the original; the reverse costs a road step.
        save=flat(game,rules);cell(save,rules).array[2].number=1;
        cell(save,rules,1).array[2].number=cell(save,rules,1).array[6].number=1;
        CHECK(game.restore(save,error));CHECK(game.apply({Order::Move,1,1,0},error));CHECK(game.unit(1)->moves==3);
        CHECK(game.apply({Order::Move,1,-1,0},error));CHECK(game.unit(1)->moves==2);
        // A completed project cancels another worker on that same site.
        for (const auto order:{Order::Railroad,Order::Fortress}) {
            save=flat(game,rules);engineeringKnowledge(save);cell(save,rules).array[2].number=1;
            CHECK(game.restore(save,error));CHECK(game.apply({order,1},error));save=game.snapshot();
            auto second=save["units"].array.front();field(second,"id")=scrp::Json::uint64Value(2);
            field(field(field(save,"units").array.front(),"work"),"remaining")=scrp::Json::uint64Value(1);
            field(save,"units").array.push_back(second);field(save,"next_id")=scrp::Json::uint64Value(3);
            CHECK(game.restore(save,error));CHECK(game.apply({Order::EndTurn},error));
            CHECK(game.unit(1)->work==Work::None && game.unit(2)->work==Work::None && game.unit(2)->moves==3);
            CHECK(restored.restore(game.snapshot(),error));
        }
        // The public fixture exercises setup knowledge and all three new paths.
        std::ifstream scriptFile("tests/scenarios/engineering_replay.json",std::ios::binary);CHECK(bool(scriptFile));
        J script;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(scriptFile),{}),script));
        game.newGame(1);CHECK(game.scenario(script,error));
        CHECK(game.tile(16,25)->railroad && game.tile(18,25)->road && game.tile(20,25)->fortress);
        CHECK(restored.restore(game.snapshot(),error));
        // Duration overflow rejects the command before changing worker state.
        changedRules=rules.source;field(field(changedRules,"improvements"),"railroad_turns")=scrp::Json::uint64Value(UINT64_MAX);
        CHECK(fast.parse(changedRules,error));Game huge(fast,limits);save=flat(huge,fast,"hills");engineeringKnowledge(save);
        cell(save,fast).array[2].number=1;CHECK(huge.restore(save,error));const auto hugeBefore=encoded(huge.snapshot());
        CHECK(!huge.apply({Order::Railroad,1},error));CHECK(error=="notice.work_overflow" && hugeBefore==encoded(huge.snapshot()));
        // A genuine pre-engineering save migrates; unrelated rule changes do not.
        save=flat(game,rules);legacyEngineering(field(save,"rules"));CHECK(game.restore(save,error));
        field(field(save,"rules"),"id").str="other_rules";CHECK(!game.restore(save,error));

        // Pillage removes one layer per turn, preserving fortress and pollution.
        for (const bool mining:{false,true}) {
            save=flat(game,rules,mining ? "hills" : "grassland");
            auto& t=cell(save,rules);t.array[2].number=t.array[6].number=t.array[7].number=t.array[5].number=1;
            t.array[mining ? 4 : 3].number=1;
            field(field(save,"units").array[0],"type").str="cavalry";
            CHECK(game.restore(save,error));flow.reset();
            const auto before=game.tileYield(rules.startX,rules.startY);
            CHECK(dispatch({Order::Pillage,1}));CHECK(flow.shouldAdvance(game,false));
            const auto* t1=game.tile(rules.startX,rules.startY);
            CHECK(!t1->irrigation && !t1->mine && t1->railroad && t1->road && t1->fortress && t1->pollution);
            CHECK(game.tileYield(rules.startX,rules.startY)!=before);
            CHECK(game.unit(1)->moves==0 && game.unit(1)->activity==Activity::Active);
            CHECK(restored.restore(game.snapshot(),error));CHECK(encoded(game.snapshot())==encoded(restored.snapshot()));
            CHECK(!game.apply({Order::Pillage,1},error) && error=="notice.no_movement");
            CHECK(game.apply({Order::EndTurn},error));CHECK(game.apply({Order::Pillage,1},error));
            CHECK(!game.tile(rules.startX,rules.startY)->railroad && game.tile(rules.startX,rules.startY)->road);
            CHECK(game.apply({Order::EndTurn},error));CHECK(game.apply({Order::Pillage,1},error));
            CHECK(!game.tile(rules.startX,rules.startY)->road && game.tile(rules.startX,rules.startY)->fortress && game.tile(rules.startX,rules.startY)->pollution);
            CHECK(game.apply({Order::EndTurn},error));const auto unchanged=encoded(game.snapshot());
            flow.reset();CHECK(!dispatch({Order::Pillage,1}) && error=="notice.nothing_to_pillage");
            CHECK(!flow.shouldAdvance(game,false));CHECK(unchanged==encoded(game.snapshot()));
        }
        // Native unit exclusions are Fighter, Diplomat and Caravan, not all civilians/aircraft.
        for (const auto* type:{"settlers","militia","fighter","bomber","nuclear","diplomat","caravan"}) {
            save=flat(game,rules);cell(save,rules).array[2].number=1;
            auto& u=field(save,"units").array[0];field(u,"type").str=type;
            field(u,"fuel").number=rules.units[size_t(rules.unit(type))].fuel;
            CHECK(game.restore(save,error));const auto before=encoded(game.snapshot());
            const bool allowed=rules.units[size_t(rules.unit(type))].canPillage;
            CHECK(allowed==(std::string(type)!="fighter" && std::string(type)!="diplomat" && std::string(type)!="caravan"));
            CHECK(game.apply({Order::Pillage,1},error)==allowed);
            if (!allowed) CHECK(error=="notice.cannot_pillage" && before==encoded(game.snapshot()));
        }
        save=flat(game,rules);CHECK(game.restore(save,error));CHECK(game.apply({Order::FoundCity,1,0,0,"Camp"},error));
        save=game.snapshot();auto replacement=flat(restored,rules)["units"].array[0];field(replacement,"id")=scrp::Json::uint64Value(3);
        field(save,"units").array.push_back(replacement);field(save,"next_id")=scrp::Json::uint64Value(4);
        CHECK(game.restore(save,error));const auto cityBefore=encoded(game.snapshot());
        CHECK(!game.apply({Order::Pillage,3},error) && error=="notice.pillage_city");CHECK(cityBefore==encoded(game.snapshot()));
        // Removing a construction prerequisite cancels just the now-invalid task.
        save=flat(game,rules);engineeringKnowledge(save);cell(save,rules).array[2].number=1;
        auto helper=save["units"].array[0];field(helper,"id")=scrp::Json::uint64Value(2);
        field(save,"units").array.push_back(helper);field(helper,"id")=scrp::Json::uint64Value(3);
        field(save,"units").array.push_back(helper);field(save,"next_id")=scrp::Json::uint64Value(4);
        CHECK(game.restore(save,error));CHECK(game.apply({Order::Railroad,1},error));CHECK(game.apply({Order::Fortress,2},error));
        CHECK(game.apply({Order::Pillage,3},error));CHECK(game.unit(1)->work==Work::None && !game.unit(1)->moves);
        CHECK(game.unit(2)->work==Work::Fortress);CHECK(restored.restore(game.snapshot(),error));
        // Modded priorities/capabilities are data, with no orphaned rail flags.
        changedRules=rules.source;auto& priority=field(field(changedRules,"improvements"),"pillage_priority");
        std::reverse(priority.array.begin(),priority.array.end());CHECK(fast.parse(changedRules,error));
        Game modded(fast,limits);save=flat(modded,fast);cell(save,fast).array[2].number=cell(save,fast).array[6].number=1;
        cell(save,fast).array[3].number=1;CHECK(modded.restore(save,error));CHECK(modded.apply({Order::Pillage,1},error));
        CHECK(!modded.tile(fast.startX,fast.startY)->road && !modded.tile(fast.startX,fast.startY)->railroad && modded.tile(fast.startX,fast.startY)->irrigation);
        CHECK(modded.restore(modded.snapshot(),error));
        priority.array.push_back(priority.array[0]);CHECK(!fast.parse(changedRules,error));priority.array.pop_back();
        priority.array[0].str="fortress";CHECK(!fast.parse(changedRules,error));
        changedRules=rules.source;field(field(changedRules,"units").array[0],"can_pillage").boolean=false;
        CHECK(fast.parse(changedRules,error));Game peaceful(fast,limits);save=flat(peaceful,fast);cell(save,fast).array[2].number=1;
        CHECK(peaceful.restore(save,error));CHECK(!peaceful.apply({Order::Pillage,1},error) && error=="notice.cannot_pillage");
        save=flat(game,rules);legacyPillage(field(save,"rules"));CHECK(game.restore(save,error));
        field(field(save,"rules"),"id").str="different";CHECK(!game.restore(save,error));
        std::ifstream pillageFile("tests/scenarios/pillage_replay.json",std::ios::binary);CHECK(bool(pillageFile));
        CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(pillageFile),{}),script));
        game.newGame(1);CHECK(game.scenario(script,error));
        CHECK(!game.tile(16,25)->irrigation && !game.tile(16,25)->railroad && !game.tile(16,25)->road);
        CHECK(game.tile(16,25)->fortress && game.tile(16,25)->pollution);CHECK(restored.restore(game.snapshot(),error));

        // Explosives does not accelerate native settler work. Each worker owns its progress.
        struct Job {Order order;const char* terrain;uint64_t duration;};
        for (const auto job:{Job{Order::Road,"hills",4},Job{Order::Railroad,"hills",8},Job{Order::Fortress,"hills",6},
                            Job{Order::Mine,"hills",10},Job{Order::Irrigate,"forest",5},Job{Order::CleanPollution,"grassland",4}}) {
            save=flat(game,rules,job.terrain);if (job.order!=Order::Road) engineeringKnowledge(save);
            J explosives;CHECK(scrp::Json::parse(R"("explosives")",explosives));
            field(field(save,"knowledge"),"known").array.push_back(explosives);
            if (job.order==Order::Railroad) cell(save,rules).array[2].number=1;
            if (job.order==Order::CleanPollution) cell(save,rules).array[5].number=1;
            auto other=save["units"].array[0];field(other,"id")=scrp::Json::uint64Value(2);
            field(save,"units").array.push_back(other);field(save,"next_id")=scrp::Json::uint64Value(3);
            CHECK(game.restore(save,error));CHECK(game.apply({job.order,1},error));CHECK(game.apply({job.order,2},error));
            CHECK(game.unit(1)->workRemaining==job.duration-1 && game.unit(2)->workRemaining==job.duration-1);
            CHECK(game.apply({Order::EndTurn},error));
            CHECK(game.unit(1)->workRemaining==job.duration-2 && game.unit(2)->workRemaining==job.duration-2);
            CHECK(restored.restore(game.snapshot(),error));
            for (uint64_t t=2;t<job.duration;++t) CHECK(game.apply({Order::EndTurn},error));
            CHECK(game.unit(1)->work==Work::None && game.unit(1)->moves==0);
            CHECK(game.unit(2)->work==Work::None && game.unit(2)->moves==3);
            CHECK(game.hasReadyUnit());CHECK(restored.restore(game.snapshot(),error));
        }
        // A worker that already spent this turn stays exhausted when a later worker finishes.
        save=flat(game,rules);engineeringKnowledge(save);CHECK(game.restore(save,error));
        CHECK(game.apply({Order::Fortress,1},error));save=game.snapshot();
        helper=save["units"].array[0];field(helper,"id")=scrp::Json::uint64Value(2);
        field(field(helper,"work"),"remaining")=scrp::Json::uint64Value(1);
        field(save,"units").array.push_back(helper);field(save,"next_id")=scrp::Json::uint64Value(3);
        CHECK(game.restore(save,error));CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.unit(1)->work==Work::None && !game.unit(1)->moves && !game.unit(2)->moves);
        CHECK(restored.restore(game.snapshot(),error));
        // Old saves retain accrued work; only future ticks use the corrected rate.
        save=flat(game,rules,"hills");engineeringKnowledge(save);
        J explosives;CHECK(scrp::Json::parse(R"("explosives")",explosives));
        field(field(save,"knowledge"),"known").array.push_back(explosives);CHECK(game.restore(save,error));
        CHECK(game.apply({Order::Road,1},error));save=game.snapshot();legacyWorkSpeed(field(save,"rules"));
        field(field(field(save,"units").array[0],"work"),"remaining")=scrp::Json::uint64Value(2);
        CHECK(game.restore(save,error));CHECK(game.unit(1)->workRemaining==2);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.unit(1)->workRemaining==1);
        field(field(save,"rules"),"id").str="other_rules";CHECK(!game.restore(save,error));

        // R retains each worker's accrued counter when a different worker finishes the road.
        J pendingRoad;
        for (const bool finisherFirst:{true,false}) {
            save=flat(game,rules,"hills");engineeringKnowledge(save);CHECK(game.restore(save,error));
            CHECK(game.apply({Order::Road,1},error));save=game.snapshot();
            helper=save["units"].array[0];field(helper,"id")=scrp::Json::uint64Value(2);
            field(save,"units").array.push_back(helper);field(save,"next_id")=scrp::Json::uint64Value(3);
            const EntityId finisher=finisherFirst ? 1 : 2, follower=finisherFirst ? 2 : 1;
            field(field(field(save,"units").array[size_t(finisher-1)],"work"),"remaining")=scrp::Json::uint64Value(1);
            CHECK(game.restore(save,error));flow.reset();CHECK(dispatch({Order::EndTurn}));
            CHECK(game.tile(rules.startX,rules.startY)->road && !game.tile(rules.startX,rules.startY)->railroad);
            CHECK(game.unit(finisher)->work==Work::None && game.unit(finisher)->moves==0);
            CHECK(game.unit(follower)->moves==0 && !game.hasReadyUnit());
            CHECK(game.unit(follower)->work==(finisherFirst ? Work::Railroad : Work::Road));
            CHECK(game.unit(follower)->workRemaining==(finisherFirst ? 6 : 2));
            if (!finisherFirst) pendingRoad=game.snapshot();
            CHECK(restored.restore(game.snapshot(),error));
            CHECK(restored.apply({Order::EndTurn},error));CHECK(game.apply({Order::EndTurn},error));
            CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
            CHECK(game.unit(follower)->work==Work::Railroad && game.unit(follower)->workRemaining==5);
            CHECK(game.unit(finisher)->work==Work::None && game.unit(finisher)->moves==3);
            for (int t=0;t<5;++t) CHECK(game.apply({Order::EndTurn},error));
            CHECK(game.tile(rules.startX,rules.startY)->railroad);
            CHECK(game.unit(follower)->work==Work::None && game.unit(follower)->moves==0);
            CHECK(restored.restore(game.snapshot(),error));
        }
        // Pending upgrades are valid saves only with available research and an unchanged site.
        CHECK(game.restore(pendingRoad,error));const auto beforeInvalid=encoded(game.snapshot());
        for (int invalid=0;invalid<5;++invalid) {
            broken=pendingRoad;
            if (invalid==0) field(field(broken,"knowledge"),"known").array.clear();
            if (invalid==1) cell(broken,rules).array[6].number=1;
            if (invalid==2) cell(broken,rules).array[0].str="plains";
            if (invalid==3) field(field(field(broken,"units").array[0],"work"),"remaining")=scrp::Json::uint64Value(5);
            if (invalid==4) field(field(field(broken,"units").array[0],"work"),"remaining")=scrp::Json::uint64Value(0);
            CHECK(!game.restore(broken,error));CHECK(encoded(game.snapshot())==beforeInvalid);
        }
        // Continuation uses the worker owner's research, never another civilization's.
        save=pendingRoad;field(save,"units").array.resize(1);field(field(save,"units").array[0],"owner").number=1;
        CHECK(!game.restore(save,error));
        J foreignKnowledge;CHECK(scrp::Json::parse(R"([{"owner":1,"known":["rail_road"]}])",foreignKnowledge));
        field(save,"foreign_knowledge")=foreignKnowledge;field(field(save,"knowledge"),"known").array.clear();
        CHECK(game.restore(save,error));CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.unit(1)->work==Work::Railroad && game.unit(1)->workRemaining==5);
        // River upgrades also retain the bridge prerequisite.
        save=pendingRoad;cell(save,rules).array[0].str="river";
        field(field(field(save,"units").array[0],"work"),"terrain").str="river";
        field(field(save,"knowledge"),"known").array.erase(field(field(save,"knowledge"),"known").array.begin());
        CHECK(!game.restore(save,error));engineeringKnowledge(save);CHECK(game.restore(save,error));
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.unit(1)->work==Work::Railroad && game.unit(1)->workRemaining==3);
        // Mods may disable continuation, shorten its target duration, or exceed counter storage.
        for (int variant=0;variant<3;++variant) {
            changedRules=rules.source;
            if (variant==0) field(field(changedRules,"improvements"),"road_auto_railroad").boolean=false;
            else field(field(changedRules,"improvements"),"railroad_turns")=scrp::Json::uint64Value(variant==1 ? 1 : UINT64_MAX);
            CHECK(fast.parse(changedRules,error));Game modified(fast,limits);
            save=pendingRoad;field(save,"rules")=changedRules;
            if (variant==0) {
                CHECK(!modified.restore(save,error));
                cell(save,rules).array[2].number=0;
                auto& finisher=field(save,"units").array[1];finisher=save["units"].array[0];
                field(finisher,"id")=scrp::Json::uint64Value(2);
                field(field(finisher,"work"),"remaining")=scrp::Json::uint64Value(1);
            }
            CHECK(modified.restore(save,error));const auto unchanged=encoded(modified.snapshot());
            CHECK(modified.apply({Order::EndTurn},error)==(variant!=2));
            if (variant==2) CHECK(encoded(modified.snapshot())==unchanged);
            else {
                CHECK(modified.unit(1)->work==Work::None && modified.unit(1)->moves==0);
                CHECK(modified.tile(rules.startX,rules.startY)->railroad==(variant==1));
            }
        }
        changedRules=rules.source;field(field(changedRules,"improvements"),"road_auto_railroad")=scrp::Json::uint64Value(1);
        CHECK(!fast.parse(changedRules,error));
        // The immediately preceding ruleset migrates without changing unfinished road progress.
        save=flat(game,rules,"hills");engineeringKnowledge(save);CHECK(game.restore(save,error));
        CHECK(game.apply({Order::Road,1},error));save=game.snapshot();legacyRoadContinuation(field(save,"rules"));
        CHECK(game.restore(save,error));CHECK(game.unit(1)->workRemaining==3);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.unit(1)->workRemaining==2);
        field(field(save,"rules"),"id").str="other_rules";CHECK(!game.restore(save,error));

        // Agriculture rechecks converted terrain while retaining each worker's own counter.
        J pendingTerrain, beforeConversion;
        for (const auto order:{Order::Irrigate,Order::Mine}) for (const bool finisherFirst:{true,false}) {
            const char* origin=order==Order::Irrigate ? "forest" : "jungle";
            const char* target=order==Order::Irrigate ? "plains" : "grassland";
            const uint64_t oldDuration=order==Order::Irrigate ? 5 : 15, duration=order==Order::Irrigate ? 5 : 10;
            const EntityId finisher=finisherFirst ? 1 : 2, follower=finisherFirst ? 2 : 1;
            save=flat(game,rules,origin);cell(save,rules,1).array[0].str="ocean";cell(save,rules).array[2].number=1;
            helper=save["units"].array[0];field(helper,"id")=scrp::Json::uint64Value(2);
            field(save,"units").array.push_back(helper);field(save,"next_id")=scrp::Json::uint64Value(3);
            CHECK(game.restore(save,error));CHECK(game.apply({Order::Irrigate,finisher},error));CHECK(game.apply({order,follower},error));
            save=game.snapshot();
            field(field(field(save,"units").array[size_t(finisher-1)],"work"),"remaining")=scrp::Json::uint64Value(1);
            field(field(field(save,"units").array[size_t(follower-1)],"work"),"remaining")=scrp::Json::uint64Value(oldDuration-2);
            if (order==Order::Irrigate && !finisherFirst) beforeConversion=save;
            CHECK(game.restore(save,error));CHECK(game.apply({Order::EndTurn},error));
            CHECK(game.tile(rules.startX,rules.startY)->terrain==rules.terrain(target));
            CHECK(game.unit(finisher)->work==Work::None && game.unit(finisher)->moves==0);
            CHECK(game.unit(follower)->moves==0);
            CHECK(game.unit(follower)->workTerrain==rules.terrain(finisherFirst ? target : origin));
            CHECK(game.unit(follower)->workRemaining==(finisherFirst ? duration : oldDuration)-3);
            if (order==Order::Irrigate && !finisherFirst) pendingTerrain=game.snapshot();
            CHECK(restored.restore(game.snapshot(),error));
            CHECK(game.apply({Order::EndTurn},error));CHECK(restored.apply({Order::EndTurn},error));
            CHECK(encoded(game.snapshot())==encoded(restored.snapshot()));
            CHECK(game.unit(follower)->workRemaining==duration-4);
            for (uint64_t t=0;t<duration-4;++t) CHECK(game.apply({Order::EndTurn},error));
            CHECK(game.unit(follower)->work==Work::None && game.unit(follower)->moves==0);
            CHECK(game.tile(rules.startX,rules.startY)->road);
            CHECK(game.tile(rules.startX,rules.startY)->terrain==rules.terrain(order==Order::Irrigate ? "plains" : "forest"));
            CHECK(game.tile(rules.startX,rules.startY)->irrigation==(order==Order::Irrigate));
            CHECK(restored.restore(game.snapshot(),error));
        }
        // Invalid origins, unsupported targets and completed improvements still reject atomically.
        CHECK(game.restore(pendingTerrain,error));const auto terrainState=encoded(game.snapshot());
        for (int invalid=0;invalid<4;++invalid) {
            broken=pendingTerrain;
            if (invalid==0) field(field(field(broken,"units").array[0],"work"),"terrain").str="unknown";
            if (invalid==1) field(field(field(broken,"units").array[0],"work"),"terrain").str="tundra";
            if (invalid==2) cell(broken,rules).array[0].str="mountains";
            if (invalid==3) cell(broken,rules).array[3].number=1;
            CHECK(!game.restore(broken,error));CHECK(encoded(game.snapshot())==terrainState);
        }
        // Losing water cancels before spending a new movement allowance, including after clearing.
        for (const bool converted:{false,true}) {
            save=converted ? pendingTerrain : flat(game,rules,"plains");
            if (!converted) {
                cell(save,rules,1).array[0].str="ocean";CHECK(game.restore(save,error));
                CHECK(game.apply({Order::Irrigate,1},error));save=game.snapshot();
            }
            cell(save,rules,1).array[0].str="plains";CHECK(game.restore(save,error));
            CHECK(game.apply({Order::EndTurn},error));
            CHECK(game.unit(1)->work==Work::None && game.unit(1)->moves==3 && game.hasReadyUnit());
            CHECK(!game.tile(rules.startX,rules.startY)->irrigation);CHECK(restored.restore(game.snapshot(),error));
        }
        // Work beyond the shorter target's requirement completes once, without unsigned underflow.
        save=pendingTerrain;field(field(field(save,"units").array[0],"work"),"terrain").str="jungle";
        field(field(field(save,"units").array[0],"work"),"remaining")=scrp::Json::uint64Value(1);
        CHECK(game.restore(save,error));CHECK(game.apply({Order::EndTurn},error));
        CHECK(game.tile(rules.startX,rules.startY)->irrigation && game.unit(1)->work==Work::None);
        // An empty JSON policy restores cancellation when another worker changes terrain.
        changedRules=rules.source;field(field(changedRules,"improvements"),"terrain_change_work").array.clear();
        CHECK(fast.parse(changedRules,error));Game noRetarget(fast,limits);
        save=pendingTerrain;field(save,"rules")=changedRules;CHECK(!noRetarget.restore(save,error));
        save=beforeConversion;field(save,"rules")=changedRules;CHECK(noRetarget.restore(save,error));
        CHECK(noRetarget.apply({Order::EndTurn},error));CHECK(noRetarget.unit(1)->work==Work::None && noRetarget.unit(1)->moves==0);
        for (const char* policy:{R"(["road"])",R"(["mine","mine"])",R"("mine")"}) {
            changedRules=rules.source;J invalid;CHECK(scrp::Json::parse(policy,invalid));
            field(field(changedRules,"improvements"),"terrain_change_work")=invalid;CHECK(!fast.parse(changedRules,error));
        }
        save=beforeConversion;legacyWorkRetarget(field(save,"rules"));
        CHECK(game.restore(save,error));CHECK(game.unit(1)->workRemaining==3);
        CHECK(game.apply({Order::EndTurn},error));CHECK(game.unit(1)->workTerrain==rules.terrain("forest"));

        std::ifstream continuationFile("tests/scenarios/road_continuation_replay.json",std::ios::binary);CHECK(bool(continuationFile));
        CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(continuationFile),{}),script));
        game.newGame(1);CHECK(game.scenario(script,error));
        CHECK(game.tile(16,25)->railroad && game.tile(18,25)->railroad);
        for (EntityId id=1;id<=4;++id) CHECK(game.unit(id)->work==Work::None);
        CHECK(restored.restore(game.snapshot(),error));
        std::cout<<"FirstDawn improvements: "<<checks<<" checks passed\n";scrp::Vfs::unmountAll();return 0;
    } catch(const std::exception& e) { scrp::Vfs::unmountAll();std::cerr<<"Improvement test failure: "<<e.what()<<'\n';return 1; }
}
