#include "SeaWorld.h"
#include "DevelopmentWorld.h"

using namespace fleettest;
namespace {
void restore(Game& game,const J& saved) {
    std::string error;
    if (!game.restore(saved,error)) throw std::runtime_error(error);
}
void starts(Rules rules,const Limits& limits,const J& cases) {
    rules.rivalOpening.enabled=false;
    field(field(rules.source,"rival_opening"),"enabled").boolean=false;
    for (const auto& row:cases.array) {
        const auto& settings=row["settings"];
        WorldSettings world{settings.at(0).asInt(),settings.at(1).asInt(),settings.at(2).asInt(),settings.at(3).asInt()};
        const int human=row["human"].asInt(),count=row["count"].asInt();
        const auto name=[&](int id){return rules.competition.slots.at(size_t(id%8-1)).at(size_t(id/8));};
        const uint32_t seed=uint32_t(row["seed"].number);
        const auto generated=prepareCivilizations(rules,seed,generateWorld(rules,seed,world),name(human),count);
        const auto bonuses=evaluateStartingBonuses(rules,generated);
        CHECK(bonuses.randomState==uint32_t(row["state"].number));
        Game g(rules,limits);
        const std::string leader=human<8 ? "Player" : rules.civilizations.at(size_t(rules.civilization(name(human)))).leader;
        g.newGame(seed,name(human),2,human<8 ? leader : "",world,count);
        CHECK(g.leader()==leader && g.competition()==count && g.participants().size()==row["players"].size());
        for (size_t i=0;i<row["players"].size();++i) {
            const auto& p=row["players"].at(i);
            const int slot=p.at(0).asInt(),owner=slot==human%8 ? 0 : slot;
            const auto* civ=g.participant(owner);
            CHECK(civ && civ->slot==slot && civ->civilization==name(p.at(1).asInt()) && civ->x==p.at(2).asInt() && civ->y==p.at(3).asInt());
            const auto& pkg=bonuses.packages.at(i);
            CHECK(pkg.owner==owner && pkg.score==p.at(4).asInt() && pkg.settlers==p.at(5).asInt());
            CHECK(std::count_if(g.units().begin(),g.units().end(),[&](const Unit& u){
                return u.owner==owner && u.x==civ->x && u.y==civ->y && rules.units.at(size_t(u.type)).foundCity;
            })==pkg.settlers);
            CHECK(pkg.technologies.size()==p.at(6).size());
            for (size_t j=0;j<pkg.technologies.size();++j) {
                const auto& tech=rules.technologies.at(size_t(rules.research.offerOrder.at(p.at(6).at(j).asInt()))).id;
                CHECK(pkg.technologies[j]==tech && g.knows(tech,owner));
            }
        }
        const auto snap=g.snapshot();restore(g,snap);CHECK(encode(g.snapshot())==encode(snap));
    }
}
void research(Rules rules,const Limits& limits,const J& rows) {
    useDevelopmentWorld(rules);
    for (const auto& row:rows.array) {
        Game g(rules,limits);g.newGame(1,"romans",row["difficulty"].asInt());
        auto snap=g.snapshot();
        auto& known=field(field(snap,"knowledge"),"known");known=json("[]");
        auto& initial=field(snap,"starting_knowledge");initial=json(R"([{"owner":0,"known":[]}])");
        auto& initialKnown=field(initial.array.front(),"known");
        const int delta=1+int(row["known"].size())-row["count"].asInt();
        for (const auto& n:row["known"].array) {
            J id;id.type=J::Type::String;id.str=rules.technologies.at(size_t(rules.research.offerOrder.at(n.asInt()))).id;
            known.array.push_back(id);
            if (int(initialKnown.size())<delta) initialKnown.array.push_back(id);
        }
        if (delta<0) {
            known.array.push_back(json(R"("future_tech")"));
            field(snap,"future_technologies")=number(-delta);
        }
        field(snap,"free_advances")=number(1);restore(g,snap);
        CHECK(g.researchAdvanceCount()==uint64_t(row["count"].asInt()));
        auto compare=[&](const J& expected) {
            std::vector<size_t> entries;
            for (const auto& n:expected.array) entries.push_back(size_t(rules.research.offerOrder.at(n.asInt())));
            if (entries.empty()) entries.push_back(size_t(rules.technology("future_tech")));
            CHECK(g.researchChoices()==entries);
        };
        compare(row["choices"]);
        auto chosen=rules.technologies.at(g.researchChoices().front()).id;
        std::string error;CHECK(g.apply({Order::Research,0,0,0,chosen},error));
        CHECK(g.knows(chosen) && g.researchAdvanceCount()==uint64_t(row["count"].asInt()+1));
        restore(g,g.snapshot());
        compare(row.contains("after_grant") ? row["after_grant"] : row["choices"]);
    }
}
void smallIslands(const Rules& rules,const J& cases) {
    std::vector<int> stripes(4000);
    for (size_t i=0;i<stripes.size();++i) stripes[i]=rules.terrain(i%80/8%2 ? "grassland" : "ocean");
    const auto sites=evaluateWorldSites(rules,1,stripes);
    for (size_t x=0;x<80;++x) CHECK(sites.northRankOne.at(x)==(x<16));
    for (const auto& row:cases.array) {
        GeneratedWorld world;world.terrain.assign(4000,rules.terrain("ocean"));world.randomState=17;
        size_t i=0;
        for (const auto& point:row["points"].array) {
            const size_t index=size_t(point.at(1).asInt()*80+point.at(0).asInt());
            world.terrain[index]=rules.terrain("grassland");
            if (row["mode"].str=="islands" && i%4==0) world.terrain[index+1]=rules.terrain("grassland");
            ++i;
        }
        world=prepareCivilizations(rules,1,std::move(world),"romans",3);
        CHECK(world.civilizations.size()==row["players"].size() && world.randomState==uint32_t(row["state"].number));
        CHECK(evaluateStartingBonuses(rules,world).randomState==uint32_t(row["bonus_state"].number));
        std::map<int,size_t> ranks;
        std::set<size_t> unique;
        for (const auto& point:row["points"].array) {
            const auto r=world.regions[size_t(point.at(0).asInt()+80*point.at(1).asInt())];
            const int native=point.at(2).asInt();
            if (ranks.emplace(native,r).second) CHECK(unique.insert(r).second);
            CHECK(ranks.at(native)==r && world.regionSizes.at(r)==size_t(point.at(3).asInt()));
        }
    }
}

void climatePressure(const Rules& rules,const Limits& limits,const J& rows) {
    auto g=start(rules,limits,json(R"({"setup":{"default_terrain":"grassland","units":[{"id":1,"type":"settlers","x":5,"y":5}],"cities":[]},"commands":[]})"),true);
    const auto base=g.snapshot();
    for (const auto& row:rows.array) {
        auto saved=base;field(saved,"warming_events")=row.at(1);field(saved,"climate_pressure")=row.at(2);
        auto& cells=field(saved,"tiles").array;
        for (int i=0;i<row.at(0).asInt();++i) cells[size_t(i)].array[5]=number(1);
        restore(g,saved);advance(g);const auto result=g.snapshot();uint64_t events=0;
        CHECK(result["climate_pressure"].asInt()==row.at(3).asInt());
        if (result.contains("warming_events")) CHECK(scrp::Json::readUInt64(result["warming_events"],events));
        CHECK(events==uint64_t(row.at(4).asInt()));
        const auto has=[&](const char* id){return std::any_of(g.turnEvents().begin(),g.turnEvents().end(),[&](const auto& e){return e.key==id;});};
        CHECK(has("world.climate_warning")==row.at(5).boolean && has("world.global_warming")==row.at(6).boolean);
    }
}
void calendar(Rules rules,const Limits& limits,const J& rows) {
    useDevelopmentWorld(rules);
    for (const auto& row:rows.array) {
        Game g(rules,limits);g.newGame(1);auto saved=g.snapshot();
        field(saved,"year")=number(row.at(0).asInt());
        field(saved,"research")=number(1);
        field(saved,"foreign_research")=json(R"([{"owner":2,"progress":3,"future_technologies":0}])");
        if (row.at(1).boolean) field(saved,"spaceship_landing")=json(R"({"year":1700,"population":0,"success":0})");
        restore(g,saved);advance(g);
        CHECK(g.turn()==1 && g.year()==row.at(2).asInt());
        CHECK(g.research()==uint64_t(row.at(3).asInt()) && g.research(2)==3*g.research());
    }
}

void diplomats(const Rules& rules,const Limits& limits,const J& evidence) {
    auto scene=read("tests/scenarios/foreign_missions.json");
    auto base=start(rules,limits,scene,true);
    for (const auto& row:evidence["sabotage"].array) {
        auto state=base.snapshot();auto& city=field(state,"cities").array.at(1);
        const auto items=[&](int mask) {
            auto result=json("[]");
            for (size_t i=0;i<rules.specialMissions.sabotageTargets.size();++i) if (unsigned(mask)&(1u<<i)) {
                J id;id.type=J::Type::String;id.str=rules.specialMissions.sabotageTargets[i];result.array.push_back(id);
            }
            return result;
        };
        field(city,"buildings")=items(row.at(0).asInt());
        field(city,"walls").boolean=(row.at(0).asInt()&128)!=0;
        field(city,"shields")=row.at(1);field(state,"random_state")=row.at(2);
        field(state,"peace_treaties")=json("[[0,2]]");
        Game g=base;restore(g,state);const auto treasury=g.money();std::string notice;
        CHECK(g.apply({Order::Sabotage,1,1,0},notice) && !g.unit(1) && g.atPeace(0,2) && g.money()==treasury);
        const auto* result=g.cityAt(16,10);
        CHECK(result->shields==uint64_t(row.at(4).asInt()) && g.snapshot()["random_state"].number==row.at(5).number);
        const auto remaining=items(row.at(3).asInt());
        CHECK(result->buildings.size()==remaining.size());
        for (const auto& id:remaining.array) CHECK(result->buildings.count(id.str));
        CHECK(result->walls==bool(row.at(3).asInt()&128));
    }
    for (const auto& row:evidence["missions"].array) {
        auto s=scene;
        const int owner=row.at(0).asInt() ? 2 : rules.civilizations.size();
        auto& city=field(field(s,"setup"),"cities").array.at(1);field(city,"owner")=number(owner);
        if (row.at(1).asInt()) field(city,"buildings")=json(R"(["palace"])");
        auto g=start(rules,limits,s,true);auto state=g.snapshot();
        if (row.at(2).asInt()&64) field(state,"embassies")=json("[2]");
        if ((row.at(2).asInt()&2) && owner==2) field(state,"peace_treaties")=json("[[0,2]]");
        field(field(state,"cities").array.at(1),"technology_stolen")=row.at(3);
        restore(g,state);
        const auto choices=g.missionsAt(*g.unit(1),16,10);
        const auto available=[&](Order order) {
            const auto m=std::find_if(choices.begin(),choices.end(),[&](const MissionOption& o){return o.order==order;});
            CHECK(m!=choices.end() && m->price==0);return m->enabled;
        };
        CHECK(available(Order::Embassy)==!(row.at(5).asInt()&1) && available(Order::Investigate));
        CHECK(available(Order::StealTechnology)==!(row.at(5).asInt()&4));
        const int choice=row.at(4).asInt();if (choice<0) continue;
        std::string message;const auto before=encode(g.snapshot());const auto money=g.money();
        const Order action=choice==0 ? Order::Embassy : Order::Investigate;
        if (!available(action)) {CHECK(!g.apply({action,1,1,0},message) && encode(g.snapshot())==before);continue;}
        const auto population=g.cityAt(16,10)->population;
        CHECK(g.apply({action,1,1,0},message) && !g.unit(1) && g.money()==money);
        if (choice==0) {
            CHECK(g.embassies().count(owner) && (row.at(7).asInt()&64));
            auto report=g.embassyReport(owner);CHECK(report && report->treasury==g.money(owner));
            CHECK(report->leader==rules.civilizations[size_t(rules.civilization(report->civilization))].leader);
            restore(g,g.snapshot());CHECK(g.embassyReport(owner));
        } else {
            CHECK(g.cityAt(16,10)->population==population && g.cityAt(16,10)->owner==owner);
            for (const Order order:{Order::BuyProduction,Order::Production,Order::WorkTile,Order::AutoWorkers,Order::RenameCity}) {
                const auto viewed=encode(g.snapshot());
                CHECK(!g.apply({order,0,0,1,"granary",21},message) && encode(g.snapshot())==viewed);
            }
        }
    }
}
void fieldCampaign(const Rules& rules,const Limits& limits) {
    const auto facts=read("tests/fixtures/diplomatic_campaign.json");
    const auto base=read("tests/scenarios/foreign_missions.json");
    auto quoted=[&](const J& row,bool revolt) {
        auto scene=base;auto& setup=field(scene,"setup");
        auto& cities=field(setup,"cities").array;
        auto palace=json(R"({"id":22,"name":"Seat","owner":2,"y":10,"production":"militia","buildings":["palace"]})");
        field(palace,"x")=number(16+row.at(1).asInt());cities.push_back(palace);
        if (revolt) field(cities[1],"population")=row.at(2);
        else {
            cities.erase(cities.begin()+1);
            auto target=json(R"({"id":4,"owner":2,"x":16,"y":10,"type":"militia"})");
            field(target,"type").str=rules.units.at(size_t(row.at(2).asInt())).id;
            field(setup,"units").array.push_back(target);
        }
        auto purse=json(R"([{"owner":2,"money":0}])");field(purse.array[0],"money")=row.at(0);
        field(setup,"foreign_treasuries")=purse;
        auto g=start(rules,limits,scene,true);
        if (revolt && row.at(3).asInt()) {
            auto state=g.snapshot();field(field(state,"cities").array[1],"disorder_turns")=number(1);restore(g,state);
        }
        const auto choices=g.missionsAt(*g.unit(1),16,10);
        const auto found=std::find_if(choices.begin(),choices.end(),[&](const MissionOption& o){return o.order==(revolt ? Order::Incite : Order::Bribe);});
        CHECK(found!=choices.end() && found->canQuote && found->price==uint64_t(row.at(revolt ? 4 : 3).asInt()));
        CHECK(found->enabled==(g.money()>=found->price));
    };
    for (const auto& row:facts["bribes"].array) quoted(row,false);
    for (const auto& row:facts["revolts"].array) quoted(row,true);
    for (const auto& row:facts["deliveries"].array) {
        const bool foreign=row.at(0).boolean;
        auto scene=base;auto& setup=field(scene,"setup");
        field(field(setup,"cities").array[1],"x")=number(24);
        field(field(setup,"cities").array[1],"owner")=number(foreign ? 2 : 0);
        field(actor(setup,2),"x")=number(23);
        if (!row.at(1).asInt()) field(setup,"tiles")=json(R"([{"x":5,"y":5,"terrain":"ocean"}])");
        J known=json("[]");
        for (int i=0;i<2;++i) if (row.at(2).asInt()&(1<<i)) known.array.push_back(json(i ? R"("flight")" : R"("rail_road")"));
        if (foreign) {
            auto foreignKnown=json(R"([{"owner":2,"known":[]}])");field(foreignKnown.array[0],"known")=known;
            field(setup,"foreign_knowledge")=foreignKnown;
        } else field(setup,"known_technologies")=known;
        auto g=start(rules,limits,scene,true);
        auto state=g.snapshot();
        field(field(state,"cities").array[0],"local_trade")=row.at(3);
        field(field(state,"cities").array[1],"local_trade")=row.at(4);
        restore(g,state);
        const auto cash=g.money(),science=g.research(),price=uint64_t(row.at(5).asInt());
        const auto goods=rules.specialMissions.goods.at(g.unit(2)->rosterSlot%8);
        std::string notice;CHECK(g.apply({Order::Trade,2,1,0},notice));
        CHECK(!g.unit(2) && g.money()==cash+price && g.research()==science+price);
        CHECK(g.cities()[0].lastLocalTrade==uint64_t(row.at(3).asInt()) && g.cities()[1].lastLocalTrade==uint64_t(row.at(4).asInt()));
        CHECK(g.cities()[0].tradeRoutes==std::vector<EntityId>{21} && g.cities()[1].tradeRoutes.empty());
        CHECK(std::find(g.noticeArguments().begin(),g.noticeArguments().end(),std::make_pair(std::string("goods"),goods))!=g.noticeArguments().end());
    }
    for (const auto& row:facts["routes"].array) {
        auto scene=base;auto& setup=field(scene,"setup");auto& cities=field(setup,"cities").array;
        for (int i=2;i<=4;++i) {
            auto c=cities[1];field(c,"id")=number(20+i);field(c,"x")=number(30+i*2);
            field(c,"name").str="Port"+std::to_string(i);cities.push_back(c);
        }
        for (int i=1;i<=4;++i) field(cities[i],"owner")=number(row.at(2).asInt()&(1<<(i-1)) ? 2 : 0);
        auto g=start(rules,limits,scene,true);auto state=g.snapshot();auto& saved=field(state,"cities").array;
        auto routes=json("[]");
        for (const auto& partner:row.at(0).array) routes.array.push_back(number(20+partner.asInt()));
        field(saved[0],"trade_routes")=routes;
        for (int i=1;i<=4;++i) field(saved[i],"local_trade")=row.at(1).at(i-1);
        restore(g,state);std::string result;
        CHECK(g.apply({Order::Trade,2,1,0},result) && !g.unit(2));
        std::vector<EntityId> expected;
        for (const auto& partner:row.at(3).array) expected.push_back(20+partner.asInt());
        CHECK(g.cities()[0].tradeRoutes==expected);
    }
    auto known=[&](const J& slots) {
        auto ids=json("[]");
        for (const auto& slot:slots.array) ids.array.push_back(json("\""+rules.technologies.at(size_t(rules.research.offerOrder.at(size_t(slot.asInt())))).id+"\""));
        return ids;
    };
    for (const auto& row:facts["thefts"].array) {
        auto scene=base;auto& setup=field(scene,"setup");field(setup,"known_technologies")=known(row.at(1));
        auto rival=json(R"([{"owner":2,"known":[]}])");field(rival.array[0],"known")=known(row.at(2));
        field(setup,"foreign_knowledge")=rival;field(setup,"random_state")=row.at(0);
        auto g=start(rules,limits,scene,true);std::string notice;
        CHECK(g.apply({Order::StealTechnology,1,1,0},notice));
        const int slot=row.at(3).asInt();
        CHECK(g.cities()[1].technologyStolen==(slot>=0) && bool(g.unit(1))==(slot<0));
        if (slot>=0) CHECK(g.knows(rules.technologies.at(size_t(rules.research.offerOrder.at(size_t(slot)))).id));
        CHECK(g.snapshot()["random_state"].number==row.at(4).number);
    }
    for (bool covert:{false,true}) {
        auto scene=base;auto& setup=field(scene,"setup");field(setup,"peace_treaties")=json("[[0,2,true]]");
        field(setup,"money")=number(3000);
        field(setup,"units").array.push_back(json(R"({"id":4,"owner":2,"type":"phalanx","x":16,"y":11})"));
        field(setup,"cities").array.push_back(json(R"({"id":22,"owner":2,"name":"Capital","x":17,"y":10,"production":"militia","buildings":["palace"]})"));
        field(setup,"units").array.push_back(json(R"({"id":5,"owner":2,"type":"militia","x":17,"y":10})"));
        auto g=start(rules,limits,scene,true);std::string message;
        CHECK(g.allied(0,2));restore(g,g.snapshot());
        const auto offers=g.missionsAt(*g.unit(1),16,10);
        const auto price=std::find_if(offers.begin(),offers.end(),[](const MissionOption& o){return o.order==Order::Incite;})->price;
        const auto money=g.money();
        CHECK(g.apply({Order::Incite,1,1,0,covert ? "subvert" : "war"},message));
        CHECK(!g.unit(1) && !g.unit(4) && g.unit(5)->owner==2 && g.cities()[1].owner==0);
        CHECK(g.atPeace(0,2)==covert && g.allied(0,2)==covert && g.grudge(2,0)!=covert && !g.grudge(0,2));
        CHECK(g.money()==money-price*(covert ? 2 : 1));
        CHECK(std::any_of(g.units().begin(),g.units().end(),[](const Unit& u){return !u.owner && u.home==21 && u.x==16 && u.y==11;}));
        restore(g,g.snapshot());CHECK(g.allied(0,2)==covert);
    }
    for (const auto* government:{"republic","democracy"}) {
        auto g=start(rules,limits,base,true);auto state=g.snapshot();field(state,"government").str=government;
        field(state,"peace_treaties")=json("[[0,2]]");restore(g,state);
        const auto before=encode(g.snapshot());std::string notice;
        CHECK(!g.apply({Order::StealTechnology,1,1,0,"war"},notice) && notice=="notice.senate_veto" && encode(g.snapshot())==before);
    }
}
void intelligence(const Rules& rules,const Limits& limits,const J& rows) {
    auto scene=read("tests/scenarios/foreign_missions.json");auto& setup=field(scene,"setup");
    field(field(setup,"cities").array.at(1),"buildings")=json(R"(["palace"])");
    auto& units=field(setup,"units").array;
    for (const auto& type:{"settlers","nuclear","militia","caravan"}) {
        auto u=json(R"({"owner":2,"x":16,"y":10})");
        field(u,"id")=number(10+int(units.size()));field(u,"type")=json(std::string("\"")+type+"\"");
        units.push_back(std::move(u));
    }
    auto knowledge=json(R"([{"owner":2,"known":[]}])");
    for (const auto& t:rules.technologies) if (!t.repeatable)
        field(knowledge.array.front(),"known").array.push_back(json("\""+t.id+"\""));
    field(setup,"foreign_knowledge")=std::move(knowledge);
    field(setup,"peace_treaties")=json("[[0,2]]");
    field(setup,"foreign_treasuries")=json(R"([{"owner":2,"money":757}])");
    std::map<std::string,uint32_t> seeds;
    for (uint32_t seed=1;seeds.size()<2 && seed<=32;++seed) {
        Game probe(rules,limits);probe.newGame(seed,"romans",0,{},std::nullopt,3);
        if (const auto* rival=probe.participant(2)) seeds.emplace(rival->civilization,seed);
    }
    for (const auto& row:rows.array) {
        const auto& nation=rules.competition.slots.at(1).at(row["tribe"].asInt()==10 ? 1 : 0);
        Game g(rules,limits);g.newGame(seeds.at(nation),"romans",row["difficulty"].asInt(),{},std::nullopt,3);
        std::string error;
        CHECK(g.scenario(scene,error,true));CHECK(!g.embassyReport(2));
        CHECK(g.apply({Order::Embassy,1,1,0},error));
        auto report=g.embassyReport(2);CHECK(report && report->civilization==nation);
        CHECK(report->capital==g.cities().at(size_t(row["capital"].asInt())).name && report->treasury==uint64_t(row["money"].asInt()));
        CHECK(report->troops==(row["troops"].type==J::Type::Null ? std::nullopt : std::optional<size_t>(row["troops"].asInt())));
        for (size_t i=0;i<3;++i) CHECK(report->traits[i]==row["traits"].at(i).asInt());
        CHECK(report->relations.size()==row["relations"].size() && report->relations.front()==std::make_pair(0,true));
        CHECK(g.participant(0)->slot==row["relations"].at(0).asInt());
        CHECK(report->advances.size()==row["advances"].size());
        for (size_t i=0;i<report->advances.size();++i) {
            const auto slot=size_t(row["advances"].at(i).asInt());
            CHECK(report->advances[i]==rules.technologies.at(size_t(rules.research.offerOrder.at(slot))).id);
        }
        restore(g,g.snapshot());CHECK(g.embassyReport(2)->advances==report->advances);
    }
}
void rivalDiplomats(const Rules& rules,const Limits& limits) {
    const auto scene=json(R"({"setup":{"default_terrain":"grassland","random_state":7000,"known_technologies":[],
        "foreign_knowledge":[{"owner":2,"known":[]}],
        "cities":[{"id":20,"name":"Rome","x":16,"y":10,"shields":17,"production":"settlers"}],
        "units":[{"id":1,"type":"diplomat","owner":2,"x":15,"y":10}]},"commands":[]})");
    for (int branch=0;branch<4;++branch) {
        auto s=scene;auto& setup=field(s,"setup");
        if (branch==0) field(setup,"peace_treaties")=json("[[0,2]]");
        if (branch==1) field(setup,"known_technologies")=json(R"(["alphabet"])");
        auto g=start(rules,limits,s,true);
        if (branch==2) {
            auto save=g.snapshot();field(field(save,"cities").array.front(),"technology_stolen")=json("true");restore(g,save);
        }
        advance(g);CHECK(!g.unit(1) && g.atPeace(0,2)==(branch==0));
        CHECK(g.knows("alphabet",2)==(branch==1));
        CHECK(g.cityAt(16,10)->technologyStolen==(branch==1 || branch==2));
        const bool reported=std::any_of(g.turnEvents().begin(),g.turnEvents().end(),[](const TurnEvent& e){
            return e.key=="notice.technology_stolen" || e.key.find("sabotage")!=std::string::npos;
        });
        CHECK(reported==(branch!=0));
    }
}

