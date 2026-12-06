#include "ProductionChoice.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace firstdawn {
namespace {
int64_t plus(int64_t a,int64_t b) {
    if ((b>0 && a>INT64_MAX-b) || (b<0 && a<INT64_MIN-b)) throw std::runtime_error("Production score overflow");
    return a+b;
}
int64_t times(int64_t a,int64_t b) {
    if (b<0) throw std::runtime_error("Invalid production score multiplier");
    if (b && (a>INT64_MAX/b || a<INT64_MIN/b)) throw std::runtime_error("Production score overflow");
    return a*b;
}
int64_t count(const std::map<std::string,int64_t>& values,const std::string& id) {
    const auto it=values.find(id);return it==values.end() ? 0 : it->second;
}
}
int continentStrategy(const RivalStrategyRules& p,const ContinentContext& c) {
    bool attack=c.barbarianCities>0,defend=false;int presence=0;
    int64_t defenses=0,cities=0;
    for (const auto& other:c.players) {
        if (other.defense>0 && (c.own.attack/p.defenseRatio<other.attack || other.cities>0) && other.hostile) {
            if (other.defense>=c.own.attack && other.attack>=c.own.defense && c.own.cities>0) defend=true;
            else attack=true;
        }
        if (other.defense>0 && other.human && other.peace &&
            plus(c.own.attack/p.humanThreatRatio,c.own.defense)<other.attack) defend=true;
        defenses=plus(defenses,other.defense);cities=plus(cities,other.cities);
        if (other.defense>0) presence|=other.peace ? 1 : 2;
    }
    const bool crowded=times(plus(c.own.defense,defenses),p.forceAreaWeight)>c.area ||
        plus(times(plus(c.own.cities,cities),p.citySiteWeight),p.siteReserve)>c.sites;
    int strategy=crowded && c.technology ? 5 : 0;
    if (attack) strategy=1;
    if (defend) strategy=2;
    if (!c.own.defense && !c.own.cities && presence!=1) strategy=1;
    return strategy;
}
std::optional<std::string> selectEconomicProduction(const Rules& rules,const ProductionContext& c,
                                                  const std::vector<std::string>& available,
                                                  const std::function<int(int)>& random,std::array<std::string,2>* advice) {
    const auto& p=rules.rivalSelection;
    const auto& extended=rules.extendedSelection;
    auto civilian=[&](const std::string& id){return extended.enabled && (id==extended.diplomat || id==extended.caravan);};
    auto aircraft=[&](const std::string& id){return extended.enabled && (id==extended.fighter || id==extended.bomber);};
    if (!p.enabled || available.empty()) return {};
    // This native early return precedes ordinary availability/score comparisons.
    if (!advice && !c.army && !c.advancedGovernment) return p.emergencyUnit;
    // Fail closed when a choice needs an unimplemented branch. Do not silently
    // remove a candidate that could beat the implemented land/economic choices.
    for (const auto& id:available) {
        const int type=rules.unit(id);
        if (type>=0) {
            const auto& u=rules.units[size_t(type)];const auto role=p.roles.find(id);
            if (role==p.roles.end() || (role->second==6 && !civilian(id)) || (u.domain==Domain::Air && !aircraft(id) && !(c.campaign && u.ability=="nuclear")) ||
                (u.domain==Domain::Sea && !rules.rivalStrategy.enabled)) return {};
        } else {
            const int b=rules.building(id);
            if (b<0 || (rules.buildings[size_t(b)].category=="spaceship" && (!c.campaign || rules.rivalShipLayout.empty()))) return {};
        }
    }
    const int strategy=c.strategy<0 ? p.strategy : c.strategy;
    const auto& naval=rules.rivalStrategy;
    const bool strategic=strategy==1 || strategy==2;
    const int urgency=!c.occupied ? 2 : c.population/p.defenderPopulation+int(strategic)>c.defenders ? 1 : 0;
    std::array<int64_t,2> bestAdvice={p.ceiling,p.ceiling};
    int64_t best=p.ceiling;std::optional<std::string> result;
    for (const auto& id:available) {
        int64_t score=0;const int type=rules.unit(id);
        if (type>=0 && !civilian(id)) {
            const auto& u=rules.units[size_t(type)];const int role=p.roles.at(id);
            if (naval.enabled && std::find(naval.excludedUnits.begin(),naval.excludedUnits.end(),id)!=naval.excludedUnits.end()) continue;
            if (id==p.emergencyUnit && c.advancedGovernment) continue;
            const int64_t queued=plus(1,count(c.queues,id));
            if (role==0 && c.food<=(c.advancedGovernment ? 2 : 1) &&
                (count(c.totalUnits,id)!=0 || queued>1)) continue;
            if (u.ability=="nuclear" && (count(c.totalUnits,id)>=rules.rivalCouncil.missileLimit ||
                count(c.totalQueues,id)>=rules.rivalCouncil.missileQueueLimit)) continue;
            if (id==extended.fighter && extended.enabled && (c.peaceWithHuman ||
                plus(count(c.totalUnits,id),count(c.totalQueues,id))>=c.humanBombers/extended.fighterRatio)) continue;
            if (u.domain!=Domain::Land) {
                if (c.continentDefense<(u.domain==Domain::Air ? extended.minimumDefense : naval.navalMinimumDefense)) continue;
                score=times(plus(times(count(c.totalQueues,id),p.queuedWeight),count(c.totalUnits,id)),c.continentDefense)/plus(c.army,1);
            } else score=plus(times(queued,p.queuedWeight),count(c.units,id));
            if (urgency) {if (role!=2) continue;score=2/urgency;}
            if (role!=0 && role!=2) {score=times(score,2);if (strategy!=role) score=times(score,2);}
            if (role==5) {
                if (strategy!=5) continue;
                score=times(score,naval.transportWeight)/naval.transportDivisor;
            }
            const int factor=role==0 ? (c.granary ? p.granarySettlerWeight : p.settlerWeight)-c.personality : p.unitWeight;
            if (u.cost>uint64_t(INT64_MAX)) throw std::runtime_error("Production price exceeds score range");
            score=times(times(score,factor),plus(int64_t(u.cost)/p.costUnit,p.costBias));
            const auto denominator=times(int64_t(u.attack)+u.defense,int64_t(u.movement)/p.movementUnit+p.movementBias);
            if (!denominator) continue;
            score/=denominator;
            if (role==3) score=times(score,strategic ? naval.strategicWarshipWeight : naval.warshipWeight);
            if (u.domain==Domain::Air) score=times(score,extended.airWeight);
            if (p.armyThreshold>=0 && c.army>p.armyThreshold) score=times(score,p.armyMultiplier);
            if (!c.campaign || !c.atWar || (!strategic && c.shields<=c.support)) score=times(score,p.peacefulMultiplier);
        } else {
            BuildingPreference preference;
            const auto it=p.buildings.find(id);if (it!=p.buildings.end()) preference=it->second;
            const auto& b=preference;score=b.base;
            int64_t value=0;
            if (civilian(id)) {
                score=extended.defaultScore;
                if (id==extended.caravan && c.tradeRoutes<extended.routeLimit)
                    score=std::max<int64_t>(extended.caravanMinimum,plus(plus(extended.caravanBase,-c.trade/extended.tradeDivisor),times(c.tradeRoutes,extended.routePenalty)));
                if (id==extended.diplomat && c.humanPresent && !c.peaceWithHuman && !count(c.totalQueues,id)) {
                    if (!random || c.missingKnowledgeGroups.size()!=extended.knowledgeGroups.size()) return {};
                    const int roll=random(int(extended.knowledgeGroups.size()));
                    if (roll<0 || size_t(roll)>=c.missingKnowledgeGroups.size()) throw std::runtime_error("Invalid production random result");
                    if (c.diplomatOpportunity && c.missingKnowledgeGroups[size_t(roll)])
                        score=std::clamp(plus(c.ownAdvances-c.humanAdvances,extended.diplomatOffset),int64_t(extended.diplomatMinimum),int64_t(extended.diplomatMaximum));
                }
            } else if (rules.buildings[size_t(rules.building(id))].category=="spaceship") {
                score=id=="ss_structural" && !c.humanShipLaunched ? (c.humanShipBuilt ? 2 : 4) : 99;
            } else {
            if (b.formula=="shields") value=c.shields;
            else if (b.formula=="trade") value=c.trade;
            else if (b.formula=="corruption") value=c.corruption;
            else if (b.formula=="population") value=c.population;
            if (b.formula=="granary") score=c.shields>=p.granaryShieldThreshold ? p.granaryHighScore : p.granaryLowScore;
            else if (b.formula=="aqueduct") {
                if (c.population>=plus(p.aqueductThreshold,-c.food/2)) score=plus(b.base,-plus(c.population,c.food/2));
                else score=99;
            } else score=plus(score,-times(value/b.divisor,b.multiplier));
            if (b.formula=="population" && c.palace) score=plus(score,-p.wallsCapitalBonus);
            if (c.disorder && b.disorder!=99) score=b.disorder;
            }
            score=times(score,b.strategic==int(strategic) ? p.economicWeight : p.otherWeight);
            score=times(score,p.personalityBase)/(p.personalityBase+c.personality);
            if (c.barracks) score=plus(score,score/p.barracksDivisor);
        }
        const size_t group=type<0 || civilian(id) ? 1 : 0;
        if (advice && score<bestAdvice[group]) {bestAdvice[group]=score;(*advice)[group]=id;}
        if (score<best) {best=score;result=id;}
    }
    return result;
}
}
