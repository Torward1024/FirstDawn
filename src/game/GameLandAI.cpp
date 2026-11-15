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
    if (!c.attackerCost || c.stackCost>=uint64_t(INT64_MAX) || (c.role!=1 && c.role!=2)) throw std::invalid_argument("Invalid attack score input");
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

void Game::advanceRivalLand(std::optional<WorldSites>& cache) {
    const auto& p=rules_.rivalLand;
    if (!p.enabled || !rules_.generation.native) return;
    auto role=[&](const Unit& u){const auto it=rules_.rivalSelection.roles.find(rules_.units[size_t(u.type)].id);return it==rules_.rivalSelection.roles.end() ? -1 : it->second;};
    auto eligible=[&](const Unit& u){const auto& s=rules_.units[size_t(u.type)];return u.owner && (pendingTurn_.owner<0 || u.owner==pendingTurn_.owner) && !u.transport && s.domain==Domain::Land &&
        rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land &&
        (role(u)==1 || role(u)==2) && u.activity!=Activity::Working &&
        std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==u.owner;});};
    if (std::none_of(units_.begin(),units_.end(),eligible)) {
        if (pendingTurn_.owner<0) garrisonRequests_.clear();
        return;
    }
    updateVision();
    const auto& sites=turnSites(cache);
    auto& postures=pendingTurn_.postures;
    auto posture=[&](const Unit& unit) {
        const auto region=sites.region[size_t(unit.y)*rules_.width+unit.x];const auto key=std::make_pair(unit.owner,region);
        const auto known=postures.find(key);if (known!=postures.end()) return known->second;
        if (!rules_.rivalStrategy.enabled) return rules_.rivalSelection.strategy;
        std::map<int,ContinentForce> forces;ContinentContext context;
        for (const auto& u:units_) if (sites.region[size_t(u.y)*rules_.width+u.x]==region && rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) {
            forces[u.owner].attack+=rules_.units[size_t(u.type)].attack;forces[u.owner].defense+=rules_.units[size_t(u.type)].defense;
        }
        for (const auto& c:cities_) if (sites.region[size_t(c.y)*rules_.width+c.x]==region) ++forces[c.owner].cities;
        context.own=forces[unit.owner];context.area=std::count(sites.region.begin(),sites.region.end(),region);context.sites=sites.siteCounts[region];
        context.technology=knows(rules_.rivalStrategy.technology,unit.owner);
        for (auto& f:forces) {f.second.human=!f.first;context.players.push_back(f.second);}
        return postures[key]=continentStrategy(rules_.rivalStrategy,context);
    };
    auto threatened=[&](const Unit& u) {
        return std::any_of(units_.begin(),units_.end(),[&](const Unit& other) {
            if (other.owner==u.owner || !rules_.terrains[size_t(tile(other.x,other.y)->terrain)].land) return false;
            int dx=std::abs(u.x-other.x);if (rules_.wrapX) dx=std::min(dx,rules_.width-dx);
            return dx<=1 && std::abs(u.y-other.y)<=1 && (dx || u.y!=other.y);
        });
    };
    auto& order=pendingTurn_.order;
    if(order.empty()) {
        if (pendingTurn_.owner<0) assignRivalMissions(-1,cache);
        std::vector<std::pair<int,EntityId>> bySlot;
        for (const auto& u:units_) if (u.activity!=Activity::Sentry && eligible(u)) {
            if (const auto* player=participant(u.owner)) bySlot.emplace_back(player->slot,u.id);
        }
        std::sort(bySlot.begin(),bySlot.end());
        for (const auto& entry:bySlot) order.push_back(entry.second);
    }
    const bool freeRail=rules_.improvedRivalRoutes && !order.empty() &&
        std::any_of(tiles_.begin(),tiles_.end(),[](const Tile& tile){return tile.railroad;});
    while(!gameOver() && pendingTurn_.cursor<order.size()) {
        const auto id=order[pendingTurn_.cursor];
        auto current=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
        if(current==units_.end()) {finishRivalUnit();continue;}
        if(requestSightContact(*current)) return;
        const bool danger=pendingTurn_.started ? pendingTurn_.threat : threatened(*current);
        pendingTurn_.threat=danger;const auto* city=cityAt(current->x,current->y);
        if (!pendingTurn_.started && role(*current)==2 && city && city->owner==current->owner) {
            GarrisonContext c;c.population=city->population;c.home=current->home!=0;c.defense=rules_.units[size_t(current->type)].defense;
            c.threat=danger;c.palace=cityEffect(*city,"capital")!=0;c.posture=posture(*current);
            const auto& ground=*tile(current->x,current->y);uint64_t best=0,otherBest=0;EntityId defender=0;bool other=false;
            for (const auto& u:units_) if (u.owner==current->owner && u.x==current->x && u.y==current->y) {
                if (role(u)==2) {++c.defenders;if (u.id<id) ++c.earlierDefenders;}
                auto probe=u;if (u.id==id) probe.activity=Activity::Fortified;
                const auto score=defenderScore(probe,ground);
                if (!defender || score>best) {best=score;defender=u.id;}
                if (u.id!=id && (!other || score>otherBest)) {other=true;otherBest=score;c.otherDefense=rules_.units[size_t(u.type)].defense;}
            }
            c.bestAfterFortify=defender==id;
            const auto decision=assessGarrison(p,c);
            if (decision.request) requestGarrison(*city);
            if (decision.hold) {
                current->clearLandDestination();
                current->activity=Activity::Fortified;current->moves=0;finishRivalUnit();continue;
            }
        }
        if (!pendingTurn_.started && danger && !rules_.rivalAttack.enabled) {finishRivalUnit();continue;}
        auto& visited=pendingTurn_.visited;
        std::vector<size_t> route;
        if(!pendingTurn_.started) {
            current->activity=Activity::Active;current->moves=unitMovement(*current);pendingTurn_.started=true;
            visited.insert(size_t(current->y)*rules_.width+current->x);
        }
        for (;;) {
            if(current->landTargetX>=0 && current->x==current->landTargetX && current->y==current->landTargetY) {current->clearLandDestination();break;}
            if(requestSightContact(*current)) return;
            if(current->moves<=0 || (!rules_.rivalAttack.enabled && threatened(*current))) break;
            const int x=current->x,y=current->y;
            const size_t position=size_t(y)*rules_.width+x;bool observed=tiles_[position].explored;
            for (const auto& memory:rivalExploration_) if (memory.first!=current->owner && memory.second.count(position)) observed=true;
            int direction=-1;int64_t best=INT64_MIN;
            if(current->landTargetX>=0) {
                if(!validLandDestination(*current)) {current->clearLandDestination();break;}
                direction=rivalRouteDirection(*current,posture(*current),freeRail,route);
                if(direction==-2) current->clearLandDestination();
            } else for (size_t i=0;i<rules_.rivalOpening.directions.size();++i) {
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
                    const auto bonus=rivalAttackBonus(*current,*enemy,posture(*current));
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
            if (!moveRivalUnit(id,d.first,d.second,message) || gameOver()) break;
            current=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
            if (current==units_.end()) break;
            if (current->x==x && current->y==y && current->moves>=previousMoves) break;
            current->landHeading=direction;
            if ((current->x!=x || current->y!=y) && !visited.insert(size_t(current->y)*rules_.width+current->x).second) break;
            if(requestSightContact(*current)) return;
            if (!rules_.rivalAttack.enabled && threatened(*current)) break;
        }
        finishRivalUnit();
    }
    noticeArguments_.clear();
}
}
