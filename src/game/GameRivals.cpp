#include "Game.h"
#include "Settlement.h"
#include "ProductionChoice.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
void Game::chooseRivalProduction(City& c) {
    const auto& p=rules_.rivalSelection;
    if (!c.owner || !p.enabled) return;
    auto numeric=[](uint64_t value) {
        if (value>uint64_t(INT64_MAX)) throw std::runtime_error("Production context exceeds score range");
        return int64_t(value);
    };
    ProductionContext context;const auto out=cityOutput(c.id);
    context.population=numeric(c.population);context.food=numeric(out.food)-numeric(out.consumption);
    context.shields=numeric(out.grossShields);context.trade=numeric(out.trade);context.corruption=numeric(out.corruption);
    context.barracks=c.buildings.count("barracks");context.granary=c.buildings.count("granary");
    context.palace=c.buildings.count("palace");context.disorder=out.disorder;
    context.advancedGovernment=std::find(p.earlyGovernments.begin(),p.earlyGovernments.end(),government(c.owner))==p.earlyGovernments.end();
    const auto* player=participant(c.owner);
    if (player) context.personality=p.personalities.at(player->civilization);
    std::vector<int> terrain;terrain.reserve(tiles_.size());
    for (const auto& tile:tiles_) terrain.push_back(tile.terrain);
    const bool plan=rules_.rivalStrategy.enabled && rules_.generation.start.terrainScores.size()==rules_.terrains.size();
    WorldSites sites;
    if (plan) sites=evaluateWorldSites(rules_,seed_,terrain);
    else sites.region=worldRegions(rules_,terrain);
    const auto& regions=sites.region;
    const auto region=regions[size_t(c.y)*rules_.width+c.x];
    auto sameRegion=[&](int x,int y){return regions[size_t(y)*rules_.width+x]==region;};
    std::map<int,ContinentForce> forces;
    std::set<size_t> defendedRegions;std::map<size_t,size_t> humanCities;
    for (const auto& u:units_) if (rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) {
        const auto& unit=rules_.units[size_t(u.type)];
        if (u.owner==c.owner && unit.defense>0) defendedRegions.insert(regions[size_t(u.y)*rules_.width+u.x]);
        if (!sameRegion(u.x,u.y)) continue;
        auto& force=forces[u.owner];
        force.attack=numeric(uint64_t(force.attack)+uint64_t(unit.attack));
        force.defense=numeric(uint64_t(force.defense)+uint64_t(unit.defense));
    }
    for (const auto& city:cities_) {
        if (sameRegion(city.x,city.y)) ++forces[city.owner].cities;
        if (!city.owner) ++humanCities[regions[size_t(city.y)*rules_.width+city.x]];
    }
    context.continentDefense=forces[c.owner].defense;
    if (plan) {
        ContinentContext assessment;assessment.own=forces[c.owner];
        assessment.area=numeric(std::count(regions.begin(),regions.end(),region));
        assessment.sites=numeric(sites.siteCounts[region]);
        assessment.technology=knows(rules_.rivalStrategy.technology,c.owner);
        // Diplomacy is not integrated yet: relationships are unknown, not inferred
        // from human visibility or from sharing a continent.
        for (auto& player:forces) {player.second.human=player.first==0;assessment.players.push_back(player.second);}
        context.strategy=continentStrategy(rules_.rivalStrategy,assessment);
    }
    for (const auto& u:units_) if (u.owner==c.owner) {
        ++context.army;const auto& id=rules_.units[size_t(u.type)].id;++context.totalUnits[id];
        if (sameRegion(u.x,u.y)) ++context.units[id];
        if (u.x==c.x && u.y==c.y) {
            context.occupied=true;if (p.roles.at(id)==2) ++context.defenders;
        }
    }
    for (const auto& other:cities_) if (other.owner==c.owner && rules_.unit(other.production)>=0) {
        ++context.totalQueues[other.production];
        if (other.id!=c.id && sameRegion(other.x,other.y)) ++context.queues[other.production];
    }
    const auto& extended=rules_.extendedSelection;
    if (extended.enabled) {
        context.peaceWithHuman=atPeace(c.owner,0);
        context.tradeRoutes=numeric(c.tradeRoutes.size());
        context.ownAdvances=numeric(researchAdvanceCount(c.owner));context.humanAdvances=numeric(researchAdvanceCount());
        for (const auto& entry:humanCities) if (entry.second>=size_t(extended.diplomatMinimumCities) && defendedRegions.count(entry.first)) context.diplomatOpportunity=true;
        for (const auto& u:units_) if (!u.owner && rules_.units[size_t(u.type)].id==extended.bomber) ++context.humanBombers;
        for (const auto& group:extended.knowledgeGroups) context.missingKnowledgeGroups.push_back(
            std::any_of(group.begin(),group.end(),[&](const std::string& id){return knows(id) && !knows(id,c.owner);}));
    }
    const auto choice=selectEconomicProduction(rules_,context,productionChoices(c.id),[&](int max){return random(max);});
    // Their native completion/mission phases are pending. A known civilian winner
    // defers reselection; it must not be silently removed to favor a military unit.
    if (choice && extended.enabled && (*choice==extended.diplomat || *choice==extended.caravan)) return;
    if (choice) {c.production=*choice;c.inheritedProduction=false;}
}

