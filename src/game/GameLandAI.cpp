#include "Game.h"
#include "LandAI.h"
#include "ProductionChoice.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t checkedMultiply(uint64_t a,uint64_t b) {
    if (b && a>uint64_t(INT64_MAX)/b) throw std::overflow_error("Land attack score overflow");
    return a*b;
}
}
int64_t landAttackScore(const RivalAttackRules& p,const LandAttack& c) {
    if (!c.attackerCost || c.stackCost>=uint64_t(INT64_MAX) || c.role<1 || c.role>3) throw std::invalid_argument("Invalid attack score input");
    uint64_t value=checkedMultiply(c.estimate,c.stackCost+1)/c.attackerCost;
    if (c.city) value=checkedMultiply(value,uint64_t(p.cityMultiplier));
    if (c.role==1 && c.posture==1) value=checkedMultiply(value,uint64_t(p.offensiveMultiplier));
    if (c.role==1 && checkedMultiply(c.attack,uint64_t(p.forceRatio))<c.force) value=checkedMultiply(value,uint64_t(p.overwhelmingMultiplier));
    return value>=uint64_t(p.threshold) ? int64_t(checkedMultiply(value,uint64_t(p.favorableWeight))) : -int64_t(p.unfavorablePenalty);
}
GarrisonDecision assessGarrison(const RivalLandRules& p,const GarrisonContext& c) {
    if (!c.home || (c.otherDefense>=0 && c.otherDefense<c.defense)) return {true,false};
    int divisor=c.threat ? p.threatDivisor : p.garrisonDivisor;
    if (c.palace) divisor-=p.palaceReduction;
    else if (!c.posture) divisor+=p.peacefulIncrease;
    if (divisor<=0) throw std::invalid_argument("Invalid garrison divisor");
    const uint64_t base=c.population/uint64_t(divisor);
    if (base>=c.defenders) return {true,true};
    const auto wanted=base+1;
    return {c.defenders==wanted || (c.bestAfterFortify && c.earlierDefenders<wanted),false};
}
int64_t landOccupationScore(const RivalOccupationRules& p,int64_t base,bool city,bool foreign) {
    return city && foreign ? p.emptyCityScore : base;
}
int64_t landRoamScore(const RivalLandRules& p,const LandRoam& c,int role,int roll,int direction,int heading) {
    if ((role!=1 && role!=2) || roll<0 || roll>=(c.observed ? p.randomBound : p.unseenRandomBound) || c.movement<0 || c.count<0 || c.friendlyAttack<0 || c.friendlyDefense<0 ||
        c.count>=INT64_MAX || c.friendlyAttack>INT64_MAX/10000 || c.friendlyDefense>INT64_MAX/10000)
        throw std::invalid_argument("Invalid land movement score input");
    int64_t base=roll;
    if (!c.observed) base-=role==1 ? int64_t(p.attackMovementWeight)*c.movement : int64_t(p.defenseTerrainPenalty)*c.terrainDefense;
    else if (!c.count) base+=int64_t(p.terrainDefenseWeight)*c.terrainDefense;
    else if (role==1) base+=int64_t(p.attackStackWeight)*c.friendlyDefense/(c.count+1);
    else base+=int64_t(p.defenseStackWeight)*c.friendlyAttack/(c.friendlyDefense+1);
    auto common=c;common.food=0;
    return base+settlementRoamScore(p,common,direction,heading);
}

