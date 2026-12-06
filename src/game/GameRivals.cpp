#include "Game.h"
#include "Settlement.h"
#include "ProductionChoice.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
ProductionContext Game::productionContext(const City& c) const {
    const auto& p=rules_.rivalSelection;
    auto numeric=[](uint64_t value) {
        if (value>uint64_t(INT64_MAX)) throw std::runtime_error("Production context exceeds score range");
        return int64_t(value);
    };
    ProductionContext context;const auto out=cityOutput(c.id);
    context.humanShipBuilt=std::any_of(spaceship_.begin(),spaceship_.end(),[](uint64_t n){return n!=0;});
    context.humanShipLaunched=launched();
    context.population=numeric(c.population);context.food=numeric(out.food)-numeric(out.consumption);
    context.shields=numeric(out.grossShields);context.trade=numeric(out.trade);context.corruption=numeric(out.corruption);
    context.barracks=c.buildings.count("barracks");context.granary=c.buildings.count("granary");
    context.palace=c.buildings.count("palace");context.disorder=out.disorder;
    context.advancedGovernment=std::find(p.earlyGovernments.begin(),p.earlyGovernments.end(),government(c.owner))==p.earlyGovernments.end();
    const auto* player=participant(c.owner);
    if (player) context.personality=p.personalities.at(player->civilization);
    const bool plan=rules_.rivalStrategy.enabled && rules_.generation.start.terrainScores.size()==rules_.terrains.size();
    std::optional<WorldSites> derived;
    if (!plan) {
        std::vector<int> terrain;terrain.reserve(tiles_.size());
        for (const auto& tile:tiles_) terrain.push_back(tile.terrain);
        derived.emplace().region=worldRegions(rules_,terrain);
    }
    const WorldSites& sites=plan ? turnSites(derived) : *derived;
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
    context.campaign=campaignCouncil();
    context.support=numeric(out.support);
    context.atWar=std::any_of(participants_.begin(),participants_.end(),[&](const auto& other){
        return other.owner!=c.owner && hasContact(c.owner,other.owner) && !atPeace(c.owner,other.owner);
    });
    context.continentDefense=forces[c.owner].defense;
    if (plan && dosRegionPlans_ && player && !sites.dosRanks.empty()) {
        const auto& saved=(*dosRegionPlans_)[player->slot][sites.dosRanks[region]];
        context.strategy=saved.posture;context.continentDefense=saved.defense;
    } else if (plan) {
        ContinentContext assessment;assessment.own=forces[c.owner];
        assessment.area=numeric(sites.regionAreas[region]);
        assessment.sites=numeric(sites.siteCounts[region]);
        assessment.technology=knows(rules_.rivalStrategy.technology,c.owner);
        for (auto& player:forces) {
            if (player.first==barbarianOwner()) {assessment.barbarianCities=player.second.cities;continue;}
            auto& force=player.second;force.human=player.first==0;
            force.peace=player.first!=c.owner && atPeace(c.owner,player.first);
            force.hostile=!force.peace && hasContact(c.owner,player.first);
            assessment.players.push_back(force);
        }
        context.strategy=continentStrategy(rules_.rivalStrategy,assessment);
    }
    for (const auto& u:units_) if (u.owner==c.owner) {
        if (!u.cityReserve || sameRegion(u.x,u.y)) ++context.army;
        const auto& id=rules_.units[size_t(u.type)].id;++context.totalUnits[id];
        if (sameRegion(u.x,u.y)) ++context.units[id];
        if (u.x==c.x && u.y==c.y) {
            context.occupied=true;if (p.roles.at(id)==2) ++context.defenders;
        }
    }
    if (dosTribeFlags_) {
        const auto field=reportedActiveForces(c.owner);
        for (size_t i=0;i<field.size();++i) context.totalUnits[rules_.units[i].id]=field[i];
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
        const int bomber=rules_.unit(extended.bomber);
        if (bomber>=0) context.humanBombers=reportedActiveForces()[size_t(bomber)];
        for (const auto& group:extended.knowledgeGroups) context.missingKnowledgeGroups.push_back(
            std::any_of(group.begin(),group.end(),[&](const std::string& id){return knows(id) && !knows(id,c.owner);}));
    }
    return context;
}
std::array<std::string,2> Game::cityProductionAdvice(const City& c) const {
    std::array<std::string,2> advice{};
    if (!rules_.rivalSelection.enabled) return advice;
    const auto context=productionContext(c);
    // Viewing a recommendation does not advance the campaign's random stream.
    selectEconomicProduction(rules_,context,productionChoices(c.id),[](int){return 0;},&advice);
    return advice;
}
bool Game::chooseCityProduction(City& c) {
    if ((!c.owner && !c.autoProduction) || !rules_.rivalSelection.enabled) return false;
    const auto& extended=rules_.extendedSelection;
    const auto choice=selectEconomicProduction(rules_,productionContext(c),productionChoices(c.id),[&](int max){return random(max);});
    // Older scenario profiles preserve their deferred civilian queues.
    if (!choice || (!campaignCouncil() && extended.enabled && (*choice==extended.diplomat || *choice==extended.caravan))) return false;
    c.production=*choice;c.inheritedProduction=false;
    return true;
}

