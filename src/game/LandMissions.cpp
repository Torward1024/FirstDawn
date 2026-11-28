#include "LandMissions.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t multiply(uint64_t a,uint64_t b) {
    if(b && a>uint64_t(INT64_MAX)/b) throw std::overflow_error("Land mission score overflow");
    return a*b;
}
}
int vacantCityPriority(const RivalMissionRules& rules,bool own,bool occupied) {
    return occupied ? 0 : (own ? rules.ownDefensePriority : rules.foreignDefensePriority);
}
int assaultPriority(const RivalMissionRules& p,uint64_t turn,int difficulty,uint64_t slot,bool human,bool known,bool peace,bool walls) {
    if(difficulty<0 || !p.cityPeriod) throw std::invalid_argument("Invalid assault scheduling input");
    if(peace || (human && !known && (!difficulty || turn<=uint64_t(p.hiddenTurns)/uint64_t(difficulty))) ||
       (slot%uint64_t(p.cityPeriod)+turn%uint64_t(p.cityPeriod))%uint64_t(p.cityPeriod)==0) return 0;
    return walls ? p.walledPriority : p.assaultPriority;
}
void insertLandMission(const RivalMissionRules& p,std::vector<LandMission>& missions,LandMission task) {
    if(task.priority<=0) throw std::invalid_argument("Invalid land mission priority");
    for(const auto& old:missions) if(old.x==task.x && old.y==task.y && old.role==task.role && old.priority<=task.priority) return;
    const auto place=std::find_if(missions.begin(),missions.end(),[&](const LandMission& old){return old.priority<task.priority;});
    missions.insert(place,task);
    if(p.taskLimit && missions.size()>size_t(p.taskLimit)) missions.resize(size_t(p.taskLimit));
}
uint64_t missionAssignmentBase(const RivalMissionRules& p,uint64_t units) {
    if(p.unitDivisor<1 || p.minimumBase<1 || p.maximumBase<p.minimumBase) throw std::invalid_argument("Invalid mission assignment base");
    return std::clamp(units/uint64_t(p.unitDivisor),uint64_t(p.minimumBase),uint64_t(p.maximumBase));
}
int selectLandMission(const RivalMissionRules& p,const std::vector<LandMission>& missions,uint64_t base,
                      int width,bool wrapX,int x,int y,int region,int role,bool sleeping,bool city,int bomberRange,uint64_t turn) {
    if(!base || width<1) throw std::invalid_argument("Invalid land mission assignment");
    uint64_t best=uint64_t(p.scoreLimit);int chosen=-1;
    for(size_t i=0;i<missions.size();++i) {
        const auto& task=missions[i];
        if (bomberRange) {
            if ((task.role!=role && task.role!=3) || !(task.priority&1) || !((i+(turn>>1))&1)) continue;
        } else if (task.role!=role || (region>=0 && task.region!=region)) continue;
        if(task.priority<=0 || !task.assigned) throw std::invalid_argument("Invalid land mission quota");
        int64_t dx=std::abs(int64_t(x)-task.x);if(wrapX) dx=std::min(dx,int64_t(width)-dx);
        const auto dy=std::abs(int64_t(y)-task.y);
        const uint64_t distance=uint64_t(std::max(dx,dy)+std::min(dx,dy)/2);
        const uint64_t weight=bomberRange ? (distance<=uint64_t(bomberRange) ? 2u : 4u) : task.assigned;
        const uint64_t score=multiply(distance,weight)/(uint64_t(task.priority)+1);
        if(sleeping && (city || task.priority<2 || (multiply(uint64_t(task.priority),base)<score && task.assigned!=base))) continue;
        if(score>=best || score/base>multiply(uint64_t(p.distanceFactor),uint64_t(task.priority))) continue;
        best=score;chosen=int(i);
    }
    return chosen;
}
int64_t landRouteScore(const RivalMissionRules& p,const LandNavigationRules& nav,int64_t dx,int64_t dy,
                       int movement,bool road,bool singleMove,int direction,int heading) {
    if(dx<INT32_MIN || dx>INT32_MAX || dy<INT32_MIN || dy>INT32_MAX || movement<1 || direction<0 || direction>7 || heading<-1 || heading>7)
        throw std::invalid_argument("Invalid land route score input");
    const uint64_t ax=uint64_t(std::abs(dx)),ay=uint64_t(std::abs(dy));
    uint64_t score=multiply(uint64_t(p.routeDistanceWeight),ax+ay+std::max(ax,ay))+ax+ay+
        (road ? uint64_t(nav.roadCost) : singleMove ? uint64_t(nav.stepCost) : multiply(uint64_t(nav.stepCost),uint64_t(movement)));
    if(heading>=0) {const int angle=std::min(std::abs(heading-direction),8-std::abs(heading-direction));score+=multiply(uint64_t(p.routeTurnWeight),uint64_t(angle*angle));}
    if(score>uint64_t(INT64_MAX)) throw std::overflow_error("Land route score overflow");
    return int64_t(score);
}
}
