#include "game/Game.h"
#include "game/UnitView.h"
#include "game/LandMissions.h"
#include "scrp/Vfs.h"
#include <iostream>
#include <chrono>
#include <filesystem>
#include <stdexcept>

using namespace firstdawn;
namespace {
using J=scrp::JsonValue;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error("Independent turns line "+std::to_string(__LINE__)+": " #expr); } while(false)
J& field(J& node,const char* key) {
    for (auto& entry:node.object) if (entry.first==key) return entry.second;
    node.object.emplace_back(key,J{});return node.object.back().second;
}
J parse(const std::string& text) {J value;CHECK(scrp::Json::parse(text,value));return value;}
std::string encoded(const J& value) {std::string text;CHECK(scrp::Json::stringify(value,text));return text;}
void order(Game& game,Command command) {
    std::string error;
    if (!game.apply(command,error)) throw std::runtime_error("Rejected campaign order: "+error);
}
void position(Game& game,const J& fixture) {
    game.newGame(1,"romans",2,"",{},3);
    std::string error;
    if (!game.scenario(fixture,error,true)) throw std::runtime_error("Campaign position: "+error);
}
void restore(Game& game,const J& saved) {
    std::string error;if (!game.restore(saved,error)) throw std::runtime_error("Campaign reload: "+error);
}
void round(Game& g) {
    order(g,{Order::EndTurn});
    if (g.researchPhasePaused()) order(g,{Order::Research,0,0,0,g.rules().technologies.at(size_t(g.researchChoices().front())).id});
}
void nativeCouncils(const Rules& rules,const Limits& limits,J fixture) {
    J cases;CHECK(scrp::Json::parseAsset("rival_councils.json",cases));
    for (const auto& row:cases.array) {
        auto script=fixture;auto& setup=field(script,"setup");
        field(setup,"turn")=row["turn"];
        auto& knowledge=field(setup,"foreign_knowledge");auto& budgets=field(setup,"foreign_economies");
        for (int i=0;i<2;++i) {
            field(knowledge.array[i],"known")=row[i ? "second" : "first"];
            field(budgets.array[i],"government")=parse(row["senate"].boolean ? R"("republic")" : R"("despotism")");
        }
        if (!row["senate"].boolean) field(field(setup,"units").array[1],"type")=parse(R"("armor")");
        const int flags=row["previous"].asInt();
        if (flags&1) field(setup,"rival_contacts")=parse("[[2,3,true]]");
        if (flags&2) field(setup,"peace_treaties")=parse("[[2,3]]");
        Game g(rules,limits);position(g,script);round(g);
        const auto& expected=row["expected"];
        if (g.atPeace(2,3)!=expected["peace"].boolean) throw std::runtime_error("Bilateral treaty mismatch: "+encoded(row));
        for (int i=0;i<2;++i) for (const auto& tech:row[i ? "first" : "second"].array) {
            const auto& original=row[i ? "second" : "first"].array;
            const bool already=std::any_of(original.begin(),original.end(),[&](const auto& t){return t.str==tech.str;});
            const auto& gifts=expected["gifts"].array;
            const bool received=std::any_of(gifts.begin(),gifts.end(),[&](const auto& g){return g.at(0).asInt()==i+2 && g.at(1).str==tech.str;});
            if (g.knows(tech.str,i+2)!=(already || received)) throw std::runtime_error("Bilateral exchange mismatch: "+encoded(row));
        }
    }
}
void humanTrade(const Rules& rules,const Limits& limits,J script) {
    auto& setup=field(script,"setup");
    field(field(setup,"units").array[1],"x")=parse("7");field(field(setup,"units").array[1],"y")=parse("5");
    field(field(setup,"foreign_knowledge").array[0],"known")=parse(R"(["writing","alphabet"])");
    Game g(rules,limits),copy(rules,limits);position(g,script);
    order(g,{Order::Audience,0,2,0,"request"});order(g,{Order::Audience,0,2,0,"receive"});
    CHECK(g.audience().offer=="exchange");order(g,{Order::Audience,0,2,0,"trade"});
    CHECK(g.audience().offer=="advances" && g.audienceAdvances().size()==1);
    restore(copy,g.snapshot());std::string error;
    const auto before=encoded(copy.snapshot());CHECK(!copy.apply({Order::Audience,0,2,0,"flight"},error) && encoded(copy.snapshot())==before);
    CHECK(copy.audience().paymentNotice() && *copy.audience().exchangePayment=="pottery");
    order(copy,{Order::Audience,0,2,0,"acknowledge"});
    CHECK(copy.knows("pottery",2) && !copy.knows("writing") && !copy.audience().paymentNotice());
    restore(copy,copy.snapshot());
    CHECK(!copy.apply({Order::Audience,0,2,0,"acknowledge"},error) && !copy.apply({Order::Audience,0,2,0,"leave"},error));
    order(copy,{Order::Audience,0,2,0,"writing"});CHECK(copy.knows("writing") && copy.knows("pottery",2));
    CHECK(copy.audience().offer!="exchange" && !copy.knows("writing",3));
}
void concessions(const Rules& rules,const Limits& limits,J fixture) {
    auto& setup=field(fixture,"setup");
    field(field(setup,"units").array[1],"x")=parse("7");field(field(setup,"units").array[1],"y")=parse("5");
    field(field(setup,"units").array[0],"type").str="armor";
    field(field(setup,"foreign_knowledge").array[0],"known")=parse(R"(["alphabet","pottery","writing","masonry"])");
    field(setup,"foreign_treasuries")=parse(R"([{"owner":2,"money":500}])");
    Game game(rules,limits);
    auto answer=[&](Game& g,const char* s){order(g,{Order::Audience,0,2,0,s});};
    position(game,fixture);answer(game,"request");answer(game,"receive");CHECK(game.audience().offer=="peace");
    order(game,{Order::Peace,0,2,0,"reject"});
    for (const char* expected:{"gift_advance","gift_cash","surrender"}) {
        CHECK(game.audience().offer==expected);
        Game accepting(rules,limits);restore(accepting,game.snapshot());
        const auto gold=accepting.audience().gold,before=accepting.money(),other=accepting.money(2);
        const int advance=accepting.audienceTechnology();
        answer(accepting,"accept");CHECK(accepting.atPeace(0,2) && accepting.money()==before+gold && accepting.money(2)==other-gold);
        if (advance>=0) CHECK(accepting.knows(rules.technologies[size_t(advance)].id));
        if (std::string(expected)=="surrender") CHECK(!accepting.money(2) && accepting.knows("writing") && accepting.knows("masonry"));
        restore(accepting,accepting.snapshot());answer(accepting,"leave");CHECK(accepting.audience().owner<0);
        answer(game,"leave");
    }
    CHECK(game.audience().owner<0 && !game.atPeace(0,2));
    field(field(setup,"units").array[0],"type").str="militia";
    field(field(setup,"foreign_knowledge").array[0],"known")=parse(R"(["alphabet"])");
    field(setup,"rival_contacts")=parse("[[2,3,true]]");field(setup,"peace_treaties")=parse("[[0,3]]");
    position(game,fixture);answer(game,"request");answer(game,"receive");
    CHECK(game.audience().offer=="cancel_pact" && game.audience().target==3);
    auto demanding=game.snapshot();
    field(field(demanding,"audience"),"pact_demand")=parse("true");
    restore(game,demanding);CHECK(game.audience().pactDemand);
    restore(game,game.snapshot());answer(game,"accept");
    CHECK(!game.atPeace(0,3) && game.audience().offer=="demand_advance");
    restore(game,game.snapshot());answer(game,"accept");CHECK(game.knows("pottery",2) && game.audience().offer=="peace");
}
void treatyPolitics(const Rules& rules,const Limits& limits,J fixture) {
    auto& scene=field(fixture,"setup");field(scene,"turn")=parse("35");
    auto& units=field(scene,"units");
    field(units.array[1],"x")=parse("7");field(units.array[1],"y")=parse("5");
    field(units.array[0],"type").str="armor";
    field(field(scene,"foreign_knowledge").array[0],"known")=parse(R"(["pottery","alphabet"])");
    field(scene,"foreign_treasuries")=parse(R"([{"owner":2,"money":500}])");
    field(scene,"rival_contacts")=parse("[[2,3,true]]");field(scene,"peace_treaties")=parse("[[0,2],[2,3]]");
    Game game(rules,limits);position(game,fixture);
    auto answer=[](Game& who,const char* value){order(who,{Order::Audience,0,2,0,value});};
    answer(game,"request");answer(game,"receive");CHECK(game.audienceCanNegotiate());
    answer(game,"terms");Game wealthy(rules,limits);restore(wealthy,game.snapshot());answer(wealthy,"levy");
    CHECK(wealthy.money()>500 && wealthy.money()+wealthy.money(2)==1000 && wealthy.atPeace(0,2));
    answer(game,"hire");restore(game,game.snapshot());
    const auto partner=game.participant(3)->civilization;answer(game,partner.c_str());CHECK(game.audience().offer=="hire_quote" && game.audience().gold==100);
    restore(game,game.snapshot());answer(game,"accept");
    CHECK(game.money()==400 && game.money(2)==600 && game.atPeace(2,3));
    J native;CHECK(scrp::Json::parseAsset("treaty_politics.json",native));
    for (const auto& quote:native["quotes"].array) {
        auto script=fixture;auto& setup=field(script,"setup");
        field(field(setup,"foreign_treasuries").array[0],"money")=quote["treasury"];
        auto& army=field(setup,"units").array;
        field(army[2],"type").str="armor";
        const int force=rules.units[size_t(rules.unit("armor"))].attack+rules.units[size_t(rules.unit("armor"))].defense;
        const auto defender=army[2];
        for (int i=1;i<quote["force"].asInt()/force;++i) {
            auto u=defender;field(u,"id")=parse(std::to_string(50+i));army.push_back(std::move(u));
        }
        Game agreement(rules,limits);position(agreement,script);
        answer(agreement,"request");answer(agreement,"receive");answer(agreement,"terms");answer(agreement,"hire");
        answer(agreement,"back");CHECK(agreement.audience().offer=="terms");answer(agreement,"hire");answer(agreement,partner.c_str());
        CHECK(agreement.audience().gold==uint64_t(quote["price"].asInt()));
        const auto treasury=agreement.money();answer(agreement,"accept");
        CHECK(agreement.money()==(treasury>=uint64_t(quote["price"].asInt()) ? treasury-quote["price"].asInt() : treasury));
    }
    auto treacherous=rules;treacherous.rivalCouncil.surpriseRange=1;
    field(scene,"surprise_attacks")=parse("[[2,false]]");
    auto& sentry=field(scene,"units").array[1];field(sentry,"x")=parse("24");field(sentry,"y")=parse("12");
    Game surprise(treacherous,limits);position(surprise,fixture);CHECK(surprise.atPeace(2,0));
    round(surprise);CHECK(!surprise.atPeace(2,0) && surprise.atPeace(0,2));
    restore(surprise,surprise.snapshot());CHECK(!surprise.atPeace(2,0) && surprise.atPeace(0,2));
}
void worldPhase(const Rules& rules,const Limits& limits) {
    J reference;CHECK(scrp::Json::parseAsset("rival_strategy.json",reference));
    Game game(rules,limits);
    for (size_t i=0;i<reference["rounds"].size();++i) {
        const auto& row=reference["rounds"].at(i);
        if (i%3==0) {
            auto script=parse(R"({"commands":[],"setup":{"campaign_turns":true,"default_terrain":"grassland","explored":false,"cities":[],"units":[{"id":1,"type":"settlers","x":4,"y":5}]}})");
            auto& scene=field(script,"setup");
            field(scene,"turn")=row["turn"];field(scene,"year")=row["year"];field(scene,"random_state")=row["seed"];
            position(game,script);auto saved=game.snapshot();field(field(saved,"setup"),"next_historian")=parse("900");restore(game,saved);
        }
        round(game);
        const auto saved=game.snapshot();uint64_t state=0,wanted=0;
        CHECK(scrp::Json::readUInt64(saved["random_state"],state) && scrp::Json::readUInt64(row["after"],wanted));
        if (state!=wanted || game.year()!=row["date"].asInt()) throw std::runtime_error("DOS world phase on turn "+encoded(row["turn"])+" expected "+std::to_string(wanted)+" got "+std::to_string(state));
        restore(game,saved);
    }
}
void palaceAndTreasury(const Rules& rules,const Limits& limits,J fixture) {
    auto& setup=field(fixture,"setup");
    field(setup,"palace_awards")=parse("5");
    Game game(rules,limits);position(game,fixture);
    CHECK(!game.canExtendPalace(1) && !game.canExtendPalace(0) && !game.palaceSprite(4));
    CHECK(game.extendPalace(4,2) && game.palaceSprite(4)==std::make_optional(std::make_pair(2,2)));
    CHECK(game.extendPalace(3,1) && game.palaceSprite(3)==std::make_optional(std::make_pair(1,0)));
    CHECK(game.extendPalace(2,0) && game.palaceSprite(3)==std::make_optional(std::make_pair(1,1)));
    CHECK(game.extendPalace(4,2) && game.palaceSprite(4)==std::make_optional(std::make_pair(2,7)));
    CHECK(!game.extendPalace(9,1) && game.extendPalace(9,0) && !game.canExtendPalace(4));
    const auto saved=game.snapshot();Game loaded(rules,limits);restore(loaded,saved);
    CHECK(loaded.palaceSprite(4)==game.palaceSprite(4) && !loaded.canExtendPalace(4));
    J reference;CHECK(scrp::Json::parseAsset("rival_strategy.json",reference));
    for (const auto& row:reference["treasury"].array) {
        const int balance=row["balance"].asInt(),opening=row["opening"].asInt(),towns=row["towns"].asInt();
        const bool expected=row["warning"].boolean;
        auto script=fixture;auto& scene=field(script,"setup");
        field(scene,"money")=parse(std::to_string(balance));field(scene,"round_treasury")=parse(std::to_string(opening));
        if (towns==2) field(scene,"cities").array.push_back(parse(R"({"id":44,"x":10,"y":5,"name":"Ostia","production":"settlers"})"));
        Game turn(rules,limits);position(turn,script);const auto checkpoint=turn.snapshot();restore(turn,checkpoint);
        round(turn);
        const bool warned=std::any_of(turn.turnEvents().begin(),turn.turnEvents().end(),[](const TurnEvent& e){return e.key=="world.treasury_warning";});
        CHECK(warned==expected);
    }
}
void sightMasks(const Rules& rules,const Limits& limits,const J& fixture) {
    J cases;CHECK(scrp::Json::parseAsset("campaign_sight.json",cases));
    for (const auto& row:cases.array) {
        auto script=fixture;auto& scene=field(script,"setup");
        field(scene,"cities")=parse("[]");field(scene,"foreign_exploration")=parse("[]");field(scene,"default_terrain")=parse(R"("ocean")");
        auto squares=parse("[]");
        for (const auto& xy:row["land"].array) {
            auto square=parse(R"({"x":0,"y":0,"terrain":"grassland"})");
            field(square,"x")=xy.at(0);field(square,"y")=xy.at(1);squares.array.push_back(std::move(square));
        }
        field(scene,"tiles")=std::move(squares);
        const int owner=row["human"].boolean ? 0 : 2;
        auto unit=parse(R"([{"id":1,"owner":0,"type":"militia","x":0,"y":0}])");
        auto& mover=unit.array[0];field(mover,"owner")=parse(std::to_string(owner));field(mover,"type")=row["unit"];
        field(mover,"x")=row["center"].at(0);field(mover,"y")=row["center"].at(1);
        field(scene,"units")=std::move(unit);
        Game game(rules,limits);position(game,script);
        std::set<std::pair<int,int>> expected={{row["center"].at(0).asInt(),row["center"].at(1).asInt()}};
        for (const auto& xy:row["visible"].array) expected.emplace(xy.at(0).asInt(),xy.at(1).asInt());
        for (int y=0;y<rules.height;++y) for (int x=0;x<rules.width;++x)
            if (game.exploredBy(owner,x,y)!=bool(expected.count({x,y})))
                throw std::runtime_error(row["unit"].str+" exploration at "+std::to_string(x)+","+std::to_string(y)+" expected "+std::to_string(expected.count({x,y})));
    }
}
void fullRosters(const Rules& rules,const Limits& limits) {
    for (const char* tribe:{"romans","babylonians","english"}) {
        Game game(rules,limits),loaded(rules,limits);
        game.newGame(117,tribe,2,"",{},7);
        CHECK(game.participants().size()==7);
        for (int i=0;i<5;++i) {
            restore(loaded,game.snapshot());round(game);round(loaded);
            while (game.audience().owner>=0) {
                const int owner=game.audience().owner;
                order(game,{Order::Audience,0,owner,0,"decline"});order(loaded,{Order::Audience,0,owner,0,"decline"});
            }
            CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
        }
        CHECK(game.turn()==5);
    }
}
void exploration(const Rules& rules,const Limits& limits,J script) {
    auto& setup=field(script,"setup");
    field(setup,"default_terrain")=parse(R"("ocean")");
    field(setup,"cities")=parse(R"([{"id":10,"name":"Rome","x":10,"y":12,"production":"militia"}])");
    field(setup,"tiles")=parse(R"([{"x":10,"y":12,"terrain":"grassland"},{"x":8,"y":11,"explored":true},{"x":2,"y":5,"terrain":"hills"},{"x":3,"y":5,"terrain":"grassland"}])");
    field(setup,"units")=parse(R"([{"id":1,"type":"cruiser","x":0,"y":5},{"id":2,"type":"cruiser","owner":2,"x":40,"y":30}])");
    Game g(rules,limits);position(g,script);
    CHECK(g.exploredBy(0,rules.width-2,3) && !g.exploredBy(0,2,5) && !g.exploredBy(0,3,5));
    CHECK(!g.exploredBy(0,8,10) && g.observes(0,8,11) && !g.exploredBy(0,8,12)); // The city watches previously explored radius squares.
    CHECK(g.observes(2,42,32) && !g.exploredBy(0,42,32) && !g.observes(2,0,5));
    auto land=script;auto& p=field(land,"setup");
    field(p,"default_terrain")=parse(R"("grassland")");
    field(p,"units")=parse(R"([{"id":1,"type":"cavalry","x":10,"y":10}])");
    field(p,"cities")=parse(R"([{"id":10,"owner":2,"name":"West","x":12,"y":10,"population":4,"production":"settlers"}])");
    position(g,land);
    CHECK(!cityKnownOnMap(*g.cityAt(12,10),g.tile(12,10),false));
    order(g,{Order::Move,1,1,0});CHECK(g.cityAt(12,10)->lastSeenPopulation==4);
    order(g,{Order::Move,1,-1,0});auto saved=g.snapshot();
    field(field(saved,"cities").array[0],"population")=parse("6");
    auto& square=field(saved,"tiles").array.at(size_t(10)*rules.width+12);
    square.array[2]=parse("1");square.array.push_back(parse("0"));
    restore(g,saved);
    CHECK(g.tile(12,10)->road && !g.tile(12,10)->asSeen(false).road);
    restore(g,g.snapshot());CHECK(!g.tile(12,10)->asSeen(false).road);
    CHECK(g.cityAt(12,10)->population==6 && g.cityAt(12,10)->lastSeenPopulation==4 && !g.observes(0,12,10));
}
void barbarians(const Rules& rules,const Limits& limits,const J& base) {
    J native;CHECK(scrp::Json::parseAsset("barbarian_outcomes.json",native));
    for (const auto& row:native["towns"].array) {
        auto script=base;auto& setup=field(script,"setup");auto& towns=field(setup,"cities");
        const auto size=row["size"].asInt();
        field(towns.array[0],"population")=parse(std::to_string(9*size-1));
        field(towns.array[1],"population")=row["size"];
        field(towns.array[2],"x")=parse("40");
        field(towns.array[1],"owner")=parse("0");field(towns.array[1],"buildings")=parse("[]");
        auto units=parse(R"([{"id":1,"type":"militia","x":4,"y":5},{"id":2,"owner":1,"type":"militia","x":23,"y":12}])");
        field(units.array[1],"owner")=parse(std::to_string(rules.civilizations.size()));
        field(units.array[1],"type")=row["unit"];field(setup,"units")=units;
        Game g(rules,limits);position(g,script);const auto gold=g.money();round(g);
        CHECK(g.money(g.barbarianOwner())==uint64_t(row["raider_gold"].asInt()));
        const auto* c=g.cityAt(24,12);
        const auto n=uint64_t(row["survivors"].asInt());
        if (!n) CHECK(!c);else CHECK(c && c->owner==g.barbarianOwner() && c->population==n);
        const auto plunder=std::find_if(g.turnEvents().begin(),g.turnEvents().end(),[](const TurnEvent& e){
            return e.key.find("captur")!=std::string::npos || e.key.find("razed")!=std::string::npos;
        });
        if (plunder!=g.turnEvents().end()) {
            const auto taxation=std::find(plunder->arguments.begin(),plunder->arguments.end(),
                std::make_pair(std::string("gold"),std::to_string(row["victim_cost"].asInt())));
            CHECK(taxation!=plunder->arguments.end());
        }
        CHECK(g.money()<gold);
        Game copy(rules,limits);restore(copy,g.snapshot());CHECK(encoded(copy.snapshot())==encoded(g.snapshot()));
    }
    for (const auto& row:native["ransom"].array) {
        auto script=base;auto& setup=field(script,"setup");
        const int victor=row["winner"].asInt()==1 ? 0 : 2;
        const int band=int(rules.civilizations.size());
        auto units=parse(R"([{"id":1,"type":"armor","x":12,"y":12},{"id":2,"type":"diplomat","x":13,"y":12,"activity":"fortified"}])");
        field(units.array[0],"owner")=parse(std::to_string(victor));field(units.array[1],"type")=row["unit"];
        field(units.array[1],"owner")=parse(std::to_string(row["barbarian"].boolean ? band : 3));
        field(setup,"units")=std::move(units);
        field(setup,"hostilities")=parse("[[2,3,true,true],[3,2,true,true]]");
        field(setup,"diplomatic_contacts")=parse(R"([{"owner":3,"turn":4,"received":true}])");
        auto control=rules;control.huts.leaderRansom=0;
        Game game(rules,limits),baseline(control,limits);position(game,script);position(baseline,script);
        for (Game* side:{&game,&baseline}) {
            if (victor) round(*side);else order(*side,{Order::Move,1,1,0});
        }
        if (game.unit(2)) throw std::runtime_error("Leader comparison did not reach battle: "+encoded(row));
        CHECK(game.money(victor)==baseline.money(victor)+uint64_t(row["ransom"].asInt()));
        const bool report=std::any_of(game.turnEvents().begin(),game.turnEvents().end(),[](const auto& e){
            return e.key=="world.barbarian_ransom" && e.focus==std::make_pair(13,12);
        });
        CHECK(report==(!victor && row["ransom"].asInt()!=0));
    }
}
void warSupport(const Rules& rules,const Limits& limits,J fixture) {
    auto& scene=field(fixture,"setup");field(scene,"turn")=parse("8");
    field(field(scene,"cities").array[2],"x")=parse("39");
    field(field(scene,"units").array[2],"x")=parse("39");
    field(scene,"peace_treaties")=parse("[[0,3]]");
    field(scene,"foreign_treasuries")=parse(R"([{"owner":2,"money":600}])");
    field(scene,"hostilities")=parse("[[2,3,true,false],[3,2,true,false]]");
    const std::map<int,std::string> military={{2,"militia"},{3,"phalanx"},{4,"legion"},{5,"chariot"},{15,"armor"}};
    J cases;CHECK(scrp::Json::parseAsset("rival_interventions.json",cases));
    for (const auto& row:cases.array) {
        field(field(scene,"units").array[2],"type").str=military.at(row["force"].asInt());
        Game game(rules,limits),copy(rules,limits);position(game,fixture);order(game,{Order::EndTurn});
        const auto offer=game.audience();CHECK(offer.offer==row["offer"].str);
        if (!offer.offer.empty()) {
            CHECK(offer.owner==2 && offer.target==3 && !offer.received);
            restore(copy,game.snapshot());order(copy,{Order::Audience,0,2,0,"decline"});
            order(game,{Order::Audience,0,2,0,"receive"});const auto saved=game.snapshot();
            restore(game,saved);order(game,{Order::Audience,0,2,0,row["response"].boolean ? "accept" : "leave"});
            CHECK(game.money()==copy.money()+uint64_t(row["received"].asInt()));
            CHECK(game.money(2)==copy.money(2)+uint64_t(row["paid"].asInt()));
        }
        CHECK(game.atPeace(0,2)==row["peace"].at(0).boolean && game.atPeace(0,3)==row["peace"].at(1).boolean);
        const auto saved=game.snapshot();const auto& relations=saved["hostilities"].array;
        CHECK(std::any_of(relations.begin(),relations.end(),[](const auto& v){return v.at(0).asInt()==3 && !v.at(1).asInt() && v.at(3).boolean;})==row["grudge"].boolean);
    }
}
void specialProduction(const Rules& rules,const Limits& limits,J fixture) {
    auto& setup=field(fixture,"setup");auto& towns=field(setup,"cities");auto& foreign=field(setup,"foreign_knowledge");
    field(foreign.array[0],"known")=parse(R"(["trade","writing","the_republic"])");
    field(towns.array[1],"shields")=parse("80");field(towns.array[1],"production")=parse(R"("caravan")");
    Game game(rules,limits);position(game,fixture);round(game);
    CHECK(game.cityAt(24,12)->tradeRoutes==std::vector<EntityId>{30});
    CHECK(std::none_of(game.units().begin(),game.units().end(),[&](const auto& u){return u.owner==2 && rules.units[size_t(u.type)].ability=="caravan";}));
    field(towns.array[1],"production")=parse(R"("diplomat")");
    field(field(setup,"units").array[1],"x")=parse("7");field(field(setup,"units").array[1],"y")=parse("5");
    field(field(setup,"units").array[0],"x")=parse("4");
    field(setup,"diplomatic_contacts")=parse(R"([{"owner":2,"turn":4,"received":true}])");
    position(game,fixture);round(game);
    auto envoy=std::find_if(game.units().begin(),game.units().end(),[&](const auto& u){return u.owner==2 && rules.units[size_t(u.type)].ability=="diplomat";});
    CHECK(game.cityAt(4,5)->technologyStolen || (envoy!=game.units().end() && envoy->goTo==std::make_pair(4,5)));
    field(setup,"peace_treaties")=parse("[[0,2]]");position(game,fixture);round(game);
    CHECK(!game.cityAt(4,5)->technologyStolen && game.cityAt(24,12)->shields>=80);
}
void spaceProduction(const Rules& rules,const Limits& limits,J fixture) {
    J rows;CHECK(scrp::Json::parseAsset("rival_space_production.json",rows));
    auto& scene=field(fixture,"setup");field(scene,"year")=parse("1950");
    field(scene,"known_technologies")=parse(R"(["space_flight"])");
    field(field(scene,"foreign_knowledge").array[0],"known")=parse(R"(["space_flight","plastics","robotics","the_republic"])");
    field(field(scene,"cities").array[0],"buildings")=parse(R"(["palace","apollo_program"])");
    field(field(scene,"cities").array[2],"x")=parse("40");field(field(scene,"units").array[2],"x")=parse("40");
    const std::array<std::string,3> products={"ss_structural","ss_component","ss_module"};
    for (const auto& row:rows.array) {
        auto script=fixture;auto& setup=field(script,"setup");
        auto& city=field(setup,"cities").array[1];const int k=row["kind"].asInt();
        field(city,"shields")=parse("1000");field(city,"production").str=products[size_t(k)];
        auto programs=parse(R"([{"owner":2,"parts":[],"launched":false,"arrival":1990}])");
        field(programs.array[0],"parts")=row["parts"];if (row["near"].boolean) field(programs.array[0],"arrival")=parse("1958");
        field(setup,"rival_spacecraft")=std::move(programs);
        Game game(rules,limits);position(game,script);CHECK(game.canProduce(20,products[size_t(k)]));
        round(game);const auto saved=game.snapshot();const auto& ship=saved["rival_spacecraft"].at(0);
        const auto& parts=ship["parts"];const bool fitted=row["code"].asInt()==0;
        CHECK(parts.size()==row["parts"].size()+size_t(fitted));
        if (fitted) {
            CHECK(std::any_of(parts.array.begin(),parts.array.end(),[&](const auto& p){return encoded(p)==encoded(row["part"]);}));
            uint64_t arrival=0;
            if (!scrp::Json::readUInt64(ship["arrival"],arrival) || arrival!=uint64_t(row["arrival"].asInt()))
                throw std::runtime_error("Rival spacecraft ETA "+std::to_string(arrival)+" differs from DOS: "+encoded(row));
        }
        if (!fitted && k<2) CHECK(game.cityAt(24,12)->shields>0);
        CHECK(std::none_of(game.spaceship().begin(),game.spaceship().end(),[](uint64_t n){return n!=0;}));
        Game resumed(rules,limits);restore(resumed,saved);CHECK(encoded(resumed.snapshot())==encoded(saved));
        const bool launch=fitted && row["success"].asInt()>=40;
        CHECK(ship["launched"].boolean==launch);
        if (launch) CHECK(!resumed.canProduce(20,"ss_structural"));
    }
}
void bomberPlans(const Rules& rules,const Limits& limits,J fixture) {
    J oracle;CHECK(scrp::Json::parseAsset("rival_strategy.json",oracle));
    for (const auto& row:oracle["bomber_missions"].array) {
        const auto& u=row["unit"];
        std::vector<LandMission> missions;
        for (const auto& m:row["tasks"].array) missions.push_back({m.at(0).asInt(),m.at(1).asInt(),m.at(2).asInt(),
            m.at(3).asInt(),m.at(4).asInt(),uint64_t(m.at(5).asInt())});
        CHECK(selectLandMission(rules.rivalMissions,missions,u.at(0).asInt(),80,true,u.at(1).asInt(),u.at(2).asInt(),
            u.at(3).asInt(),u.at(4).asInt(),u.at(5).boolean,u.at(6).boolean,8,row["turn"].asInt())==row["selected"].asInt());
    }
    auto& setup=field(fixture,"setup");field(setup,"explored")=parse("true");
    field(setup,"cities")=parse(R"([{"id":10,"x":26,"y":12,"name":"Port","production":"settlers"},{"id":20,"owner":2,"name":"East","x":24,"y":12,"production":"settlers"}])");
    field(setup,"units")=parse(R"([{"id":1,"type":"militia","x":26,"y":12,"activity":"fortified","seen_by":[2]},{"id":2,"owner":2,"type":"bomber","x":24,"y":12,"fuel":2,"goto_destination":{"x":26,"y":12}}])");
    Game game(rules,limits);position(game,fixture);Game loaded(rules,limits);restore(loaded,game.snapshot());
    CHECK(loaded.unit(2)->goTo==std::make_optional(std::make_pair(26,12)));
    round(game);round(loaded);CHECK(encoded(game.snapshot())==encoded(loaded.snapshot()));
    CHECK(std::any_of(game.worldActions().begin(),game.worldActions().end(),[](const WorldAction& a){return a.kind==WorldActionKind::Battle && a.actor==2;}));
}
void missileOrders(const Rules& rules,const Limits& limits,const J& fixture) {
    J reference;CHECK(scrp::Json::parseAsset("rival_strategy.json",reference));
    for (const auto& row:reference["missiles"].array) {
        const auto mode=row["mode"].str;
        auto script=fixture;
        auto& setup=field(script,"setup");
        auto& towns=field(setup,"cities");
        field(towns.array[2],"x")=parse("40");
        auto target=parse(R"({"id":40,"name":"Port","x":15,"y":12,"population":22,"production":"settlers","buildings":[]})");
        if (mode=="intercept") field(target,"buildings")=parse(R"(["sdi_defense"])");
        const int x=mode=="out_of_range" ? 4 : 15;
        field(target,"x")=parse(std::to_string(x));
        field(target,"population")=parse(mode=="tiny" ? "4" : mode=="below_score" ? "16" : "22");
        towns.array.push_back(target);
        if (mode=="two_targets" || mode=="equal_targets") {
            field(target,"x")=parse("27");field(target,"y")=parse("20");field(target,"id")=parse("41");
            field(target,"population")=parse(mode=="two_targets" ? "24" : "22");towns.array.push_back(target);
        }
        if (mode=="grudge") field(setup,"hostilities")=parse("[[2,0,false,true]]");
        if (mode!="unwarned") field(setup,"nuclear_warnings")=parse("[2]");
        if (mode=="peace") field(setup,"peace_treaties")=parse("[[0,2]]");
        auto units=parse(R"([{"id":1,"type":"armor","x":15,"y":12,"activity":"fortified"},{"id":2,"owner":2,"type":"nuclear","x":24,"y":12},{"id":3,"owner":3,"type":"militia","x":40,"y":12,"activity":"fortified"}])");
        field(units.array[0],"x")=parse(std::to_string(x));
        int nextId=50;
        auto addUnit=[&](int owner,const char* type,int ux,int uy) {
            auto u=parse(R"({"activity":"fortified"})");
            field(u,"id")=parse(std::to_string(nextId++));field(u,"owner")=parse(std::to_string(owner));
            field(u,"type")=parse(std::string("\"")+type+"\"");field(u,"x")=parse(std::to_string(ux));field(u,"y")=parse(std::to_string(uy));
            units.array.push_back(std::move(u));
        };
        if (mode=="neutral" || mode=="friendly") addUnit(mode=="neutral" ? 3 : 2,"militia",x+1,12);
        if (mode=="blocked_north") addUnit(0,"militia",x,11);
        if (mode=="surrounded") for (int dx=-1;dx<=1;++dx) for (int dy=-1;dy<=1;++dy) if (dx || dy) addUnit(0,"militia",x+dx,12+dy);
        if (mode=="strong" || mode=="deterrence" || mode=="grudge") addUnit(2,"armor",24,12);
        if (mode=="strong" || mode=="grudge") addUnit(2,"armor",24,12);
        if (mode=="deterrence") addUnit(0,"nuclear",4,5);
        if (mode!="reserve") units.array.push_back(parse(R"({"id":4,"owner":2,"type":"nuclear","x":24,"y":12})"));
        field(setup,"units")=std::move(units);
        Game game(rules,limits),reloaded(rules,limits);position(game,script);
        restore(reloaded,game.snapshot());round(game);round(reloaded);
        CHECK(encoded(game.snapshot())==encoded(reloaded.snapshot()));
        const size_t missiles=std::count_if(game.units().begin(),game.units().end(),[&](const Unit& u){
            return u.owner==2 && rules.units[size_t(u.type)].ability=="nuclear";
        });
        const bool fired=row["target"].isArray();
        if (missiles!=size_t(mode=="reserve" || fired ? 1 : 2)) throw std::runtime_error("DOS missile order mismatch: "+mode);
        if (fired) {
            const auto* city=game.cityAt(row["target"].at(0).asInt(),row["target"].at(1).asInt());
            CHECK(city && city->population<18);
            const auto& actions=game.worldActions();
            const auto blast=std::find_if(actions.begin(),actions.end(),[&](const WorldAction& a){
                return a.kind==WorldActionKind::Nuclear && a.x==city->x && a.y==city->y;
            });
            CHECK(blast!=actions.end() && blast->visible && blast->battleCue==5);
            if (city->x==x) {
                CHECK(blast!=actions.begin());
                const auto& opening=*std::prev(blast);
                CHECK(opening.kind==WorldActionKind::Battle && opening.actor==blast->actor && opening.visible);
            }
        }
        CHECK(bool(game.unit(1))==(!fired || row["target"].at(0).asInt()!=x));
    }
}
void disasters(const Rules& original,const Limits& limits,J fixture) {
    auto& scene=field(fixture,"setup");field(scene,"turn")=parse("52");
    // Both native disaster targets have twelve field workers and no entertainers.
    field(scene,"explored")=parse("true");
    field(scene,"known_technologies")=parse(R"(["construction","masonry","ceremonial_burial","pottery"])");
    field(scene,"cities")=parse(R"([{"id":10,"name":"East","x":5,"y":5,"population":12,"production":"settlers","buildings":["library"]},{"id":20,"name":"West","x":14,"y":10,"population":12,"production":"settlers","buildings":["library"]}])");
    field(scene,"units")=parse(R"([{"id":1,"type":"militia","x":5,"y":5}])");
    J cases;CHECK(scrp::Json::parseAsset("city_disasters.json",cases));
    for (const auto& row:cases.array) {
        const auto type=original.disasters.outcomes.at(size_t(row["index"].asInt()));
        const bool protectedCity=row["protected"].boolean;
        auto rules=original;rules.disasters.citySlots=2;rules.disasters.outcomes={type};
        if (protectedCity && type=="unrest") rules.policies["initial_content"]=30;
        auto towns=scene["cities"];
        for (auto& c:towns.array) {
            field(c,"food")=parse("18");field(c,"shields")=parse("20");
            if (protectedCity) field(c,"buildings")=parse(R"(["library","barracks","temple","granary","city_walls","aqueduct"])");
        }
        auto script=fixture;auto& setup=field(script,"setup");field(setup,"cities")=std::move(towns);
        const auto ground=type=="earthquake" ? (protectedCity ? "grassland" : "hills") :
            type=="flood" ? "river" : type=="volcano" ? "mountains" : "ocean";
        auto squares=parse(R"([{"x":5,"y":6,"terrain":"ocean"},{"x":14,"y":11,"terrain":"ocean"}])");
        for (auto& item:squares.array) field(item,"terrain").str=ground;
        field(setup,"tiles")=std::move(squares);
        Game g(rules,limits),copy(rules,limits);position(g,script);
        auto before=g.snapshot();field(before,"research")=parse("1");
        restore(g,before);restore(copy,before);
        order(g,{Order::EndTurn});order(copy,{Order::EndTurn});CHECK(encoded(g.snapshot())==encoded(copy.snapshot()));
        const auto* city=g.cityAt(14,10);CHECK(city && g.researchPhasePaused());
        if (city->population!=uint64_t(row["population"].asInt()) || city->food!=uint64_t(row["food"].asInt()) ||
            city->shields!=uint64_t(row["shields"].asInt()) || bool(city->buildings.count("library"))!=row["library"].boolean)
            throw std::runtime_error("City disaster mismatch: "+encoded(row));
        const auto expected="world.disaster_"+type;
        const bool visible=std::any_of(g.turnEvents().begin(),g.turnEvents().end(),[&](const auto& e){return e.focus==std::make_pair(14,10) &&
            (e.key==expected || (type=="unrest" && (e.key=="world.disaster_riot" || e.key=="world.disaster_corruption" || e.key=="world.disaster_scandal")));});
        CHECK(visible!=protectedCity);
    }
}
void reports(const Rules& rules,const Limits& limits,const J& script) {
    namespace fs=std::filesystem;
    const auto dir=fs::temp_directory_path()/("firstdawn-reports-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);scrp::SaveStore store(dir.string());
    Game g(rules,limits);position(g,script);std::string error;
    const std::vector<TurnEvent> screen={{"world.rival_peace",{{"civilization","greeks"},{"donor","romans"}}},
        {"world.pirates_land",{{"city","West"}},std::make_pair(24,12)}};
    CHECK(g.save(store,"slot",error,screen));
    std::vector<TurnEvent> actual;Game loaded(rules,limits);CHECK(loaded.load(store,"slot",error,&actual));
    CHECK(actual.size()==2 && actual.front().arguments==screen.front().arguments && actual.back().focus==screen.back().focus);
    CHECK(loaded.save(store,"slot",error) && loaded.load(store,"slot",error,&actual) && actual.empty());
    fs::remove_all(dir);
}
void council(const Rules& rules,const Limits& limits,const J& fixture) {
    Game g(rules,limits),copy(rules,limits);position(g,fixture);
    CHECK(!g.hasContact(2,3) && !g.atPeace(2,3) && !g.exploredBy(0,24,12));
    round(g);
    CHECK(g.hasContact(2,3) && g.hasContact(3,2) && g.atPeace(2,3));
    CHECK(g.knows("writing",3) && g.knows("pottery",2));
    CHECK(!g.knows("writing") && !g.hasContact(0,3));
    const auto saved=g.snapshot();restore(copy,saved);
    CHECK(encoded(saved)==encoded(copy.snapshot()));
    round(g);round(copy);CHECK(encoded(g.snapshot())==encoded(copy.snapshot()));
    auto broken=saved;
    field(broken,"rival_contacts")=parse("[[3,2,true]]");
    const auto before=encoded(copy.snapshot());std::string error;
    CHECK(!copy.restore(broken,error) && encoded(copy.snapshot())==before);
    auto old=saved;
    auto& policies=field(old,"rules").object;
    policies.erase(std::remove_if(policies.begin(),policies.end(),[](const auto& p){return p.first=="rival_council";}),policies.end());
    auto& entries=old.object;
    entries.erase(std::remove_if(entries.begin(),entries.end(),[](const auto& p){return p.first=="rival_contacts";}),entries.end());
    restore(copy,old);CHECK(!copy.hasContact(2,3) && copy.atPeace(2,3));
}
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets") && scrp::Vfs::mountDir("tests/fixtures"));
        Rules rules;Limits limits;std::string error;CHECK(rules.load(error) && limits.load(error));
        J fixture;CHECK(scrp::Json::parseAsset("independent_turns.json",fixture));
        council(rules,limits,fixture);nativeCouncils(rules,limits,fixture);humanTrade(rules,limits,fixture);concessions(rules,limits,fixture);treatyPolitics(rules,limits,fixture);
        worldPhase(rules,limits);palaceAndTreasury(rules,limits,fixture);warSupport(rules,limits,fixture);specialProduction(rules,limits,fixture);spaceProduction(rules,limits,fixture);bomberPlans(rules,limits,fixture);missileOrders(rules,limits,fixture);disasters(rules,limits,fixture);
        sightMasks(rules,limits,fixture);fullRosters(rules,limits);exploration(rules,limits,fixture);barbarians(rules,limits,fixture);reports(rules,limits,fixture);
        std::cout<<"Independent campaign comparisons passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
