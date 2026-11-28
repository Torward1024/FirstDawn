#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace firstdawn;using J=scrp::JsonValue;int checks=0;
#define CHECK(x) do {++checks;if(!(x))throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));} while(false)
J parse(const char* s){J j;CHECK(scrp::Json::parse(s,j));return j;}
J read(const char* p){std::ifstream f(p);J j;CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j));return j;}
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;j.object.emplace_back(key,J{});return j.object.back().second;}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
void apply(Game& g,Order o,const char* name=""){std::string error;CHECK(g.apply({o,0,0,0,name},error));}
}
int main(){try{
    scrp::Vfs::mountDir("assets");Rules rules;Limits limits;std::string error;CHECK(rules.load(error));CHECK(limits.load(error));
    Game g(rules,limits);g.newGame(1);const auto script=read("tests/scenarios/government.json");CHECK(g.scenario(script,error));
    const auto initial=g.snapshot();const auto money=g.money(),science=g.research();const auto rates=g.tradeRates();
    CHECK(!g.revolutionActive() && !g.governmentChoice() && !g.anarchyTurns());
    CHECK(!g.apply({Order::Government,0,0,0,"monarchy"},error));
    for(const auto& row:read("tests/fixtures/government_phase.json").array){
        auto state=initial;field(state,"turn")=row["turn"];
        if(row["pyramids"].boolean)field(field(state,"cities").array[0],"buildings").array.push_back(parse("\"pyramids\""));
        CHECK(g.restore(state,error));apply(g,Order::Government,"revolution");
        if(!row["pyramids"].boolean) apply(g,Order::EndTurn);
        // Ordinary checks occur at the new owner phase; Pyramids bypass waiting.
        CHECK(g.governmentChoice()==row["ready"].boolean);
    }
    const auto reference=read("tests/fixtures/global_events.json");
    for (const auto& row:reference["governments"].array) {
        auto state=initial;field(state,"turn")=scrp::Json::uint64Value(row.at(0).asInt()-1);
        field(state,"government")=parse("\"anarchy\"");
        field(state,"government_transition")=parse(row.at(2).asInt() ? "{\"ready\":false,\"overthrow\":true}" : "{\"ready\":false}");
        if (row.at(1).asInt()) field(field(state,"cities").array[0],"buildings").array.push_back(parse("\"pyramids\""));
        CHECK(g.restore(state,error));apply(g,Order::EndTurn);
        CHECK(g.governmentChoice()==bool(row.at(3).asInt()));
        CHECK(g.snapshot()["government_transition"]["overthrow"].boolean==bool(row.at(4).asInt()));
    }
    for (bool fusion:{false,true}) {
        auto crisis=script;auto& setup=field(crisis,"setup");auto& city=field(setup,"cities").array.front();
        field(setup,"government")=parse("\"democracy\"");field(setup,"campaign_turns")=parse("true");
        field(setup,"turn")=parse("1");field(setup,"random_state")=parse("1");
        field(city,"population")=parse("12");field(city,"disorder_turns")=parse("1");field(city,"food")=parse("15");
        field(city,"buildings").array.push_back(parse("\"nuclear_plant\""));
        if (fusion) field(setup,"known_technologies").array.push_back(parse("\"fusion_power\""));
        field(crisis,"commands")=parse(R"([{"order":"trade_rates","luxury":0,"tax":10},{"order":"end_turn"}])");
        Game cityGame(rules,limits);cityGame.newGame(1);CHECK(cityGame.scenario(crisis,error));
        CHECK(cityGame.revolutionActive() && cityGame.government()=="anarchy");
        const auto after=cityGame.snapshot();
        CHECK(after["government_transition"]["overthrow"].boolean);
        CHECK(cityGame.cities().front().buildings.count("nuclear_plant")==size_t(fusion));
        CHECK(std::any_of(cityGame.turnEvents().begin(),cityGame.turnEvents().end(),[](const auto& e){return e.key=="notice.meltdown";})!=fusion);
        CHECK(std::any_of(cityGame.worldActions().begin(),cityGame.worldActions().end(),[](const auto& e){return e.kind==WorldActionKind::Nuclear;})!=fusion);
        Game resumed(rules,limits);CHECK(resumed.restore(after,error));
        CHECK(resumed.anarchyTurns()==cityGame.anarchyTurns());
    }
    for (const auto& row:reference["rates"].array) {
        const int lux=row.at(0).asInt(),tax=row.at(1).asInt(),axis=row.at(2).asInt();
        CHECK(g.restore(initial,error));
        for (size_t index=0;index<row.at(3).size();++index) {
            CHECK(g.apply({Order::TradeRates,0,lux,tax},error));
            if (index) {
                const int choice=int(index)-1;
                CHECK(g.apply({Order::TradeRates,0,axis ? lux : choice,axis ? choice : tax},error));
            }
            const auto split=g.tradeRates();
            CHECK(121*split[0]+11*split[1]+split[2]==row.at(3).at(index).asInt());
        }
    }
    for (const auto& row:reference["pollution"].array) {
        const auto n=[&](int i){return row.at(size_t(i)).asInt();};
        CHECK(cityPollutionChance(n(0),n(1),n(2),n(3),20)==std::max(0,n(6)));
        CHECK(pollutionRollRange(n(5),n(4))==n(7));
    }
    CHECK(rules.economy.workerScan.size()==reference["offsets"].size());
    for (size_t i=0;i<rules.economy.workerScan.size();++i) {
        const auto& offset=reference["offsets"].at(i);
        CHECK(rules.economy.workerScan[i]==std::make_pair(offset.at(0).asInt(),offset.at(1).asInt()));
    }
    for(uint64_t turn=0;turn<8;++turn){
        auto state=initial;field(state,"turn")=scrp::Json::uint64Value(turn);CHECK(g.restore(state,error));
        apply(g,Order::Government,"revolution");CHECK(g.government()=="anarchy");
        CHECK(g.tileYield(11,10,false,20)[0]==2);
        CHECK(g.anarchyTurns()==4-turn%4);CHECK(!g.governmentChoice());
        CHECK(!g.apply({Order::Government,0,0,0,"revolution"},error));
        const auto finish=turn+4-turn%4;
        while(g.turn()<finish){
            Game loaded(rules,limits);CHECK(loaded.restore(g.snapshot(),error));apply(loaded,Order::EndTurn);apply(g,Order::EndTurn);
            CHECK(encoded(loaded.snapshot())==encoded(g.snapshot()));CHECK(g.money()==money && g.research()==science);
        }
        CHECK(g.governmentChoice());CHECK(g.anarchyTurns()==0);
        CHECK(!g.apply({Order::EndTurn},error));CHECK(error=="notice.choose_government");
        CHECK(!g.apply({Order::Audience,0,3,0,"request"},error));CHECK(!g.apply({Order::Government,0,0,0,"anarchy"},error));
        CHECK(!g.apply({Order::Government,0,0,0,"democracy"},error));
        CHECK(g.governmentChoices()==std::vector<std::string>({"despotism","monarchy"}));
        apply(g,Order::Government,"monarchy");CHECK(g.government()=="monarchy" && !g.revolutionActive());CHECK(g.tradeRates()==rates);
        CHECK(g.tileYield(11,10,false,20)[0]==3);
        Game loaded(rules,limits);CHECK(loaded.restore(g.snapshot(),error));CHECK(loaded.government()=="monarchy");
    }
    // Every government prerequisite is independent, and Pyramids add every choice.
    for(size_t i=1;i<rules.governments.size();++i){
        auto state=initial;auto& known=field(field(state,"knowledge"),"known");known.array.clear();
        for(const auto& t:rules.governments[i].required){J value;value.type=J::Type::String;value.str=t;known.array.push_back(value);}
        CHECK(g.restore(state,error));const auto choices=g.governmentChoices();CHECK(std::find(choices.begin(),choices.end(),rules.governments[i].id)!=choices.end());
    }
    auto pyramids=initial;field(field(pyramids,"cities").array[0],"buildings").array.push_back(parse("\"pyramids\""));
    CHECK(g.restore(pyramids,error));apply(g,Order::Government,"revolution");CHECK(g.governmentChoice());CHECK(g.governmentChoices().size()==5);
    const auto ready=g.snapshot();Game loaded(rules,limits);CHECK(loaded.restore(ready,error));CHECK(loaded.governmentChoice());
    apply(g,Order::Government,"democracy");CHECK(g.government()=="democracy" && !g.revolutionActive());
    CHECK(g.cityOutput(20).corruption==0);CHECK(!g.knows("democracy"));
    for(const auto* bad:{"null","[]","{}","{\"ready\":1}","{\"ready\":true,\"extra\":0}"}){
        auto state=ready;field(state,"government_transition")=parse(bad);const auto before=encoded(g.snapshot());
        CHECK(!g.restore(state,error));CHECK(encoded(g.snapshot())==before);
    }
    auto invalid=ready;field(invalid,"government").str="despotism";CHECK(!g.restore(invalid,error));
    auto state=initial;field(state,"government")=parse("\"anarchy\"");field(state,"turn")=scrp::Json::uint64Value(1);
    field(state,"government_transition")=parse("{\"ready\":true}");CHECK(!g.restore(state,error));
    auto disabled=rules;disabled.governmentTransition.enabled=false;Game off(disabled,limits);CHECK(off.restore(initial,error));
    CHECK(!off.apply({Order::Government,0,0,0,"revolution"},error));CHECK(!off.restore(ready,error));
    auto legacy=initial;auto& source=field(legacy,"rules");source.object.erase(std::remove_if(source.object.begin(),source.object.end(),[](const auto& p){return p.first=="government_transition";}),source.object.end());
    CHECK(g.restore(legacy,error));CHECK(!g.revolutionActive());apply(g,Order::Government,"revolution");
    auto capped=limits;capped.turns=1;Game cap(rules,capped);CHECK(cap.restore(initial,error));apply(cap,Order::Government,"revolution");apply(cap,Order::EndTurn);
    const auto stable=encoded(cap.snapshot());CHECK(!cap.apply({Order::EndTurn},error));CHECK(encoded(cap.snapshot())==stable);
    auto customSource=rules.source;field(field(customSource,"government_transition"),"period_turns").number=3;
    Rules custom;CHECK(custom.parse(customSource,error));Game mod(custom,limits);state=initial;field(state,"rules")=custom.source;
    CHECK(mod.restore(state,error));apply(mod,Order::Government,"revolution");
    for(int t=0;t<3;++t) apply(mod,Order::EndTurn);
    CHECK(mod.governmentChoice());
    CHECK(g.restore(initial,error));apply(g,Order::Government,"revolution");CHECK(g.apply({Order::Move,1,1,0},error));CHECK(g.unit(1)->x==11 && g.revolutionActive());
    state=initial;field(state,"turn")=scrp::Json::uint64Value(UINT64_MAX-1);CHECK(g.restore(state,error));apply(g,Order::Government,"revolution");
    apply(g,Order::EndTurn);const auto maximum=encoded(g.snapshot());CHECK(!g.apply({Order::EndTurn},error));CHECK(encoded(g.snapshot())==maximum);
    for(const auto* bad:{"null","{\"enabled\":1,\"period_turns\":4,\"anarchy\":\"anarchy\"}",
        "{\"enabled\":true,\"period_turns\":0,\"anarchy\":\"anarchy\"}",
        "{\"enabled\":true,\"period_turns\":4,\"anarchy\":\"missing\"}",
        "{\"enabled\":true,\"period_turns\":4,\"anarchy\":\"anarchy\",\"extra\":0}"}) {
        auto source=rules.source;field(source,"government_transition")=parse(bad);Rules rejected;CHECK(!rejected.parse(source,error));
    }
    std::cout<<"Government: "<<checks<<" checks passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
