#include "Game.h"
#include "Research.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t sum(uint64_t a,uint64_t b) {
    if (b>UINT64_MAX-a) throw std::overflow_error("Mission counter overflow");
    return a+b;
}
uint64_t product(uint64_t a,uint64_t b) {
    if (b && a>UINT64_MAX/b) throw std::overflow_error("Mission price overflow");
    return a*b;
}
}

std::optional<EmbassyReport> Game::embassyReport(int owner,bool overview) const {
    if ((owner && !embassies_.count(owner)) || eliminated(owner)) return std::nullopt;
    const auto* p=participant(owner);
    if (!p) return std::nullopt;
    const auto& nation=rules_.civilizations.at(size_t(rules_.civilization(p->civilization)));
    EmbassyReport report;
    report.civilization=nation.id;report.leader=owner ? nation.leader : leader_;report.traits=leaderTraits(nation);
    report.government=government(owner);report.treasury=money(owner);
    const City* capital=nullptr;
    for (const auto& c:cities_) if (c.owner==owner && cityEffect(c,"capital") &&
        (!capital || c.planningSlot>capital->planningSlot)) capital=&c;
    if (capital) report.capital=capital->name;
    if (difficulty_<=1 && dosTroopCensus_) report.troops=dosTroopCensus_->at(p->slot);
    else if (difficulty_<=1) report.troops=size_t(std::count_if(units_.begin(),units_.end(),[&](const Unit& u){
        const auto& type=rules_.units[size_t(u.type)];
        return u.owner==owner && !u.cityReserve && !type.foundCity && type.ability!="nuclear";
    }));
    for (const auto& other:participants_) {
        if (other.owner==owner || eliminated(other.owner)) continue;
        // Intelligence reports show the player's knowledge of their own contacts.
        // A rival can remember a meeting after it has expired on the player's side.
        const bool peace=other.owner ? atPeace(owner,other.owner) : atPeace(0,owner);
        const bool contact=other.owner ? hasContact(owner,other.owner) : hasContact(0,owner);
        if (contact || (peace && (overview || !dosTribeFlags_))) report.relations.emplace_back(other.owner,peace);
    }
    std::sort(report.relations.begin(),report.relations.end(),[&](const auto& a,const auto& b) {
        return participant(a.first)->slot<participant(b.first)->slot;
    });
    int y=100+8*int(report.relations.size())+(report.troops ? 12 : 0);
    for (int trait:report.traits) if (trait) y+=8;
    for (auto i=rules_.research.offerOrder.rbegin();i!=rules_.research.offerOrder.rend();++i) {
        if (*i<0) continue;
        const auto& tech=rules_.technologies[size_t(*i)];
        if (tech.repeatable || !knows(tech.id,owner)) continue;
        report.advances.push_back(tech.id);
        if ((y+=8)>=192) break;
    }
    return report;
}

bool Game::sameTradeRegion(const City& home,const City& destination,bool payment) const {
    const auto& regions=replacementSites_.region.size()==tiles_.size() ? replacementSites_.region : councilRegions();
    const auto destinationRegion=regions[size_t(destination.y)*rules_.width+destination.x];
    // The DOS payment routine reads (home.x, home.x) in the packed region plane.
    const int y=payment ? home.x : home.y;
    if (y<rules_.height) return regions[size_t(y)*rules_.width+home.x]==destinationRegion;
    const auto* cell=tile(home.x,y-rules_.height);
    if (!cell) return false;
    const unsigned flags=(cityAt(home.x,y-rules_.height) ? 1u : 0u) |
        (cell->irrigation ? 2u : 0u) | (cell->mine ? 4u : 0u) | (cell->road ? 8u : 0u);
    return destinationRegion==flags;
}

