#include "Game.h"
#include "LandAI.h"
#include "LandMissions.h"
#include "LandNavigation.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
void Game::assignRivalMissions(const WorldSites& sites) {
    const auto& p=rules_.rivalMissions;
    auto valid=[&](const Unit& u){const auto* town=cityAt(u.landTargetX,u.landTargetY);return town && town->owner!=u.owner && !atPeace(u.owner,town->owner);};
    for(auto& u:units_) if(u.landTargetX>=0 && (!p.enabled || !valid(u))) u.landTargetX=u.landTargetY=-1;
    if(!p.enabled || !rules_.rivalAttack.enabled || !rules_.rivalOccupation.enabled) return;
    std::vector<const City*> towns;for(const auto& c:cities_) towns.push_back(&c);
    std::sort(towns.begin(),towns.end(),[](const City* a,const City* b){return a->planningSlot<b->planningSlot;});
    auto region=[&](int x,int y){return int(sites.region[size_t(y)*rules_.width+x]);};
    for(const auto& player:participants_) if(player.owner) {
        if(std::none_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==player.owner;})) continue;
        std::vector<LandMission> missions;
        for(const auto* city:towns) {
            const auto explored=rivalExploration_.find(player.owner);
            const bool known=explored!=rivalExploration_.end() && explored->second.count(size_t(city->y)*rules_.width+city->x);
            const auto priority=city->owner==player.owner ? 0 : assaultPriority(p,turn_,difficulty_,city->planningSlot,!city->owner,known,atPeace(player.owner,city->owner),city->walls);
            if(priority) insertLandMission(p,missions,{city->x,city->y,region(city->x,city->y),1,priority,0});
            if(std::none_of(units_.begin(),units_.end(),[&](const Unit& u){return u.x==city->x && u.y==city->y;}))
                insertLandMission(p,missions,{city->x,city->y,region(city->x,city->y),2,city->owner==player.owner ? p.ownDefensePriority : p.foreignDefensePriority,0});
        }
        uint64_t count=0;for(const auto& u:units_) if(u.owner==player.owner && !rules_.units[size_t(u.type)].foundCity && rules_.units[size_t(u.type)].ability!="nuclear") ++count;
        const auto base=missionAssignmentBase(p,count);for(auto& task:missions) task.assigned=base;
        std::vector<EntityId> ids;for(const auto& u:units_) if(u.owner==player.owner) ids.push_back(u.id);std::sort(ids.begin(),ids.end());
        for(const auto id:ids) {
            auto& u=*std::find_if(units_.begin(),units_.end(),[&](const Unit& v){return v.id==id;});
            const auto& spec=rules_.units[size_t(u.type)];const auto role=rules_.rivalSelection.roles.find(spec.id);
            if(u.transport || spec.domain!=Domain::Land || role==rules_.rivalSelection.roles.end() || role->second!=1 ||
               (u.activity!=Activity::Active && u.activity!=Activity::Fortified) || !rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) continue;
            const bool threatened=std::any_of(units_.begin(),units_.end(),[&](const Unit& other){
                if(other.owner==u.owner || !rules_.terrains[size_t(tile(other.x,other.y)->terrain)].land) return false;
                int dx=std::abs(other.x-u.x);if(rules_.wrapX)dx=std::min(dx,rules_.width-dx);
                return dx<=1 && std::abs(other.y-u.y)<=1;
            });
            if(threatened) continue;
            const int chosen=selectLandMission(p,missions,base,rules_.width,rules_.wrapX,u.x,u.y,region(u.x,u.y),1,u.activity!=Activity::Active,cityAt(u.x,u.y)!=nullptr);
            if(chosen<0) continue;
            auto& task=missions[size_t(chosen)];if(task.assigned==UINT64_MAX) throw std::overflow_error("Land mission quota overflow");
            ++task.assigned;u.landTargetX=task.x;u.landTargetY=task.y;u.activity=Activity::Active;
        }
    }
}
bool Game::rivalRouteStep(const Unit& u,int direction,int posture) const {
    const auto d=rules_.rivalOpening.directions[size_t(direction)];const int nx=wrap(int64_t(u.x)+d.first),ny=u.y+d.second;
    const auto* ground=tile(nx,ny);if(!ground || !rules_.terrains[size_t(ground->terrain)].land) return false;
    const auto* town=cityAt(nx,ny);if(town && town->owner!=u.owner && (!rules_.rivalOccupation.enabled || atPeace(u.owner,town->owner))) return false;
    if(const auto* enemy=strongestDefender(u,nx,ny)) {
        if(!rules_.rivalAttack.enabled || u.moves<rules_.rivalAttack.minimumMoves || !rules_.units[size_t(u.type)].attack || atPeace(u.owner,enemy->owner)) return false;
        const auto first=std::find_if(units_.begin(),units_.end(),[&](const Unit& v){return v.owner!=u.owner && v.x==nx && v.y==ny;});
        if(!town && first!=units_.end() && rules_.units[size_t(first->type)].domain==Domain::Air) return false;
        return rivalAttackBonus(u,*enemy,posture)>0;
    }
    auto controlled=[&](int x,int y) {
        if(cityAt(x,y)) return false;
        return std::any_of(units_.begin(),units_.end(),[&](const Unit& v){
            if(v.owner==u.owner || !rules_.terrains[size_t(tile(v.x,v.y)->terrain)].land) return false;
            int dx=std::abs(v.x-x);if(rules_.wrapX)dx=std::min(dx,rules_.width-dx);
            return dx<=1 && std::abs(v.y-y)<=1;
        });
    };
    return !controlled(u.x,u.y) || !controlled(nx,ny);
}
int Game::rivalRouteDirection(const Unit& u,int posture,bool freeRail,std::vector<size_t>& path) const {
    if (rules_.improvedRivalRoutes) {
        const auto here=size_t(u.y)*rules_.width+u.x;
        if (!path.empty() && path.back()==here) path.pop_back();
        if (!path.empty()) {
            const int direction=pathDirection(u,path.back());
            if (direction>=0 && rivalRouteStep(u,direction,posture)) return direction;
        }
        path=travelPath(u,u.landTargetX,u.landTargetY,posture,freeRail);
        std::reverse(path.begin(),path.end());
        return path.empty() ? -1 : pathDirection(u,path.back());
    }
    int64_t dx=int64_t(u.landTargetX)-u.x;const int64_t dy=int64_t(u.landTargetY)-u.y;
    if(rules_.wrapX && std::abs(dx)>rules_.width/2) dx+=dx<0 ? rules_.width : -rules_.width;
    const auto& nav=rules_.rivalLand.navigation;
    if(std::abs(dx)<nav.radius && std::abs(dy)<nav.radius) {
        const int step=localLandRoute(nav,rules_.rivalOpening.directions,rules_.width,rules_.height,rules_.wrapX,u.x,u.y,u.landTargetX,u.landTargetY,
            rules_.units[size_t(u.type)].movement<=3,[&](int x,int y){
                LandRouteCell c;const auto* t=tile(x,y);if(!t)return c;c.valid=true;c.land=rules_.terrains[size_t(t->terrain)].land;
                c.city=cityAt(x,y)!=nullptr;c.road=t->road;c.movement=rules_.terrains[size_t(t->terrain)].movement;
                c.stackCount=std::count_if(units_.begin(),units_.end(),[&](const Unit& v){return v.owner==u.owner && v.x==x && v.y==y;});return c;
            });
        if(step>=0) return rivalRouteStep(u,step,posture) ? step : -1;
    }
    int chosen=-1;int64_t best=rules_.rivalMissions.scoreLimit;
    for(size_t i=0;i<rules_.rivalOpening.directions.size();++i) {
        const auto d=rules_.rivalOpening.directions[i];const int nx=wrap(int64_t(u.x)+d.first),ny=u.y+d.second;
        if(!rivalRouteStep(u,int(i),posture) || strongestDefender(u,nx,ny)) continue;
        const auto* town=cityAt(nx,ny);if(town && town->owner!=u.owner) continue;
        const auto* to=tile(nx,ny);
        const auto score=landRouteScore(rules_.rivalMissions,nav,dx-d.first,dy-d.second,rules_.terrains[size_t(to->terrain)].movement,
            tile(u.x,u.y)->road && to->road,rules_.units[size_t(u.type)].movement<=3,int(i),u.landHeading);
        if(score<best){best=score;chosen=int(i);}
    }
    // Preserve the original one-based heading test, including its direction8 case.
    if(chosen<0 || (u.landHeading>=0 && ((u.landHeading+1)^4)==chosen+1)) return -2;
    return chosen;
}
}