int64_t Game::rivalAttackBonus(const Unit& attacker,const Unit& enemy,int posture) const {
    LandAttack target;const auto& policy=rules_.rivalAttack;
    target.estimate=attackEstimate(attacker,enemy);target.attackerCost=std::max<uint64_t>(1,rules_.units[size_t(attacker.type)].cost/uint64_t(policy.costUnit));
    target.attack=rules_.units[size_t(attacker.type)].attack;target.role=rules_.rivalSelection.roles.at(rules_.units[size_t(attacker.type)].id);target.posture=posture;target.city=cityAt(enemy.x,enemy.y)!=nullptr;
    for (const auto& u:units_) {
        if (u.owner==enemy.owner && u.x==enemy.x && u.y==enemy.y) {
            const auto cost=std::max<uint64_t>(1,rules_.units[size_t(u.type)].cost/uint64_t(policy.costUnit));
            if (cost>uint64_t(INT64_MAX)-target.stackCost) throw std::overflow_error("Attack stack cost overflow");
            target.stackCost+=cost;
        }
        if (u.owner==attacker.owner && u.x==attacker.x && u.y==attacker.y) target.force+=uint64_t(rules_.units[size_t(u.type)].attack);
    }
    return landAttackScore(policy,target);
}

int Game::rivalPosture(const Unit& unit,const WorldSites& sites) {
    return regionalPosture(unit.owner,sites.region[size_t(unit.y)*rules_.width+unit.x],sites);
}
void Game::refreshDosRegionPlans(int owner) {
    const auto* player=participant(owner);
    if (!player && owner!=barbarianOwner()) return;
    const int slot=player ? player->slot : 0;
    if (dosTroopCensus_ || dosMilitaryPower_) {
        uint64_t troops=0,power=0;
        for (const auto& u:units_) if (u.owner==owner) {
            const auto& type=rules_.units[size_t(u.type)];
            if (type.ability=="nuclear") continue;
            if (!u.cityReserve && !type.foundCity) ++troops;
            power+=uint64_t(type.attack)+type.defense;
        }
        if (dosTroopCensus_) (*dosTroopCensus_)[slot]=troops;
        if (dosMilitaryPower_) (*dosMilitaryPower_)[slot]=power;
    }
    if (!dosRegionPlans_ || !rules_.rivalStrategy.enabled || replacementSites_.dosRanks.empty()) return;
    auto& plans=*dosRegionPlans_;auto& own=plans.at(slot);
    const auto& sites=replacementSites_;
    auto rankAt=[&](int x,int y) {return sites.dosRanks.at(sites.region[size_t(y)*rules_.width+x]);};
    for (auto& row:own) row.attack=row.defense=row.cities=0;
    for (const auto& u:units_) {
        if (u.owner!=owner || !rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) continue;
        const auto& unit=rules_.units[size_t(u.type)];
        if (unit.ability=="nuclear") continue;
        auto& row=own.at(rankAt(u.x,u.y));row.attack+=unit.attack;row.defense+=unit.defense;
    }
    std::array<std::vector<City*>,16> towns;
    for (auto& city:cities_) if (city.owner==owner) {
        const int rank=rankAt(city.x,city.y);
        ++own.at(rank).cities;towns.at(rank).push_back(&city);
    }
    // A player updates their own census. Other players keep the values from their last turn.
    std::array<int64_t,16> areas{},candidates{};
    for (size_t cell=0;cell<tiles_.size();++cell) if (rules_.terrains[size_t(tiles_[cell].terrain)].land) {
        const size_t region=sites.region[cell];const int rank=sites.dosRanks[region];
        areas[rank]=int64_t(sites.regionAreas[region]);candidates[rank]=int64_t(sites.siteCounts[region]);
    }
    own.front().posture=own.back().posture=0;
    for (size_t rank=1;rank+1<own.size();++rank) {
        ContinentContext context;
        context.area=areas[rank];context.sites=candidates[rank];
        context.technology=knows(rules_.rivalStrategy.technology,owner);
        context.own={own[rank].attack,own[rank].defense,own[rank].cities};
        context.barbarianCities=plans.front()[rank].cities;
        const auto* human=participant(0);
        for (size_t other=1;other<plans.size();++other) {
            const auto& row=plans[other][rank];
            const bool isHuman=human && size_t(human->slot)==other;
            const int otherOwner=isHuman ? 0 : int(other);
            const bool peace=otherOwner!=owner && atPeace(owner,otherOwner);
            context.players.push_back({row.attack,row.defense,row.cities,isHuman,peace,
                otherOwner!=owner && !peace && hasContact(owner,otherOwner)});
        }
        const auto posture=continentStrategy(rules_.rivalStrategy,context);
        if (posture==own[rank].posture) continue;
        own[rank].posture=posture;
        if (owner && owner!=barbarianOwner()) {
            auto& regionTowns=towns[rank];
            std::sort(regionTowns.begin(),regionTowns.end(),[](const City* a,const City* b){return a->planningSlot<b->planningSlot;});
            for (auto* city:regionTowns) chooseCityProduction(*city);
        }
    }
}
int Game::regionalPosture(int owner,size_t region,const WorldSites& sites) {
    if (dosRegionPlans_ && !sites.dosRanks.empty()) {
        if (const auto* player=participant(owner)) return (*dosRegionPlans_)[player->slot][sites.dosRanks[region]].posture;
    }
    auto& postures=pendingTurn_.postures;
    const auto key=std::make_pair(owner,region);
    const auto known=postures.find(key);if (known!=postures.end()) return known->second;
    if (!rules_.rivalStrategy.enabled) return rules_.rivalSelection.strategy;
    std::map<int,ContinentForce> forces;ContinentContext context;
    for (const auto& u:units_) if (sites.region[size_t(u.y)*rules_.width+u.x]==region && rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) {
        forces[u.owner].attack+=rules_.units[size_t(u.type)].attack;forces[u.owner].defense+=rules_.units[size_t(u.type)].defense;
    }
    for (const auto& c:cities_) if (sites.region[size_t(c.y)*rules_.width+c.x]==region) ++forces[c.owner].cities;
    context.own=forces[owner];context.area=sites.regionAreas[region];context.sites=sites.siteCounts[region];
    context.technology=knows(rules_.rivalStrategy.technology,owner);
    for (auto& f:forces) {
        if (f.first==barbarianOwner()) {context.barbarianCities=f.second.cities;continue;}
        auto& force=f.second;force.human=!f.first;
        force.peace=f.first!=owner && atPeace(owner,f.first);
        force.hostile=!force.peace && hasContact(owner,f.first);
        context.players.push_back(force);
    }
    return postures[key]=continentStrategy(rules_.rivalStrategy,context);
}
void Game::advanceRivalLandUnit(Unit& soldier,const WorldSites& sites,bool freeRail) {
    const auto& p=rules_.rivalLand;
    const auto id=soldier.id;
    auto* current=&soldier;
    auto role=[&](const Unit& u){const auto it=rules_.rivalSelection.roles.find(rules_.units[size_t(u.type)].id);return it==rules_.rivalSelection.roles.end() ? -1 : it->second;};
    auto threatened=[&](const Unit& u) {
        return std::any_of(units_.begin(),units_.end(),[&](const Unit& other) {
            if (other.owner==u.owner || !rules_.terrains[size_t(tile(other.x,other.y)->terrain)].land) return false;
            int dx=std::abs(u.x-other.x);if (rules_.wrapX) dx=std::min(dx,rules_.width-dx);
            return dx<=1 && std::abs(u.y-other.y)<=1 && (dx || u.y!=other.y);
        });
    };
    const bool danger=pendingTurn_.started ? pendingTurn_.threat : threatened(*current);
    pendingTurn_.threat=danger;const auto* city=cityAt(current->x,current->y);
    const auto& missions=rules_.rivalMissions;
    std::optional<std::map<size_t,int>> siteInfluence;
    if (!pendingTurn_.started && pendingTurn_.part!=RoundPart::Legacy && city) {
        const int priority=localDefensePriority(rules_,*current,units_,*tile(city->x,city->y),city);
        if (priority) {
            requestDefense(city->owner,city->x,city->y,priority,city->id);
            current->clearLandDestination();
            current->moves=0;
            return;
        }
    }
    if (!pendingTurn_.started && role(*current)==2 && city && city->owner==current->owner) {
        GarrisonContext c;c.population=city->population;c.home=current->home!=0;c.defense=rules_.units[size_t(current->type)].defense;
        c.threat=danger;c.palace=cityEffect(*city,"capital")!=0;c.posture=rivalPosture(*current,sites);
        const auto& ground=*tile(current->x,current->y);uint64_t best=0,otherBest=0;EntityId defender=0;bool other=false;
        for (const auto& u:units_) if (u.owner==current->owner && u.x==current->x && u.y==current->y) {
            if (role(u)==2) {++c.defenders;if (u.rosterSlot<current->rosterSlot) ++c.earlierDefenders;}
            auto probe=u;if (u.id==id) probe.activity=Activity::Fortified;
            const auto score=defenderScore(probe,ground);
            if (!defender || score>best) {best=score;defender=u.id;}
            if (u.id!=id && (!other || score>otherBest)) {other=true;otherBest=score;c.otherDefense=rules_.units[size_t(u.type)].defense;}
        }
        c.bestAfterFortify=defender==id;
        const auto decision=assessGarrison(p,c);
        if (decision.request) requestDefense(city->owner,city->x,city->y,missions.reinforcementPriority,city->id);
        if (decision.hold) {
            current->clearLandDestination();
            current->activity=pendingTurn_.part==RoundPart::Legacy ? Activity::Fortified : Activity::Fortifying;
            current->moves=0;return;
        }
    }
    if (!pendingTurn_.started && danger && !rules_.rivalAttack.enabled) return;
    auto& visited=pendingTurn_.visited;
    std::vector<size_t> route;
    if(!pendingTurn_.started) {
        if (pendingTurn_.stage!=UnitPass::Roster) current->moves=unitMovement(*current);
        current->activity=Activity::Active;pendingTurn_.started=true;
        visited.insert(size_t(current->y)*rules_.width+current->x);
    }
    for (;;) {
        if(current->landTargetX>=0 && current->x==current->landTargetX && current->y==current->landTargetY) {current->clearLandDestination();break;}
        if(current->moves<=0 || (!rules_.rivalAttack.enabled && threatened(*current))) break;
        const int x=current->x,y=current->y;
        const size_t position=size_t(y)*rules_.width+x;bool observed=tiles_[position].explored;
        for (const auto& memory:rivalExploration_) if (memory.first!=current->owner && memory.second.count(position)) observed=true;
        int direction=-1;int64_t best=INT64_MIN;
        if(current->landTargetX>=0) {
            if(!validLandDestination(*current)) {current->clearLandDestination();break;}
            direction=rivalRouteDirection(*current,rivalPosture(*current,sites),freeRail,route);
            if(direction==-2) current->clearLandDestination();
        } else {
            if (!danger && missions.enabled && missions.settlementSitePriority && pendingTurn_.part!=RoundPart::Legacy &&
                !cityAt(x,y) && sites.quality[position] && !threatened(*current)) {
                const auto& opening=rules_.rivalOpening;
                const bool nearbyHut=std::any_of(opening.directions.begin(),opening.directions.end(),[&](const auto& d) {
                    const int cx=wrap(int64_t(x)+d.first),cy=y+d.second;
                    return tile(cx,cy) && huts_.count(size_t(cy)*rules_.width+cx);
                });
                if (!nearbyHut) {
                    int64_t nearest=INT64_MAX/2;
                    for (const auto& c:cities_) nearest=std::min(nearest,int64_t(civilWarDistance(rules_,x,y,c.x,c.y)));
                    if (!siteInfluence) siteInfluence=citySiteInfluence(sites);
                    if (openingSettlementDecision(opening,settlementNeighborhood(sites,*siteInfluence,x,y),nearest,false,worldSettings_.earth && !turn_)>=0)
                        recordSettlementSite(current->owner,x,y);
                }
            }
        }
        if (current->landTargetX<0 && direction!=-2) for (size_t i=0;i<rules_.rivalOpening.directions.size();++i) {
            const auto d=rules_.rivalOpening.directions[i];const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;const auto* target=tile(nx,ny);
            if (!target || !rules_.terrains[size_t(target->terrain)].land) continue;
            const auto* town=cityAt(nx,ny);
            LandRoam c;bool foreign=false;
            for (const auto& u:units_) if (u.x==nx && u.y==ny) {
                if (u.owner!=current->owner) foreign=true;
                else {++c.count;c.friendlyAttack+=rules_.units[size_t(u.type)].attack;c.friendlyDefense+=rules_.units[size_t(u.type)].defense;}
            }
            if (c.count>=p.stackLimit) continue;
            const Unit* enemy=nullptr;
            if (foreign) {
                if (!rules_.rivalAttack.enabled || current->moves<rules_.rivalAttack.minimumMoves || !rules_.units[size_t(current->type)].attack) continue;
                enemy=strongestDefender(*current,nx,ny);
                const auto first=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.owner!=current->owner && u.x==nx && u.y==ny;});
                if (!enemy || atPeace(current->owner,enemy->owner) || (!town && first!=units_.end() && rules_.units[size_t(first->type)].domain==Domain::Air)) continue;
            } else if(town && town->owner!=current->owner &&
                (!rules_.rivalOccupation.enabled || atPeace(current->owner,town->owner))) continue;
            c.terrainDefense=rules_.terrains[size_t(target->terrain)].defensePercent/p.terrainDefenseUnit;
            c.movement=rules_.terrains[size_t(target->terrain)].movement;c.observed=observed;
            if (c.count) c.friendlyPenalty=rules_.units[size_t(current->type)].defense;
            const int fx=x+d.first*p.lookahead,fy=y+d.second*p.lookahead;const auto* ahead=tile(fx,fy);
            if (fx>=0 && fx<rules_.width && ahead && rules_.terrains[size_t(ahead->terrain)].land)
                c.emptyAhead=std::none_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner==current->owner && u.x/p.sector==fx/p.sector && u.y/p.sector==fy/p.sector;});
            for (const auto& n:rules_.rivalOpening.directions) {
                const int tx=wrap(int64_t(fx)+n.first),ty=fy+n.second;const auto* t=tile(tx,ty);if (!t) continue;
                if (rules_.terrains[size_t(t->terrain)].land && !rivalExploration_[current->owner].count(size_t(ty)*rules_.width+tx)) ++c.unseen;
                if (std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.x==tx && u.y==ty;})) ++c.occupied;
            }
            auto score=landRoamScore(p,c,role(*current),random(observed ? p.randomBound : p.unseenRandomBound),int(i),current->landHeading);
            if (enemy) {
                const auto bonus=rivalAttackBonus(*current,*enemy,rivalPosture(*current,sites));
                if (bonus<=0) continue;
                if (score>INT64_MAX-bonus) throw std::overflow_error("Attack preference overflow");
                score+=bonus;
            } else if(town && town->owner!=current->owner) score=landOccupationScore(rules_.rivalOccupation,score,true,true);
            else if (danger) continue; // Escape/ZOC routing needs the native strategic dispatcher.
            if (score>best) {best=score;direction=int(i);}
        }
        if (direction<0) break;
        const auto d=rules_.rivalOpening.directions[size_t(direction)];std::string message;
        const int previousMoves=current->moves;
        const bool classicMission=current->landTargetX>=0 && !improvedRivalRoutes();
        if (!moveWithReplay(id,d.first,d.second,message)) {
            // The DOS dispatcher chooses a new order with the unspent moves after a ZOC refusal.
            if (classicMission && message=="notice.zone_of_control") continue;
            break;
        }
        if (gameOver()) break;
        auto moved=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
        if (moved==units_.end()) break;
        current=&*moved;
        if (current->x==x && current->y==y && current->moves>=previousMoves) break;
        if (!classicMission) current->landHeading=direction;
        if ((current->x!=x || current->y!=y) && !visited.insert(size_t(current->y)*rules_.width+current->x).second) break;
        if(requestSightContact(*current)) return;
        if (!rules_.rivalAttack.enabled && threatened(*current)) break;
    }
}
}