std::vector<MissionOption> Game::missionsAt(const Unit& u,int x,int y) const {
    x=wrap(x);
    if (!tile(x,y) || !u.moves || u.activity!=Activity::Active || (u.x==x && u.y==y) ||
        mapDistance(u.x,u.y,x,y)>1) return {};
    const auto& ability=rules_.units[size_t(u.type)].ability;
    if (ability!="caravan" && ability!="diplomat") return {};
    const auto* city=cityAt(x,y);
    if ((!city || city->owner!=u.owner) && !rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) return {};
    const auto& p=rules_.specialMissions;
    if (ability=="caravan") {
        if (!city) return {};
        const auto home=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==u.home && c.owner==u.owner;});
        const bool foreign=city->owner!=u.owner;
        const int production=rules_.building(city->production);
        const bool wonder=!foreign && production>=0 && rules_.buildings[size_t(production)].category=="wonder";
        std::vector<MissionOption> options;
        if (home!=cities_.end() && (home->id!=city->id || wonder)) {
            const int distance=mapDistance(home->x,home->y,x,y);
            const bool eligible=home->id!=city->id && (foreign || distance>=p.domesticDistance || (!wonder && !sameTradeRegion(*home,*city,false)));
            if (eligible || wonder) options.push_back({Order::Trade,0,eligible});
        }
        if (wonder) options.push_back({Order::HelpWonder});
        return options;
    }
    const auto* stack=stackHeadAt(x,y);
    const int owner=city ? city->owner : stack ? stack->owner : u.owner;
    if (owner==u.owner) return {};
    int distance=p.palaceDistanceCap;
    for (const auto& c:cities_) if (c.owner==owner && cityEffect(c,"capital"))
        distance=std::min(distance,mapDistance(x,y,c.x,c.y));
    if (city) {
        const bool hasGovernment=owner!=barbarianOwner();
        std::vector<MissionOption> options={{Order::Embassy,0,hasGovernment && !embassies_.count(owner)},
            {Order::Investigate},{Order::StealTechnology,0,!city->technologyStolen},{Order::Sabotage}};
        uint64_t cost=0;
        bool allowed=distance!=0;
        try {
            cost=product(sum(money(owner),uint64_t(p.revoltBase))/(uint64_t(distance)+3),city->population);
            if (city->disorderTurns) cost/=2;
        } catch (const std::overflow_error&) {allowed=false;}
        options.push_back({Order::Incite,cost,allowed && cost<=money(u.owner),allowed});
        options.push_back({Order::Audience,0,hasGovernment});
        return options;
    }
    if (!stack || std::count_if(units_.begin(),units_.end(),[&](const Unit& v){return v.x==x && v.y==y;})!=1) return {};
    uint64_t price=0;
    try {
        const auto& type=rules_.units[size_t(stack->type)];
        price=product(sum(money(owner),uint64_t(p.bribeBase))/(uint64_t(distance)+2),type.cost/10);
        if (!type.foundCity) price/=2;
    } catch (const std::overflow_error&) {return {{Order::Bribe,0,false}};}
    return {{Order::Bribe,price,price<=money(u.owner),true}};
}

bool Game::caravanDelivery(const Unit& u,City& dest,std::string& message) {
    const auto home=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==u.home;});
    if (home==cities_.end()) return false;
    const auto bases=cachedCityTrade();
    const auto& p=rules_.specialMissions;
    const auto distance=sum(uint64_t(p.deliveryDistanceBonus),uint64_t(mapDistance(home->x,home->y,dest.x,dest.y)));
    auto revenue=product(sum(bases.at(home->id),bases.at(dest.id)),distance)/uint64_t(p.deliveryDivisor);
    if (sameTradeRegion(*home,dest,true)) revenue/=2;
    if (home->owner==dest.owner) revenue/=2;
    for (const auto& id:p.deliveryReductions) if (knows(id,dest.owner)) revenue-=revenue/3;
    const auto cash=sum(money(u.owner),revenue),science=sum(research(u.owner),revenue);
    if (!Limits::allows(limits_.money,cash)) {message="notice.money_limit";return false;}
    if (!Limits::allows(limits_.research,science)) {message="notice.research_limit";return false;}
    if (u.owner) {foreignTreasuries_[u.owner]=cash;foreignResearch_[u.owner].progress=science;}
    else {money_=cash;research_=science;}
    auto& routes=home->tradeRoutes;
    if (std::find(routes.begin(),routes.end(),dest.id)==routes.end()) {
        if (routes.size()<size_t(p.routeLimit)) routes.push_back(dest.id);
        else {
            auto value=[&](EntityId id){
                const auto c=std::find_if(cities_.begin(),cities_.end(),[&](const City& other){return other.id==id;});
                return product(bases.at(id),c->owner==u.owner ? 1 : 2);
            };
            auto least=std::min_element(routes.begin(),routes.end(),[&](EntityId a,EntityId b){return value(a)<value(b);});
            if (value(dest.id)>value(*least)) *least=dest.id;
        }
    }
    noticeArguments_={{"home",home->name},{"city",dest.name},{"gold",std::to_string(revenue)}};
    noticeArguments_.emplace_back("goods",p.goods.empty() ? "" : p.goods.at(size_t(u.rosterSlot%p.goods.size())));
    removeUnits({u.id});updateVision();message="notice.caravan_delivered";return true;
}