void cityEconomy(const Rules& rules,const Limits& limits) {
    const auto scene=json(R"({"setup":{"default_terrain":"plains",
        "tiles":[{"x":40,"y":25,"road":true,"irrigation":true,"railroad":true},
                 {"x":41,"y":25,"terrain":"hills","road":true,"mine":true,"railroad":true,"pollution":true}],
        "cities":[{"id":20,"x":40,"y":25,"name":"Rome","production":"settlers"}],"units":[]},"commands":[]})");
    const auto base=start(rules,limits,scene,true);
    // Combined output of both worked squares from the DOS city calculation.
    const std::array<std::tuple<const char*,int,int,int>,6> yields={{
        {"anarchy",3,4,1},{"despotism",3,4,1},{"monarchy",4,5,1},
        {"communism",4,5,1},{"republic",4,5,2},{"democracy",4,5,2}}};
    for (const auto& [government,food,shields,trade]:yields) {
        auto g=base;auto saved=g.snapshot();field(saved,"government")=json(std::string("\"")+government+"\"");
        field(field(saved,"cities").array.front(),"labor")=json(R"({"mode":"manual","tiles":[[41,25]],"specialists":[]})");
        restore(g,saved);const auto income=g.cityOutput(20);
        CHECK(income.food==uint64_t(food) && income.grossShields==uint64_t(shields) && income.trade==uint64_t(trade));
    }
    auto g=start(rules,limits,json(R"({"setup":{"default_terrain":"plains","known_technologies":["ceremonial_burial"],
        "cities":[{"id":22,"planning_slot":7,"x":25,"y":20,"name":"Later","production":"settlers","buildings":["temple"]},
                  {"id":21,"planning_slot":1,"x":10,"y":10,"name":"First","production":"temple","shields":17}],
        "units":[]},"commands":[]})"),true);
    std::string message;CHECK(g.apply({Order::TradeRates,0,0,0},message));
    const auto price=g.purchaseQuote(21).cost;CHECK(price>0);
    auto saved=g.snapshot();field(saved,"money")=scrp::Json::uint64Value(price);restore(g,saved);
    CHECK(g.apply({Order::BuyProduction,0,0,0,{},21},message) && !g.money());
    CHECK(g.purchaseQuote(21).cost==0 && g.apply({Order::BuyProduction,0,0,0,{},21},message) && !g.money());
    auto replay=g;restore(replay,g.snapshot());advance(g);advance(replay);
    CHECK(encode(g.snapshot())==encode(replay.snapshot()));
    CHECK(!g.cityAt(10,10)->buildings.count("temple") && g.cityAt(25,20)->buildings.count("temple"));
    CHECK(g.money()==rules.buildings[size_t(rules.building("temple"))].cost-1);
}

