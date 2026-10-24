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
std::optional<std::string> selectEconomicProduction(const Rules& rules,const ProductionContext& c,
                                                  const std::vector<std::string>& available) {
    const auto& p=rules.rivalSelection;
    if (!p.enabled || available.empty()) return {};
    // This native early return precedes ordinary availability/score comparisons.
    if (!c.army && !c.advancedGovernment) return p.emergencyUnit;
    // Fail closed when a choice needs an unimplemented branch. Do not silently
    // remove a candidate that could beat the implemented land/economic choices.
    for (const auto& id:available) {
        const int type=rules.unit(id);
        if (type>=0) {
            const auto& u=rules.units[size_t(type)];const auto role=p.roles.find(id);
            if (role==p.roles.end() || role->second>2 || u.domain!=Domain::Land) return {};
        } else {
            const int b=rules.building(id);
            if (b<0 || rules.buildings[size_t(b)].category=="spaceship") return {};
        }
    }
    const bool strategic=p.strategy==1 || p.strategy==2;
    const int urgency=!c.occupied ? 2 : c.population/p.defenderPopulation+int(strategic)>c.defenders ? 1 : 0;
    int64_t best=p.ceiling;std::optional<std::string> result;
    for (const auto& id:available) {
        int64_t score=0;const int type=rules.unit(id);
        if (type>=0) {
            const auto& u=rules.units[size_t(type)];const int role=p.roles.at(id);
            if (id==p.emergencyUnit && c.advancedGovernment) continue;
            const int64_t queued=plus(1,count(c.queues,id));
            if (role==0 && c.food<=(c.advancedGovernment ? 2 : 1) &&
                (count(c.totalUnits,id)>0 || queued>1)) continue;
            score=plus(times(queued,p.queuedWeight),count(c.units,id));
            if (urgency) {if (role!=2) continue;score=2/urgency;}
            if (role!=0 && role!=2) {score=times(score,2);if (p.strategy!=role) score=times(score,2);}
            const int factor=role==0 ? (c.granary ? p.granarySettlerWeight : p.settlerWeight)-c.personality : p.unitWeight;
            if (u.cost>uint64_t(INT64_MAX)) throw std::runtime_error("Production price exceeds score range");
            score=times(times(score,factor),plus(int64_t(u.cost)/p.costUnit,p.costBias));
            const auto denominator=times(int64_t(u.attack)+u.defense,int64_t(u.movement)/p.movementUnit+p.movementBias);
            if (!denominator) continue;
            score/=denominator;
            if (p.armyThreshold>=0 && c.army>p.armyThreshold) score=times(score,p.armyMultiplier);
            // The integrated slice has no diplomacy phase yet. This is the
            // native no-war branch, not a replacement for future war strategy.
            score=times(score,p.peacefulMultiplier);
        } else {
            BuildingPreference preference;
            const auto it=p.buildings.find(id);if (it!=p.buildings.end()) preference=it->second;
            const auto& b=preference;score=b.base;
            int64_t value=0;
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
            score=times(score,b.strategic==int(strategic) ? p.economicWeight : p.otherWeight);
            score=times(score,p.personalityBase)/(p.personalityBase+c.personality);
            if (c.barracks) score=plus(score,score/p.barracksDivisor);
        }
        if (score<best) {best=score;result=id;}
    }
    return result;
}
}