bool Game::produceRivalCivilian(City& c,int type) {
    if (rules_.units[size_t(type)].ability=="caravan") {
        const auto trade=cachedCityTrade();
        City* destination=nullptr;
        for (auto& city:cities_) if (city.owner && city.owner!=c.owner &&
            (!destination || trade.at(city.id)>trade.at(destination->id) ||
             (trade.at(city.id)==trade.at(destination->id) && city.planningSlot<destination->planningSlot))) destination=&city;
        if (!destination) return false;
        createProducedUnit(c,type);
        const Unit caravan=units_.back();std::string message;
        if (!caravanDelivery(caravan,*destination,message)) {
            if (message=="notice.money_limit") throw TreasuryLimitError{};
            if (message=="notice.research_limit") throw ResearchLimitError{};
            throw std::runtime_error("Rival caravan could not deliver");
        }
        return true;
    }
    const auto& areas=councilRegions();
    auto region=[&](int x,int y){return areas[size_t(y)*rules_.width+x];};
    std::vector<const City*> targets;
    for (const auto& city:cities_) if (!city.owner) targets.push_back(&city);
    std::sort(targets.begin(),targets.end(),[](const City* a,const City* b){return a->planningSlot<b->planningSlot;});
    int best=INT32_MAX,ties=0;const Unit* deploy=nullptr;const City* dest=nullptr;
    for (const auto* city:targets) {
        const Unit* nearest=nullptr;int gap=INT32_MAX;
        for (const auto& u:units_) if (u.owner==c.owner) {
            const int d=mapDistance(u.x,u.y,city->x,city->y);
            if (d<gap || (nearest && d==gap && u.rosterSlot<nearest->rosterSlot)) {gap=d;nearest=&u;}
        }
        if (!nearest) continue;
        const int distance=rules_.rivalCouncil.envoyDistance;
        const int score=city->technologyStolen ? distance : std::abs(gap-distance);
        if (score>best || (score==best && random(++ties))) continue;
        if (!rules_.terrains[size_t(tile(nearest->x,nearest->y)->terrain)].land ||
            region(nearest->x,nearest->y)!=region(city->x,city->y)) continue;
        if (score==best) ties=1;
        deploy=nearest;dest=city;best=score;
    }
    if (!dest || best>rules_.rivalCouncil.envoyDistance || atPeace(0,c.owner)) return false;
    const int x=deploy->x,y=deploy->y;
    createProducedUnit(c,type);
    auto& envoy=units_.back();envoy.veteran=false;enterStack(envoy,x,y);
    if (x!=dest->x || y!=dest->y) envoy.goTo=std::make_pair(dest->x,dest->y);
    return true;
}

void Game::advanceRivalEnvoy(EntityId id) {
    auto* u=editableUnit(id);
    if (!u) return;
    if (campaignCouncil() && u->goTo) {
        const auto goal=*u->goTo;
        const auto* city=cityAt(goal.first,goal.second);
        if (!city || city->owner==u->owner) {u->goTo.reset();return;}
        for (size_t n=0;u && u->moves && mapDistance(u->x,u->y,goal.first,goal.second)>1 && n<tiles_.size();++n) {
            std::vector<size_t> path;
            for (const auto& [dx,dy]:rules_.rivalOpening.directions) {
                const int x=wrap(int64_t(goal.first)+dx),y=goal.second+dy;
                if (!tile(x,y)) continue;
                auto candidate=travelPath(*u,x,y,0);
                if (!candidate.empty() && (path.empty() || candidate.size()<path.size())) path=std::move(candidate);
            }
            if (path.empty()) return;
            const int dir=pathDirection(*u,path.front());if (dir<0) return;
            const auto [dx,dy]=rules_.rivalOpening.directions[size_t(dir)];
            const auto before=std::make_pair(u->x,u->y);std::string message;
            if (!moveWithReplay(id,dx,dy,message)) return;
            u=editableUnit(id);
            if (!u || std::make_pair(u->x,u->y)==before) return;
            if (requestSightContact(*u)) return;
        }
        if (!u || mapDistance(u->x,u->y,goal.first,goal.second)>1) return;
    }
    if (u) resolveRivalDiplomatArrival(*u);
}