void previousRules(const Rules& rules,const Limits& limits) {
    auto g=start(rules,limits,read("tests/scenarios/foreign_missions.json"),true);
    const auto current=g.snapshot();auto previous=current;auto& saved=field(previous,"rules");
    for (auto& nation:field(saved,"civilizations").array) erase(nation,"personality");
    auto& config=field(field(field(saved,"generator"),"civ1"),"finalization");
    erase(config,"ranked_land_regions");erase(field(saved,"special_missions"),"sabotage_targets");
    erase(field(saved,"special_missions"),"goods");
    for (auto& b:field(saved,"buildings").array) if (b["id"].str=="lighthouse") field(field(b,"effects"),"safe_triremes")=number(1);
    restore(g,previous);CHECK(encode(g.snapshot())==encode(current));
    field(config,"search_attempts")=number(19);rejects(g,previous);
}

void wonder(const Rules& rules,const Limits& limits,const J& rows) {
    auto scene=json(R"({"setup":{"default_terrain":"grassland","money":10000,"known_technologies":["masonry"],
        "cities":[{"id":20,"x":12,"y":10,"name":"Rome","production":"pyramids"}],
        "units":[{"id":1,"type":"caravan","home":20,"x":11,"y":10}]},"commands":[]})");
    for (const auto& row:rows.array) {
        auto& city=field(field(scene,"setup"),"cities").array.front();
        field(city,"shields")=row.at(0);
        auto game=start(rules,limits,scene,true);std::string message;
        const auto options=game.missionsAt(*game.unit(1),12,10);
        CHECK(options.size()==2 && !options[0].enabled && options[1].order==Order::HelpWonder);
        CHECK(game.apply({Order::HelpWonder,1,1,0},message) && !game.unit(1));
        const auto* c=game.cityAt(12,10);CHECK(c->shields==uint64_t(row.at(1).asInt()) && !c->buildings.count("pyramids"));
        restore(game,game.snapshot());
        if (uint64_t(row.at(1).asInt())<rules.buildings[size_t(rules.building("pyramids"))].cost) {
            const auto quote=game.purchaseQuote(20);
            CHECK(game.apply({Order::BuyProduction,0,0,0,{},20},message));
            CHECK(game.money()==10000-quote.cost && !game.cityAt(12,10)->buildings.count("pyramids"));
        }
        advance(game);CHECK(game.cityAt(12,10)->buildings.count("pyramids"));
    }
}