int openingSettlementDecision(const RivalOpeningRules& rules,const std::vector<int>& qualities,
                              int64_t nearestCityDistance,bool blocked,bool firstEarthTurn) {
    if (qualities.size()!=rules.directions.size()+1) throw std::invalid_argument("Invalid settlement neighborhood");
    if (!qualities.front() || blocked) return -1;
    const bool historical=firstEarthTurn && rules.earthFirstTurnQuality>0;
    const auto best=historical ? size_t{0} : size_t(std::max_element(qualities.begin(),qualities.end())-qualities.begin());
    const int quality=historical ? rules.earthFirstTurnQuality : qualities[best];
    if (quality<rules.minimumQuality || int64_t(quality)+nearestCityDistance<rules.distanceThreshold) return -1;
    return int(best);
}

int64_t settlementRoamScore(const RivalExpansionRules& p,const SettlementRoam& c,int direction,int heading) {
    if (direction<0 || direction>=8 || heading<-1 || heading>=8) throw std::invalid_argument("Invalid settlement heading");
    int angle=heading<0 ? 0 : std::abs(direction-heading);angle=std::min(angle,8-angle);
    return -int64_t(p.turnPenalty)*angle*angle+
        (c.emptyAhead ? p.emptySectorBonus : 0)+int64_t(p.unseenBonus)*c.unseen+
        int64_t(p.foodWeight)*c.food-int64_t(p.occupiedPenalty)*c.occupied-c.friendlyPenalty;
}

Work Game::rivalEngineeringOrder(const Unit& u,const City& nearest,int64_t distance,const WorldSites& sites,int& direction) {
    const auto& p=rules_.rivalEngineering;
    const auto& cell=*tile(u.x,u.y);
    const auto& steps=rules_.rivalOpening.directions;
    const auto& eligible=knows(p.terrainTechnology,u.owner) ? p.advancedTerrains : p.earlyTerrains;
    auto includes=[](const std::vector<int>& list,int terrain){return std::find(list.begin(),list.end(),terrain)!=list.end();};
    auto suitable=[&](int x,int y,int terrain) {
        return terrain!=p.smallCityTerrain || nearest.population>=uint64_t(p.minimumPopulation) || worldSpecial(rules_,seed_,wrap(x),y);
    };
    auto improvement=[&](int x,int y,const Tile& t) {
        if (cityAt(x,y) || t.irrigation || t.mine) return Work::None;
        const auto& works=rules_.terrains[size_t(t.terrain)].work;
        if (works[2].turns && works[2].result<0 && works[2].bonus>=2) return Work::Mine;
        if (works[1].turns && works[1].result<0 && works[1].bonus==1 && irrigationWater(x,y)) return Work::Irrigation;
        return Work::None;
    };
    const bool own=nearest.owner==u.owner;
    const bool inCity=cityAt(u.x,u.y)!=nullptr;
    const auto roadTech=workTechnology(Work::Road,cell.terrain);
    const bool canRoad=!inCity && workRule(Work::Road,cell.terrain).turns;
    if (own && distance>0 && distance<=p.radius && suitable(u.x,u.y,cell.terrain) &&
        (includes(eligible,cell.terrain) || rivalPosture(u,sites)==5)) {
        const auto work=improvement(u.x,u.y,cell);
        if (work!=Work::None) return work;
        if (canRoad && !cell.road && (cell.irrigation || cell.mine) && includes(p.farmRoadTerrains,cell.terrain)) return Work::Road;
        if (canRoad && !cell.railroad && knows(rules_.improvements.railroadTechnology,u.owner) &&
            tileYield(u.x,u.y,false,nearest.id)[1]>=(cell.road ? 1u : 2u))
            return cell.road ? Work::Railroad : Work::Road;
    }
    if (cell.pollution && rules_.improvements.pollutionCleanup.turns) return Work::Pollution;
    if (!own) return Work::None;
    if (distance<=p.searchDistance) {
        // The original shifts the first candidate one direction each round.
        for (size_t i=1;i<=steps.size();++i) {
            const auto index=size_t((turn_%steps.size()+i)%steps.size());const auto& d=steps[index];
            const int x=u.x+d.first,y=u.y+d.second;
            const auto* t=tile(x,y);
            if (!t || !includes(eligible,t->terrain) || !suitable(x,y,t->terrain)) continue;
            const int dx=std::abs(x-nearest.x),dy=std::abs(y-nearest.y);
            if (std::max(dx,dy)+std::min(dx,dy)/2>p.radius ||
                std::any_of(units_.begin(),units_.end(),[&](const Unit& other){return other.x==wrap(x) && other.y==y;})) continue;
            if (improvement(x,y,*t)!=Work::None) {direction=int(index)+1;return Work::None;}
        }
    }
    if (!canRoad || cell.road || (!roadTech.empty() && !knows(roadTech,u.owner))) return Work::None;
    if (distance<=p.radius && includes(p.cityRoadTerrains,cell.terrain)) return Work::Road;
    unsigned roads=0;int count=0;bool extension=false;
    for (size_t i=0;i<steps.size();++i) {
        const auto& d=steps[i];const auto* near=tile(u.x+d.first,u.y+d.second);
        if (!near || !near->road) continue;
        roads|=1u<<i;++count;
        const auto* far=tile(u.x+2*d.first,u.y+2*d.second);
        if (far && far->road) extension=true;
    }
    if (count<4 && ((roads & (roads>>4)) || (distance==1 && includes(p.farmRoadTerrains,cell.terrain)))) return Work::Road;
    if (count==1 && extension && rules_.terrains[size_t(cell.terrain)].movement==1) return Work::Road;
    return Work::None;
}