void Game::resolveRivalDiplomatArrival(const Unit& u) {
    if (!rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land || u.transport) return;
    const City* dest=nullptr;
    for (const auto& c:cities_) {
        if (mapDistance(u.x,u.y,c.x,c.y)>1) continue;
        if (!dest || std::make_pair(mapDistance(u.x,u.y,c.x,c.y),c.planningSlot)<
                     std::make_pair(mapDistance(u.x,u.y,dest->x,dest->y),dest->planningSlot)) dest=&c;
    }
    if (!dest || dest->owner==u.owner) return;
    if (!dest->owner && atPeace(0,u.owner)) {removeUnits({u.id});updateVision();return;}
    int dx=dest->x-u.x;
    if (rules_.wrapX && std::abs(dx)>1) dx=dx>0 ? -1 : 1;
    const Order action=dest->technologyStolen ? Order::Sabotage : Order::StealTechnology;
    const bool playerCity=dest->owner==0;
    std::string message;
    if (fieldMission({action,u.id,dx,dest->y-u.y},message) && playerCity)
        turnEvents_.push_back({message,noticeArguments_});
}

void Game::convertUnit(const Unit& old,int owner,EntityId home) {
    if (nextId_==UINT64_MAX) throw std::overflow_error("Converted unit id overflow");
    Unit replacement;
    replacement.id=nextId_++;replacement.type=old.type;replacement.owner=owner;replacement.home=home;
    replacement.x=old.x;replacement.y=old.y;replacement.fuel=std::max(0,rules_.units[size_t(old.type)].fuel-1);
    replacement.moves=unitMovement(replacement);replacement.seenBy.insert(old.owner);
    removeUnits({old.id});addUnit(std::move(replacement));
}
bool Game::fieldMission(const Command& command,std::string& message) {
    const auto* actor=unit(command.unit);
    if (!actor) {message="notice.no_unit";return false;}
    const Unit u=*actor;
    const int x=wrap(int64_t(u.x)+command.dx);
    const int64_t row=int64_t(u.y)+command.dy;
    if (command.dx<-1 || command.dx>1 || command.dy<-1 || command.dy>1 || row<0 || row>=rules_.height) {
        message="notice.invalid_direction";return false;
    }
    const int y=int(row);
    const auto options=missionsAt(u,x,y);
    const auto option=std::find_if(options.begin(),options.end(),[&](const MissionOption& o){return o.order==command.order;});
    if (option==options.end() || !option->enabled) {message="notice.mission_unavailable";return false;}
    probeLandControl(u,x,y);
    auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.x==x && c.y==y;});
    if (command.order==Order::Bribe) {
        const auto old=*stackHeadAt(x,y);
        const City* nearest=nullptr;
        for (const auto& c:cities_) {
            if (!nearest || std::make_pair(mapDistance(x,y,c.x,c.y),c.planningSlot)<
                std::make_pair(mapDistance(x,y,nearest->x,nearest->y),nearest->planningSlot)) nearest=&c;
        }
        convertUnit(old,u.owner,nearest && nearest->owner==u.owner ? nearest->id : 0);
        money_-=option->price;
        noticeArguments_={{"gold",std::to_string(option->price)}};
        updateVision();message="notice.unit_bribed";return true;
    }
    if (city==cities_.end()) {message="notice.mission_unavailable";return false;}
    noticeArguments_={{"city",city->name}};
    if (command.order==Order::Trade) return caravanDelivery(u,*city,message);
    if (command.order==Order::HelpWonder) {
        city->shields=sum(city->shields,rules_.units[size_t(u.type)].cost);
        message="notice.wonder_helped";
    } else if (command.order==Order::Embassy) {
        embassies_.insert(city->owner);message="notice.embassy_established";
    } else if (command.order==Order::Investigate) {
        if (campaignTurns_) inspectCityOutput(city->id);
        message="notice.city_investigated";
    } else if (command.order==Order::StealTechnology) {
        if (!u.owner) {
            if (atPeace(u.owner,city->owner)) {
                if (command.name!="war") {message="notice.peace_treaty";return false;}
                if (rules_.peaceMeeting.senate.count(government())) {message="notice.senate_veto";return false;}
            }
            if (atPeace(u.owner,city->owner)) setRivalAccord(u.owner,city->owner,false);
        }
        const auto& advances=rules_.research.offerOrder;
        const size_t first=advances.empty() ? 0 : size_t(random(int(advances.size())));
        for (size_t i=0;i<advances.size();++i) {
            const int index=advances[(first+i)%advances.size()];
            if (index<0) continue;
            const auto& t=rules_.technologies.at(size_t(index));
            if (t.repeatable || !knows(t.id,city->owner) || knows(t.id,u.owner)) continue;
            discover(t.id,u.owner,city->owner);city->technologyStolen=true;
            noticeArguments_.emplace_back("technology",t.id);
            removeUnits({u.id});updateVision();message="notice.technology_stolen";return true;
        }
        if (u.owner) {
            auto sabotage=command;sabotage.order=Order::Sabotage;
            return fieldMission(sabotage,message);
        }
        message="notice.no_technology_to_steal";return true;
    } else if (command.order==Order::Sabotage) {
        bool destroyed=false;
        const auto& targets=rules_.specialMissions.sabotageTargets;
        if (random(2) || !city->shields) {
            for (int attempt=1;attempt<=rules_.specialMissions.sabotageRolls;++attempt) {
                const auto index=size_t(random(24));
                if (attempt==rules_.specialMissions.sabotageRolls || index==0 || index>15 || index>=targets.size()) continue;
                // DOS sign-extends its 16-bit mask. Slot 15 therefore matches
                // and clears the entire upper word, including industrial plants.
                const size_t end=index==15 ? targets.size() : index+1;
                for (size_t i=index;i<end;++i) {
                    if (!city->buildings.erase(targets[i])) continue;
                    if (rules_.buildings[size_t(rules_.building(targets[i]))].walls) city->walls=false;
                    destroyed=true;
                }
                if (destroyed) {noticeArguments_.emplace_back("item",targets[index]);break;}
            }
        }
        if (!destroyed) city->shields=0;
        message=destroyed ? "notice.sabotaged_building" : "notice.sabotaged_production";
    } else if (command.order==Order::Incite) {
        const int former=city->owner;
        const bool subvert=command.name=="subvert";
        if (subvert && !atPeace(former,u.owner)) {message="notice.mission_unavailable";return false;}
        const auto cost=product(option->price,subvert ? 2 : 1);
        if (cost>money_) {message="notice.mission_unavailable";return false;}
        money_-=cost;
        if (!subvert && atPeace(former,u.owner)) {
            setRivalAccord(former,u.owner,false);hostilities_[{former,u.owner}].grudge=true;
        }
        if (!revoltCity(*city,u.owner,u.id,message)) return false;
        message="notice.city_revolted";
    } else {message="notice.mission_unavailable";return false;}
    removeUnits({u.id});normalizeWorkers();updateVision();return true;
}
bool Game::hasHut(int x,int y) const {
    x=wrap(x);
    return tile(x,y) && huts_.count(size_t(y)*rules_.width+x)!=0 && !cityAt(x,y);
}