int openingSettlementDecision(const RivalOpeningRules& rules,const std::vector<int>& qualities,
                              int64_t nearestCityDistance,bool blocked) {
    if (qualities.size()!=rules.directions.size()+1) throw std::invalid_argument("Invalid settlement neighborhood");
    if (!qualities.front() || blocked) return -1;
    size_t best=0;
    for (size_t i=1;i<qualities.size();++i) if (qualities[i]>qualities[best]) best=i;
    if (qualities[best]<rules.minimumQuality || int64_t(qualities[best])+nearestCityDistance<rules.distanceThreshold) return -1;
    return int(best);
}

int64_t settlementRoamScore(const RivalExpansionRules& p,const SettlementRoam& c,int direction,int heading) {
    if (direction<0 || direction>=8 || heading<-1 || heading>=8) throw std::invalid_argument("Invalid settlement heading");
    int angle=heading<0 ? 0 : std::abs(direction-heading);angle=std::min(angle,8-angle);
    return -int64_t(p.turnPenalty)*angle*angle+
        (c.emptyAhead ? p.emptySectorBonus : 0)+int64_t(p.unseenBonus)*c.unseen+
        int64_t(p.foodWeight)*c.food-int64_t(p.occupiedPenalty)*c.occupied-c.friendlyPenalty;
}