const WorldSites& Game::turnSites(std::optional<WorldSites>& cache) const {
    if (!replacementSites_.dosRanks.empty()) return replacementSites_;
    if (!cache) {
        std::vector<int> terrain;terrain.reserve(tiles_.size());
        for (const auto& t:tiles_) terrain.push_back(t.terrain);
        cache=evaluateWorldSites(rules_,seed_,terrain);
    }
    return *cache;
}
std::map<size_t,int> Game::citySiteInfluence(const WorldSites& sites) const {
    const auto& config=rules_.rivalOpening;
    std::map<size_t,int> influence;
    auto qualityAt=[&](size_t index) {
        const auto entry=influence.find(index);
        return entry==influence.end() ? int(sites.quality[index]) : entry->second;
    };
    auto markCity=[&](const City& c) {
        // Native city influence replaces eligible center/radius scores with owner
        // slots and caps the surrounding ring. Low values are never founding sites.
        const auto* player=participant(c.owner);
        const int slot=player ? player->slot : 1;
        auto mark=[&](const auto& offsets,bool excluded) {
            for (const auto& d:offsets) {
                const int x=wrap(int64_t(c.x)+d.first);const int64_t y=int64_t(c.y)+d.second;
                if (y<0 || y>=rules_.height || !tile(x,int(y))) continue;
                const auto index=size_t(y)*rules_.width+x;
                if (excluded) influence[index]=slot;
                else if (qualityAt(index)>config.nearbyQuality) influence[index]=config.nearbyQuality;
            }
        };
        mark(config.nearbyOffsets,false);mark(config.excludedOffsets,true);
    };
    for (const auto& c:cities_) markCity(c);
    return influence;
}
std::vector<int> Game::settlementNeighborhood(const WorldSites& sites,const std::map<size_t,int>& influence,int x,int y) const {
    auto quality=[&](int cx,int cy) {
        if (!tile(cx,cy)) return 0;
        const size_t index=size_t(cy)*rules_.width+cx;
        const auto found=influence.find(index);
        return found==influence.end() ? sites.quality[index] : found->second;
    };
    std::vector<int> values{quality(x,y)};
    for (const auto& d:rules_.rivalOpening.directions) values.push_back(quality(wrap(int64_t(x)+d.first),y+d.second));
    return values;
}
void Game::advanceRivalSettler(Unit& settler,const WorldSites& sites) {
    const auto& config=rules_.rivalOpening;
    auto* current=&settler;
    const auto id=settler.id;
    const int owner=settler.owner;
    const bool hasCity=std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==owner;});
    const auto influence=citySiteInfluence(sites);
    std::vector<size_t> route;
    if (!pendingTurn_.started) {
        if (pendingTurn_.stage!=UnitPass::Roster) current->moves=unitMovement(*current);
        pendingTurn_.started=true;
    }
    if (pendingTurn_.stage==UnitPass::Settlers && requestSightContact(*current)) return;
    auto& visited=pendingTurn_.visited;
    for (;;) {
        if(current->moves<=0) break;
        const int x=current->x,y=current->y;
        if (!visited.insert(size_t(y)*rules_.width+x).second) break;
        int64_t nearest=INT64_MAX/2;const City* nearestCity=nullptr;
        for (const auto& c:cities_) {
            const auto range=int64_t(civilWarDistance(rules_,x,y,c.x,c.y));
            if (!nearestCity || range<nearest || (range==nearest && c.planningSlot<nearestCity->planningSlot)) {nearest=range;nearestCity=&c;}
        }
        bool blocked=false;
        for (const auto& other:units_) if (other.owner!=owner &&
            rules_.terrains[size_t(tile(other.x,other.y)->terrain)].land &&
            civilWarDistance(rules_,x,y,other.x,other.y)<=1) {blocked=true;break;}
        clearSettlementSites(owner,x,y,0);
        const auto values=settlementNeighborhood(sites,influence,x,y);
        int decision=openingSettlementDecision(config,values,nearest,blocked,worldSettings_.earth && turn_==0);
        if (decision<0 && campaignTurns_ && difficulty_ && nearestCity && !nearestCity->owner && !blocked &&
            nearest>1 && researchAdvanceCount(owner)<researchAdvanceCount() &&
            values.front()>=rules_.campaignDifficulty.frontierQuality &&
            nearest+values.front()>=rules_.campaignDifficulty.frontierDistanceScore)
            decision=0;
        if (current->landFieldTarget) {
            // A local founding or scouting order supersedes the saved DOS destination.
            if (decision>=0 || (x==current->landTargetX && y==current->landTargetY) || !validLandDestination(*current)) {
                current->clearLandDestination();
            } else {
                const int dir=rivalRouteDirection(*current,rivalPosture(*current,sites),true,route);
                if (dir>=0) decision=dir+1;
                else current->clearLandDestination();
            }
        }
        if (decision<0 && pendingTurn_.part!=RoundPart::Legacy && rules_.rivalLand.enabled) {
            const int priority=localDefensePriority(rules_,*current,units_,*tile(x,y),nullptr);
            if (priority) requestDefense(owner,x,y,priority);
        }
        if (decision<0 && nearestCity && hasCity && !blocked && rules_.rivalEngineering.enabled &&
            pendingTurn_.part!=RoundPart::Legacy && rules_.units[size_t(current->type)].workPerTurn) {
            const auto job=rivalEngineeringOrder(*current,*nearestCity,nearest,sites,decision);
            if (job!=Work::None) {
                if (job==Work::Road || job==Work::Railroad) {
                    // R checks the crossing technology even on an existing river road.
                    const auto crossing=workTechnology(Work::Road,tile(x,y)->terrain);
                    if (!crossing.empty() && !knows(crossing,owner)) {cancelWork(*current);break;}
                }
                if (current->work!=job || current->activity!=Activity::Working) {
                    const auto accrued=current->activity==Activity::Working ?
                        workRule(current->work,current->workTerrain).turns-current->workRemaining : 0;
                    const auto duration=workRule(job,tile(x,y)->terrain).turns;
                    current->work=job;current->workTerrain=tile(x,y)->terrain;current->activity=Activity::Working;
                    current->workRemaining=duration-std::min(duration,accrued);
                }
                workStep(*current,false);
                // A save at the next sighting must already reflect this tile change.
                for (auto& other:units_) if (other.activity==Activity::Working && other.x==x && other.y==y && obsoleteWork(other)) cancelWork(other);
                break;
            }
        }
        if (current->activity==Activity::Working) cancelWork(*current);
        if (decision<0 && hasCity && rules_.rivalExpansion.enabled && !blocked) {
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
                WorldAction action;action.kind=WorldActionKind::FoundCity;
                action.actor=id;action.x=before.x;action.y=before.y;action.visible=visible;
                action.before.push_back(before);action.citiesAfter.push_back(cities_.back());worldActions_.push_back(std::move(action));
            }
            break;
        }
        const auto d=config.directions[size_t(decision-1)];
        const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
        if ((cityAt(nx,ny) && cityAt(nx,ny)->owner!=owner) || !rules_.terrains[size_t(tile(nx,ny)->terrain)].land ||
            std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner!=owner && u.x==nx && u.y==ny;})) break;
        const bool classicMission=current->landFieldTarget && !improvedRivalRoutes();
        if (!moveWithReplay(id,d.first,d.second,message)) {
            if (classicMission && message=="notice.zone_of_control") {
                visited.erase(size_t(y)*rules_.width+x);
                continue;
            }
            break;
        }
        current=editableUnit(id);
        if (!current || (current->x==x && current->y==y)) break;
        current->settlementHeading=decision-1;
        if(requestSightContact(*current)) return;
    }
}
} // namespace firstdawn