void Game::updateHutSites(int x,int y,bool founded) {
    if (huts_.empty()) return;
    const int radius=rules_.huts.siteInfluenceRadius;
    for (int dy=-radius;dy<=radius;++dy) for (int dx=-radius;dx<=radius;++dx) {
        if (std::abs(dx)==radius && std::abs(dy)==radius) continue;
        const int hx=wrap(int64_t(x)+dx);
        const int64_t hy=int64_t(y)+dy;
        if (hx<0 || hx>=rules_.width || hy<0 || hy>=rules_.height) continue;
        const size_t cell=size_t(hy)*rules_.width+hx;
        if (!huts_.count(cell)) continue;
        if (founded) {reducedHutSites_.insert(cell);continue;}
        const auto& inner=rules_.economy.radius;
        if ((!dx && !dy) || std::find(inner.begin(),inner.end(),std::make_pair(dx,dy))!=inner.end() ||
            std::none_of(cities_.begin(),cities_.end(),[&](const City& c){return mapDistance(hx,int(hy),c.x,c.y)<=radius;}))
            reducedHutSites_.erase(cell);
    }
}

EntityId Game::createTribalUnit(int owner,int type,int x,int y) {
    if (!Limits::allows(limits_.units,units_.size()+1) || nextId_==UINT64_MAX) return 0;
    Unit recruit;recruit.id=nextId_++;recruit.owner=owner;recruit.type=type;recruit.x=x;recruit.y=y;
    const auto* nearest=nearestCityBySlot(x,y);
    if (nearest && nearest->owner==owner) recruit.home=nearest->id;
    // A fresh DOS roster slot has no movement until its owner's next turn.
    recruit.fuel=std::max(0,rules_.units[size_t(type)].fuel-1);
    if (owner==barbarianOwner()) {
        const size_t cell=size_t(y)*rules_.width+x;
        huts_.erase(cell);reducedHutSites_.erase(cell);
    }
    addUnit(recruit);return recruit.id;
}