const WorldSites& Game::turnSites(std::optional<WorldSites>& cache) const {
    if (!cache) {
        std::vector<int> terrain;terrain.reserve(tiles_.size());
        for (const auto& t:tiles_) terrain.push_back(t.terrain);
        cache=evaluateWorldSites(rules_,seed_,terrain);
    }
    return *cache;
}
void Game::advanceRivalSettlers(std::optional<WorldSites>& cache) {
    const auto& config=rules_.rivalOpening;
    if (!config.enabled || !rules_.generation.native) return;
    auto hasCity=[&](int owner){return std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==owner;});};
    auto needsCity=[&](int owner) {
        return (pendingTurn_.owner<0 || owner==pendingTurn_.owner) && (!hasCity(owner) || rules_.rivalExpansion.enabled) &&
            std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner==owner &&
                !u.transport && u.activity==Activity::Active && rules_.units[size_t(u.type)].foundCity;});
    };
    std::vector<StartingCivilization> players=participants_;
    std::sort(players.begin(),players.end(),[](const auto& a,const auto& b){return a.slot<b.slot;});
    if (std::none_of(players.begin(),players.end(),[&](const auto& p){return p.owner && needsCity(p.owner);})) return;
    updateVision();
    auto quality=turnSites(cache).quality;
    auto markCity=[&](const City& c) {
        // Native city influence replaces eligible center/radius scores with owner
        // slots and caps the surrounding ring. Low values are never founding sites.
        const auto* player=participant(c.owner);
        const int slot=player ? player->slot : 1;
        auto mark=[&](const auto& offsets,bool excluded) {
            for (const auto& d:offsets) {
                const int x=wrap(int64_t(c.x)+d.first);const int64_t y=int64_t(c.y)+d.second;
                if (y<0 || y>=rules_.height || !tile(x,int(y))) continue;
                auto& value=quality[size_t(y)*rules_.width+x];
                if (excluded) value=slot;
                else if (value>=config.nearbyQuality) value=config.nearbyQuality;
            }
        };
        mark(config.nearbyOffsets,false);mark(config.excludedOffsets,true);
    };
    for (const auto& c:cities_) markCity(c);
    auto distance=[&](int x,int y,int otherX,int otherY) {
        int64_t dx=std::abs(int64_t(x)-otherX),dy=std::abs(int64_t(y)-otherY);
        if (rules_.wrapX) dx=std::min(dx,int64_t(rules_.width)-dx);
        return std::max(dx,dy)+std::min(dx,dy)/2;
    };
    if(pendingTurn_.order.empty()) {
        for(const auto& p:players) if(p.owner && needsCity(p.owner)) {
            std::vector<EntityId> ids;
            for(const auto& u:units_) if(u.owner==p.owner && !u.transport && u.activity==Activity::Active && rules_.units[size_t(u.type)].foundCity) ids.push_back(u.id);
            std::sort(ids.begin(),ids.end());pendingTurn_.order.insert(pendingTurn_.order.end(),ids.begin(),ids.end());
        }
    }
    while(pendingTurn_.cursor<pendingTurn_.order.size()) {
        const auto id=pendingTurn_.order[pendingTurn_.cursor];
        auto current=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
        if(current==units_.end() || !needsCity(current->owner)) {finishRivalUnit();continue;}
        const int owner=current->owner;
        if(!pendingTurn_.started) {current->moves=unitMovement(*current);pendingTurn_.started=true;}
            auto& visited=pendingTurn_.visited;
            for (;;) {
                if(requestSightContact(*current)) return;
                if(current->moves<=0) break;
                const int x=current->x,y=current->y;
                if (!visited.insert(size_t(y)*rules_.width+x).second) break;
                int64_t nearest=INT64_MAX/2;
                for (const auto& c:cities_) nearest=std::min(nearest,distance(x,y,c.x,c.y));
                bool blocked=false;
                for (const auto& other:units_) if (other.owner!=owner &&
                    rules_.terrains[size_t(tile(other.x,other.y)->terrain)].land &&
                    distance(x,y,other.x,other.y)<=1) {blocked=true;break;}
                std::vector<int> values{quality[size_t(y)*rules_.width+x]};
                for (const auto& d:config.directions) {
                    const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
                    values.push_back(tile(nx,ny) ? quality[size_t(ny)*rules_.width+nx] : 0);
                }
                int decision=openingSettlementDecision(config,values,nearest,blocked);
                if (decision<0 && hasCity(owner) && rules_.rivalExpansion.enabled && !blocked) {
                    const auto& policy=rules_.rivalExpansion;int64_t best=INT64_MIN;
                    for (size_t i=0;i<config.directions.size();++i) {
                        const auto d=config.directions[i];const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
                        const auto* target=tile(nx,ny);if (!target || !rules_.terrains[size_t(target->terrain)].land) continue;
                        const auto* town=cityAt(nx,ny);if (town && town->owner!=owner) continue;
                        int occupants=0;bool foreign=false;
                        for (const auto& u:units_) if (u.x==nx && u.y==ny) {
                            if (u.owner!=owner) foreign=true;
                            else if (++occupants>=policy.stackLimit) break;
                        }
                        if (foreign || occupants>=policy.stackLimit) continue;
                        SettlementRoam cell;
                        if (occupants) cell.friendlyPenalty=rules_.units[size_t(current->type)].defense;
                        const int fx=x+d.first*policy.lookahead,fy=y+d.second*policy.lookahead;
                        const auto* ahead=tile(fx,fy);
                        // Native ahead-domain validation uses unwrapped coordinates;
                        // only the later neighboring probes wrap across the seam.
                        if (fx>=0 && fx<rules_.width && ahead && rules_.terrains[size_t(ahead->terrain)].land) {
                            cell.emptyAhead=std::none_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner==owner && u.x/policy.sector==fx/policy.sector && u.y/policy.sector==fy/policy.sector;});
                        }
                        const auto& explored=rivalExploration_[owner];
                        for (const auto& neighbor:config.directions) {
                            const int tx=wrap(int64_t(fx)+neighbor.first),ty=fy+neighbor.second;const auto* t=tile(tx,ty);if (!t) continue;
                            const auto& terrain=rules_.terrains[size_t(t->terrain)];
                            if (terrain.yield[0]>uint64_t(INT32_MAX/8)) throw std::runtime_error("Settlement food score overflow");
                            cell.food+=int(terrain.yield[0]);
                            if (terrain.land && !explored.count(size_t(ty)*rules_.width+tx)) ++cell.unseen;
                            if (std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.x==tx && u.y==ty;})) ++cell.occupied;
                        }
                        const auto score=settlementRoamScore(policy,cell,int(i),current->settlementHeading);
                        if (score>best) {best=score;decision=int(i)+1;}
                    }
                }
                if (decision<0) break;
                std::string message;
                if (!decision) {
                    const auto before=*current;const bool visible=tile(before.x,before.y)->visible;
                    if (foundCity(id,suggestedCityName(owner),message)) {
                        markCity(cities_.back());WorldAction action;action.kind=WorldActionKind::FoundCity;
                        action.actor=id;action.x=before.x;action.y=before.y;action.visible=visible;
                        action.before.push_back(before);action.citiesAfter.push_back(cities_.back());worldActions_.push_back(std::move(action));
                    }
                    break;
                }
                const auto d=config.directions[size_t(decision-1)];
                const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
                if ((cityAt(nx,ny) && cityAt(nx,ny)->owner!=owner) || !rules_.terrains[size_t(tile(nx,ny)->terrain)].land ||
                    std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner!=owner && u.x==nx && u.y==ny;})) break;
                if (!moveRivalUnit(id,d.first,d.second,message) || (current->x==x && current->y==y)) break;
                current->settlementHeading=decision-1;
            }
        finishRivalUnit();
    }
    noticeArguments_.clear();
}
} // namespace firstdawn