void warming(const Rules& rules,const Limits& limits,const J& rows) {
    const std::vector<std::string> names={"desert","plains","grassland","forest","hills","mountains","tundra","arctic","swamp","jungle","ocean","river"};
    auto g=start(rules,limits,json(R"({"setup":{"default_terrain":"grassland","explored":true,
        "units":[{"id":1,"type":"settlers","x":1,"y":1}],"cities":[]},"commands":[]})"),true);
    auto state=g.snapshot();erase(state,"replacement_sites");field(state,"climate_pressure")=number(16);
    auto& cells=field(state,"tiles").array;
    int pollution=0;
    for (int y=0;y<50;++y) for (int x=0;x<80;++x) {
        int terrain=(11*x+13*y+x*y)%21;
        terrain=y==0 || y==49 ? 7 : terrain>=11 ? 10 : terrain==10 ? 11 : terrain;
        auto& t=cells[size_t(y)*80+x];t.array[0].str=names[size_t(terrain)];
        t.array[3]=number(terrain<=2);t.array[5]=number(terrain!=10 && pollution<50);
        pollution+=t.at(5).asInt();
    }
    for (const auto& row:rows.array) {
        field(state,"warming_events")=row.at(0);restore(g,state);advance(g);
        uint32_t hash=2166136261u;
        for (int y=0;y<50;++y) for (int x=0;x<80;++x) {
            const auto& t=*g.tile(x,y);const auto& id=rules.terrains.at(size_t(t.terrain)).id;
            hash=(hash^uint32_t(std::find(names.begin(),names.end(),id)-names.begin()))*16777619u;
            hash=(hash^uint32_t(t.irrigation ? 2 : 0))*16777619u;
        }
        CHECK(hash==uint32_t(row.at(1).number));
        const auto after=g.snapshot();uint64_t events=0;
        CHECK(after["climate_pressure"].asInt()==0 && scrp::Json::readUInt64(after["warming_events"],events) && events==uint64_t(row.at(0).asInt()+1));
        CHECK(std::count_if(g.turnEvents().begin(),g.turnEvents().end(),[](const auto& e){return e.key=="world.global_warming";})==1);
    }
}
void seaRisk(const Rules& rules,const Limits& limits) {
    const auto scene=json(R"({"setup":{"default_terrain":"ocean","explored":true,"cities":[],"units":[
        {"id":1,"type":"trireme","x":20,"y":20,"moves":3},
        {"id":2,"type":"militia","x":20,"y":20,"activity":"sentry","transport":1},
        {"id":3,"type":"settlers","x":6,"y":6,"activity":"sentry"}],
        "tiles":[{"x":6,"y":6,"terrain":"plains"}]},"commands":[]})");
    for (bool lighthouse:{false,true}) for (bool coast:{false,true}) for (uint32_t seed:{1u,7000u}) {
        auto board=scene;auto& setup=field(board,"setup");
        field(setup,"random_state")=number(int(seed));
        if (coast) field(setup,"tiles").array.push_back(json(R"({"x":22,"y":20,"terrain":"plains"})"));
        if (lighthouse) {
            field(setup,"cities")=json(R"([{"id":30,"x":6,"y":6,"name":"Rome","production":"militia","buildings":["lighthouse"]}])");
        }
        auto g=start(rules,limits,board,true);std::string message;
        CHECK(g.apply({Order::Move,1,1,0},message));
        const bool lost=!coast && seed==7000;
        CHECK((g.unit(1)==nullptr)==lost && (g.unit(2)==nullptr)==lost);
        const auto saved=g.snapshot();
        CHECK(saved["random_state"].number==seed*214013u+2531011u);
        restore(g,saved);
        if (!lost) {
            CHECK(g.unit(1)->triremeChecked && !g.unit(1)->moves);
            if (!lighthouse) {advance(g);CHECK(g.unit(1) && !g.unit(1)->triremeChecked && g.snapshot()["random_state"].number==saved["random_state"].number);}
        }
    }
    for (const auto order:{Order::Skip,Order::Sentry,Order::GoTo}) for (bool nearbyLand:{false,true}) {
        auto board=scene;auto& setup=field(board,"setup");field(setup,"random_state")=number(7000);
        if (order!=Order::GoTo) {
            field(setup,"cities")=json(R"([{"id":30,"x":20,"y":20,"name":"Port","buildings":["lighthouse"]}])");
            field(setup,"tiles").array.push_back(json(R"({"x":20,"y":20,"terrain":"plains"})"));
        }
        if (nearbyLand) field(setup,"tiles").array.push_back(json(R"({"x":21,"y":19,"terrain":"plains"})"));
        auto game=start(rules,limits,board,true);std::string message;
        CHECK(game.apply({order,1,order==Order::GoTo ? 21 : 0,order==Order::GoTo ? 20 : 0},message));
        const bool passengerSurvives=nearbyLand || order!=Order::GoTo;
        if (bool(game.unit(1))!=nearbyLand || bool(game.unit(2))!=passengerSurvives)
            throw std::runtime_error("Trireme order "+std::to_string(int(order))+" with adjacent land "+
                std::to_string(nearbyLand)+" produced "+message+" (ship "+std::to_string(bool(game.unit(1)))+
                ", passenger "+std::to_string(bool(game.unit(2)))+")");
        if (!nearbyLand && passengerSurvives) CHECK(!game.unit(2)->transport);
        CHECK(game.snapshot()["random_state"].number==7000u*214013u+2531011u);
    }
}
void zones(Rules rules,const Limits& limits,const J& rows) {
    rules.diplomacy.enabled=false;field(field(rules.source,"diplomacy"),"enabled").boolean=false;
    for (const auto& row:rows.array) {
        auto board=json(R"({"setup":{"default_terrain":"grassland","explored":true,
            "cities":[],"tiles":[],"units":[{"id":1,"type":"militia","x":10,"y":10}]},"commands":[]})");
        auto& setup=field(board,"setup");
        auto& units=field(setup,"units").array;
        const bool fromSea=row.at(4).asInt();
        if (row.at(3).asInt()>=26) field(units[0],"type").str=row.at(3).asInt()==26 ? "diplomat" : "caravan";
        if (fromSea) {
            field(units[0],"transport")=number(4);
            units.push_back(json(R"({"id":4,"type":"sail","x":10,"y":10})"));
            field(setup,"tiles")=json(R"([{"x":10,"y":10,"terrain":"ocean"},{"x":9,"y":10,"terrain":"ocean"}])");
        }
        if (row.at(0).asInt()) units.push_back(json(R"({"id":5,"type":"militia","x":11,"y":10})"));
        if (row.at(1).asInt()) {
            auto guard=json(R"({"id":2,"owner":2,"type":"militia","x":9,"y":10})");
            if (fromSea) field(guard,"type").str="sail";
            units.push_back(guard);
        }
        if (row.at(2).asInt()) units.push_back(json(R"({"id":3,"owner":2,"type":"militia","x":12,"y":10})"));
        auto g=start(rules,limits,board,true);std::string message;
        const int moves=g.unit(1)->moves;
        CHECK(g.apply({Order::Move,1,1,0},message)!=row.at(6).boolean);
        if (row.at(6).boolean) CHECK(message=="notice.zone_of_control" && g.unit(1)->x==10 && g.unit(1)->moves==moves);
        for (const auto& probe:row.at(5).array) {
            const auto* guard=g.unit(probe.asInt()+2);
            if (guard) CHECK(guard->seenBy.count(0));
        }
        restore(g,g.snapshot());
    }
}
}
int main() {try {
    Rules rules;Limits limits;std::string error;CHECK(scrp::Vfs::mountDir("assets") && rules.load(error) && limits.load(error));
    const auto evidence=read("tests/fixtures/classic_rules.json");
    starts(rules,limits,evidence["starts"]);research(rules,limits,evidence["research"]);calendar(rules,limits,evidence["calendar"]);
    diplomats(rules,limits,evidence);wonder(rules,limits,evidence["wonder"]);warming(rules,limits,evidence["warming"]);
    seaRisk(rules,limits);zones(rules,limits,evidence["control"]);
    smallIslands(rules,evidence["islands"]);climatePressure(rules,limits,evidence["pressure"]);
    fieldCampaign(rules,limits);intelligence(rules,limits,evidence["dossiers"]);rivalDiplomats(rules,limits);cityEconomy(rules,limits);previousRules(rules,limits);
    std::cout<<"Classic rules comparisons passed\n";return 0;
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