void Game::visitHut(EntityId id,std::string& message) {
    const Unit explorer=*unit(id);
    const int x=explorer.x,y=explorer.y,owner=explorer.owner;
    const size_t index=size_t(y)*rules_.width+x;
    huts_.erase(index);
    const bool reduced=reducedHutSites_.erase(index)!=0;
    message="terrain."+rules_.terrains[size_t(tiles_[index].terrain)].id;
    if (owner==barbarianOwner() || rules_.units[size_t(explorer.type)].domain==Domain::Air) return;
    const auto& rules=rules_.huts;
    // With an empty city table the original startup state supplies coordinates (0,0).
    int distance=cities_.empty() ? mapDistance(x,y,0,0) : INT32_MAX;
    size_t ownCities=0;
    for (const auto& c:cities_) {
        distance=std::min(distance,mapDistance(x,y,c.x,c.y));ownCities+=c.owner==owner;
    }
    int result=random(4);
    if (result==0) {
        const int quality=!reduced && replacementSites_.quality.size()==tiles_.size() ? replacementSites_.quality[index]&7 : 0;
        if (distance<rules.minimumDistance) result=4;
        else if (quality<rules.minimumQuality) result=2;
    }
    if (result==1 && (!turn_ || year_>rules.lastScrollYear)) result=2;
    if (result==3 && (distance<rules.minimumDistance || !ownCities)) result=4;
    if (result==0) {
        if (!owner) pendingTribe_=id;
        else if (!foundCity(id,{},message,true)) return;
        message="world.hut_town";
    } else if (result==1) {
        if (!owner) turnEvents_.push_back({"world.hut_scrolls",{}});
        const auto& order=rules_.research.offerOrder;
        if (!order.empty()) {
            size_t pos=size_t(random(int(order.size())));
            for (size_t n=0;n<order.size();++n,pos=(pos+1)%order.size()) {
                if (order[pos]<0) continue;
                const auto& advance=rules_.technologies[size_t(order[pos])];
                // The DOS scroll table marks Future Tech and the four unused slots ineligible.
                if (!advance.repeatable && !knows(advance.id,owner) && std::all_of(advance.required.begin(),advance.required.end(),
                    [&](const std::string& tech){return knows(tech,owner);})) {discover(advance.id,owner);break;}
            }
        }
        message="world.hut_scrolls";
    } else if (result==2) {
        const auto cash=money(owner);
        if (uint64_t(rules.gold)>UINT64_MAX-cash || !Limits::allows(limits_.money,cash+uint64_t(rules.gold))) {
            message="notice.money_limit";return;
        }
        if (owner) foreignTreasuries_[owner]=cash+uint64_t(rules.gold);else money_=cash+uint64_t(rules.gold);
        noticeArguments_={{"gold",std::to_string(rules.gold)}};message="world.hut_gold";
    } else if (result==3) {
        static constexpr int around[][2]={{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
        const size_t stride=4-std::min<size_t>(3,ownCities);
        for (size_t n=0;n<8;n+=stride) {
            const int nx=wrap(int64_t(x)+around[n][0]),ny=y+around[n][1];const auto* ground=tile(nx,ny);
            if (!ground || !rules_.terrains[size_t(ground->terrain)].land || cityAt(nx,ny) || stackHeadAt(nx,ny)) continue;
            const auto heavy=rules_.terrains[size_t(ground->terrain)].movement>2;
            const auto spawned=createTribalUnit(barbarianOwner(),rules_.unit(rules.mercenaries[heavy]),nx,ny);
            if (spawned) units_.back().seenBy.insert(owner);
        }
        message="world.hut_raiders";
    } else {
        if (!createTribalUnit(owner,rules_.unit(rules.mercenaries[size_t(random(2))]),x,y)) {
            message="notice.unit_limit";return;
        }
        message="world.hut_mercenaries";
    }
    if (!owner && result!=1) {
        if (result!=2) noticeArguments_.clear();
        turnEvents_.push_back({message,noticeArguments_});
    }
    updateVision();
}
void Game::moveBarbarians(std::optional<WorldSites>& sites) {
    const int barbarian=barbarianOwner();
    std::vector<std::pair<uint64_t,EntityId>> roster;
    for (auto& u:units_) if (u.owner==barbarian) {
        u.moves=unitMovement(u);roster.emplace_back(u.rosterSlot,u.id);
    }
    std::sort(roster.begin(),roster.end());
    std::set<EntityId> disembarked;
    for (const auto& member:roster) {
        const auto id=member.second;
        if (rules_.raids.enabled) {
            const auto* u=unit(id);
            if (!u || u->activity!=Activity::Active || disembarked.count(id)) continue;
            const auto& geography=replacementSites_.regionAreas.empty() ? turnSites(sites) : replacementSites_;
            if (u->type==rules_.raids.ship[0] || u->type==rules_.raids.ship[1]) movePirateShip(id,geography,disembarked);
            else if (rules_.units[size_t(u->type)].domain==Domain::Land) moveBarbarianLand(id,geography);
            continue;
        }
        // A zero-cost railroad circuit must still finish within one map traversal.
        for (size_t steps=0;steps<tiles_.size();++steps) {
            const auto* u=unit(id);
            if (!u || !u->moves || u->transport || rules_.units[size_t(u->type)].domain!=Domain::Land) break;
            int tx=-1,ty=-1,best=INT32_MAX;
            auto consider=[&](int x,int y) {
                const int distance=mapDistance(u->x,u->y,x,y);
                if (distance<best) {best=distance;tx=x;ty=y;}
            };
            const bool leader=rules_.units[size_t(u->type)].ability=="diplomat";
            if (leader) {
                for (const auto& escort:units_) if (escort.owner==barbarian && rules_.units[size_t(escort.type)].attack)
                    consider(escort.x,escort.y);
                if (best>3) break;
            } else {
                for (const auto& target:units_) if (target.owner!=barbarian && !target.transport &&
                    mapDistance(target.x,target.y,u->x,u->y)==1 && rules_.terrains[size_t(tile(target.x,target.y)->terrain)].land)
                    consider(target.x,target.y);
                for (const auto& city:cities_) if (city.owner!=barbarian) consider(city.x,city.y);
            }
            if (tx<0 || !best) break;
            const auto path=travelPath(*u,tx,ty,0);
            if (path.empty()) break;
            const int direction=pathDirection(*u,path.front());
            if (direction<0) break;
            const auto delta=rules_.rivalOpening.directions[size_t(direction)];
            const int oldX=u->x,oldY=u->y,oldMoves=u->moves;std::string result;
            if (!moveWithReplay(id,delta.first,delta.second,result)) break;
            const auto* remaining=unit(id);
            if (!remaining || (oldX==remaining->x && oldY==remaining->y && oldMoves==remaining->moves)) break;
        }
    }
}
} // namespace firstdawn
