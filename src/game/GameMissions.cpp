#include "Game.h"
#include "LandAI.h"
#include "LandMissions.h"
#include "LandNavigation.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
int localDefensePriority(const Rules& rules,const Unit& u,const std::vector<Unit>& units,const Tile& ground,const City* city) {
    const auto& p=rules.rivalMissions;
    if (!p.enabled || !rules.terrains[size_t(ground.terrain)].land) return 0;
    const auto& spec=rules.units[size_t(u.type)];
    int priority=p.escortPriority,distance=p.escortDistance;
    if (!spec.foundCity) {
        const auto role=rules.rivalSelection.roles.find(spec.id);
        if (!city || city->owner!=u.owner || role==rules.rivalSelection.roles.end() || role->second!=1) return 0;
        priority=p.loneCityPriority;distance=1;
    }
    if (!priority) return 0;
    for (const auto& other:units)
        if (other.id!=u.id && other.owner==u.owner && civilWarDistance(rules,u.x,u.y,other.x,other.y)<uint64_t(distance)) return 0;
    return priority;
}
void Game::requestDefense(int owner,int x,int y,int priority,EntityId city) {
    const auto& policy=rules_.rivalMissions;
    if (policy.enabled && priority>0)
        insertLandMission(policy,rivalMissionRequests_[owner],{x,y,0,2,priority,0,city});
}
void Game::recordSettlementSite(int owner,int x,int y) {
    const auto& policy=rules_.rivalMissions;
    auto& sites=settlementSites_[owner];
    auto active=[](const SettlementSite& site){return site.state==SettlementSite::Active;};
    if (std::any_of(sites.begin(),sites.end(),[&](const auto& site){return active(site) && site.x==x && site.y==y;})) return;
    const size_t index=std::find_if_not(sites.begin(),sites.end(),active)-sites.begin();
    const auto limit=size_t(policy.settlementSiteLimit);
    if (limit && index==limit) return;
    if (!limit || sites.size()<limit) sites.emplace_back();
    // A cleared entry still has weight. A never-used slot leaves its destination untouched.
    for (size_t to=sites.size()-1;to>index;--to)
        if (sites[to-1].state!=SettlementSite::Unused) sites[to]=sites[to-1];
    sites[index]={SettlementSite::Active,x,y};
}
void Game::clearSettlementSites(int owner,int x,int y,int radius) {
    const auto group=settlementSites_.find(owner);
    if (group==settlementSites_.end()) return;
    auto& sites=group->second;
    for (auto& site:sites) if (site.state==SettlementSite::Active && civilWarDistance(rules_,x,y,site.x,site.y)<=uint64_t(radius))
        site={SettlementSite::Cleared};
}
void Game::forgetGarrisonRequest(const City& city) {
    auto group=rivalMissionRequests_.find(city.owner);
    if (group==rivalMissionRequests_.end()) return;
    auto& requests=group->second;
    requests.erase(std::remove_if(requests.begin(),requests.end(),[&](const LandMission& task){return task.city==city.id;}),requests.end());
    if (requests.empty()) rivalMissionRequests_.erase(group);
}
bool Game::validLandDestination(const Unit& u) const {
    const auto* town=cityAt(u.landTargetX,u.landTargetY);
    if (u.portTarget) return town && town->owner==u.owner && std::any_of(units_.begin(),units_.end(),[&](const Unit& ship){
        return ship.owner==u.owner && ship.voyage && ship.voyage->stage==VoyageStage::Pickup &&
               ship.voyage->x==town->x && ship.voyage->y==town->y;
    });
    if (u.landFieldTarget) {
        const auto* ground=tile(u.landTargetX,u.landTargetY);
        if (!ground || !rules_.terrains[size_t(ground->terrain)].land) return false;
        if (rules_.units[size_t(u.type)].foundCity) return !town;
        if (u.landTargetOwner==u.owner) return !town || town->owner==u.owner;
        if (town && (town->owner==u.owner || !atPeace(u.owner,town->owner))) return true;
        const auto* target=stackHeadAt(u.landTargetX,u.landTargetY);
        return target && target->owner!=u.owner && !atPeace(u.owner,target->owner);
    }
    if (!town || (u.landTargetOwner>=0 && u.landTargetOwner!=town->owner)) return false;
    if (town->owner==u.owner) return u.landTargetOwner==u.owner;
    return rules_.rivalAttack.enabled && rules_.rivalOccupation.enabled && !atPeace(u.owner,town->owner);
}
void Game::assignRivalMissions(int owner,std::optional<WorldSites>& cache) {
    const auto& p=rules_.rivalMissions;
    for(auto& u:units_) if((owner<0 || u.owner==owner) && u.landTargetX>=0 && (!p.enabled || !validLandDestination(u))) u.clearLandDestination();
    if(!p.enabled) {
        if (owner<0) rivalMissionRequests_.clear();
        else rivalMissionRequests_.erase(owner);
        return;
    }
    std::vector<const City*> towns;
    for(const auto& c:cities_) towns.push_back(&c);
    std::sort(towns.begin(),towns.end(),[](const City* a,const City* b){return a->planningSlot<b->planningSlot;});
    const bool foreignMissions=rules_.rivalAttack.enabled && rules_.rivalOccupation.enabled;
    auto cell=[&](int x,int y){return size_t(y)*rules_.width+x;};
    std::set<size_t> occupied;
    for (const auto& u:units_) occupied.insert(cell(u.x,u.y));
    for(const auto& player:participants_) if(player.owner && (owner<0 || player.owner==owner)) {
        const auto carried=rivalMissionRequests_.find(player.owner);
        const bool hasCity=std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==player.owner;});
        if(!hasCity && carried==rivalMissionRequests_.end()) continue;
        const auto& sites=turnSites(cache);
        auto region=[&](int x,int y){return int(sites.region[size_t(y)*rules_.width+x]);};
        std::vector<LandMission> missions;
        if (carried!=rivalMissionRequests_.end()) for (auto task:carried->second) {
            const auto* town=cityAt(task.x,task.y);
            const bool land=rules_.terrains[size_t(tile(task.x,task.y)->terrain)].land;
            if ((town && town->owner!=player.owner && !(task.sighting && task.role==1 && !atPeace(town->owner,player.owner))) ||
                land!=(task.role!=3)) continue;
            task.region=region(task.x,task.y);
            insertLandMission(p,missions,task);
        }
        for (auto& ship:units_) {
            if (ship.owner!=player.owner || !ship.voyage || !ship.voyage->requestPosture) continue;
            auto& signal=*ship.voyage;
            const auto* port=cityAt(signal.x,signal.y);
            if (port && port->owner==player.owner) {
                const int priority=*signal.requestPosture==5 ? rules_.rivalTransport.expeditionPriority : rules_.rivalTransport.priority;
                for (int role:{0,2,1}) if (role!=*signal.requestPosture)
                    insertLandMission(p,missions,{port->x,port->y,region(port->x,port->y),role,priority,0,port->id,true});
            }
            signal.requestPosture.reset();
        }
        std::set<size_t> forbidden;
        for(const auto* city:towns) {
            const bool own=city->owner==player.owner;
            const bool peace=!own && atPeace(player.owner,city->owner);
            if (!own && (!foreignMissions || peace)) forbidden.insert(cell(city->x,city->y));
            const auto explored=rivalExploration_.find(player.owner);
            const bool known=explored!=rivalExploration_.end() && explored->second.count(size_t(city->y)*rules_.width+city->x);
            const auto priority=own || !foreignMissions ? 0 : assaultPriority(p,turn_,difficulty_,city->planningSlot,!city->owner,known,peace,city->walls);
            if(priority) insertLandMission(p,missions,{city->x,city->y,region(city->x,city->y),1,priority,0});
            const int defense=vacantCityPriority(p,own,occupied.count(cell(city->x,city->y))!=0);
            if(defense) insertLandMission(p,missions,{city->x,city->y,region(city->x,city->y),2,defense,0,city->id});
        }
        // Empty foreign cities enter the native task table even during peace.
        // Apply movement permissions after insertion so the planning limit still counts them.
        missions.erase(std::remove_if(missions.begin(),missions.end(),[&](const LandMission& task){
            return forbidden.count(cell(task.x,task.y))!=0;
        }),missions.end());
        uint64_t count=0;for(const auto& u:units_) if(u.owner==player.owner && !rules_.units[size_t(u.type)].foundCity && rules_.units[size_t(u.type)].ability!="nuclear") ++count;
        const auto base=missionAssignmentBase(p,count);for(auto& task:missions) task.assigned=base;
        const bool settlerMission=std::any_of(missions.begin(),missions.end(),[](const LandMission& task){return task.role==0;});
        const bool navalMission=std::any_of(missions.begin(),missions.end(),[](const LandMission& task){return task.role==3;});
        std::vector<Unit*> army;for(auto& u:units_) if(u.owner==player.owner && !u.cityReserve) army.push_back(&u);
        std::sort(army.begin(),army.end(),[](const Unit* a,const Unit* b){return a->rosterSlot<b->rosterSlot;});
        for(auto* unit:army) {
            auto& u=*unit;
            if (navalMission && rivalWarship(u)) {assignNavalStation(u,missions,base,region(u.x,u.y));continue;}
            if (!hasCity) continue;
            const auto& spec=rules_.units[size_t(u.type)];const auto role=rules_.rivalSelection.roles.find(spec.id);
            if (campaignCouncil() && spec.domain==Domain::Air && spec.attackExhaustsMovement && !u.transport &&
                !u.returningToBase && !u.goTo && role!=rules_.rivalSelection.roles.end()) {
                const int chosen=selectLandMission(p,missions,base,rules_.width,rules_.wrapX,u.x,u.y,-1,role->second,
                    u.activity!=Activity::Active,cityAt(u.x,u.y)!=nullptr,std::max(1,spec.movement/rules_.rivalSelection.movementUnit),turn_);
                if (chosen>=0) {
                    auto& task=missions[size_t(chosen)];
                    if (task.x!=u.x || task.y!=u.y) {
                        u.goTo=std::make_pair(task.x,task.y);u.activity=Activity::Active;++task.assigned;
                    }
                }
                continue;
            }
            if(u.transport || spec.domain!=Domain::Land || role==rules_.rivalSelection.roles.end() || role->second<0 || role->second>2 ||
               (role->second==0 && (!settlerMission || !spec.foundCity || !rules_.rivalOpening.enabled || !rules_.rivalExpansion.enabled)) ||
               u.activity==Activity::Working || !rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) continue;
            const bool threatened=std::any_of(units_.begin(),units_.end(),[&](const Unit& other){
                if(other.owner==u.owner || !rules_.terrains[size_t(tile(other.x,other.y)->terrain)].land) return false;
                int dx=std::abs(other.x-u.x);if(rules_.wrapX)dx=std::min(dx,rules_.width-dx);
                return dx<=1 && std::abs(other.y-u.y)<=1;
            });
            if(threatened) continue;
            const int chosen=selectLandMission(p,missions,base,rules_.width,rules_.wrapX,u.x,u.y,region(u.x,u.y),role->second,u.activity!=Activity::Active,cityAt(u.x,u.y)!=nullptr);
            if(chosen<0) continue;
            auto& task=missions[size_t(chosen)];if(task.assigned==UINT64_MAX) throw std::overflow_error("Land mission quota overflow");
            ++task.assigned;u.landTargetX=task.x;u.landTargetY=task.y;u.activity=Activity::Active;u.portTarget=task.embark;
            u.landFieldTarget=(task.role==0 && !task.embark) || (task.role==2 && !task.city) || (task.role==1 && task.sighting);
            u.landTargetOwner=-1;
            if (task.role==2) u.landTargetOwner=u.landFieldTarget ? u.owner : cityAt(task.x,task.y)->owner;
            if (task.embark) u.landTargetOwner=u.owner;
        }
    }
    if (owner<0) rivalMissionRequests_.clear();
    else rivalMissionRequests_.erase(owner);
    // DOS seeds the next assignment after this one, before scouts move.
    // A site first reported during movement cannot enter the current assignment.
    for (const auto& [who,sites]:settlementSites_) {
        if (owner>=0 && owner!=who) continue;
        for (const auto& site:sites) if (site.state==SettlementSite::Active) {
            insertLandMission(p,rivalMissionRequests_[who],{site.x,site.y,0,0,p.settlementSitePriority});
        }
    }
}
bool Game::rivalRouteStep(const Unit& u,int direction,int posture,bool checkControl) const {
    const auto d=rules_.rivalOpening.directions[size_t(direction)];const int nx=wrap(int64_t(u.x)+d.first),ny=u.y+d.second;
    const auto* ground=tile(nx,ny);if(!ground || !rules_.terrains[size_t(ground->terrain)].land) return false;
    const auto* town=cityAt(nx,ny);if(town && town->owner!=u.owner && (!rules_.rivalOccupation.enabled || atPeace(u.owner,town->owner))) return false;
    if(const auto* enemy=strongestDefender(u,nx,ny)) {
        if(!rules_.rivalAttack.enabled || u.moves<rules_.rivalAttack.minimumMoves || !rules_.units[size_t(u.type)].attack || atPeace(u.owner,enemy->owner)) return false;
        const auto first=std::find_if(units_.begin(),units_.end(),[&](const Unit& v){return v.owner!=u.owner && v.x==nx && v.y==ny;});
        if(!town && first!=units_.end() && rules_.units[size_t(first->type)].domain==Domain::Air) return false;
        return rivalAttackBonus(u,*enemy,posture)>0;
    }
    return !checkControl || !controlBlocks(u,nx,ny);
}
int Game::rivalRouteDirection(Unit& u,int posture,bool freeRail,std::vector<size_t>& path) {
    if (improvedRivalRoutes()) {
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
    return classicRouteDirection(u,u.landTargetX,u.landTargetY,posture);
}
int Game::classicRouteDirection(Unit& u,int gx,int gy,int posture) {
    int64_t dx=int64_t(gx)-u.x;const int64_t dy=int64_t(gy)-u.y;
    auto allowed=[&](int dir,bool checkControl=true) {
        if (u.owner) return rivalRouteStep(u,dir,posture,checkControl);
        const auto d=rules_.rivalOpening.directions.at(size_t(dir));
        const int x=wrap(int64_t(u.x)+d.first),y=u.y+d.second;
        const auto* cell=tile(x,y);
        if (!cell) return false;
        if (!cell->explored) return true;
        const auto* city=cityAt(x,y);
        const auto* stack=stackHeadAt(x,y);
        return rules_.terrains[cell->terrain].land && (!city || !city->owner) &&
            (!stack || !stack->owner || !seesUnit(0,*stack));
    };
    if(rules_.wrapX && std::abs(dx)>rules_.width/2) dx+=dx<0 ? rules_.width : -rules_.width;
    const auto& nav=rules_.rivalLand.navigation;
    const LandRouteGrid grid{nav,rules_.rivalOpening.directions,rules_.width,rules_.height,rules_.wrapX,[&](int x,int y) {
        const auto& t=*tile(x,y);
        if (!u.owner && !t.explored) {LandRouteCell unknown;unknown.valid=unknown.land=true;unknown.movement=1;return unknown;}
        const auto& terrain=rules_.terrains[size_t(t.terrain)];
        LandRouteCell c;c.valid=true;c.land=terrain.land;c.movement=terrain.movement;
        c.city=cityAt(x,y)!=nullptr;c.road=t.road;
        c.stackCount=std::count_if(units_.begin(),units_.end(),[&](const Unit& v){return v.owner==u.owner && v.x==x && v.y==y;});
        return c;
    }};
    const RoutePoint start{u.x,u.y},goal{gx,gy};
    auto local=[&](RoutePoint target) {
        return localLandRoute(grid,start,target,rules_.units[size_t(u.type)].movement<=3,landRouteField_).direction;
    };
    const bool near=std::abs(dx)<nav.radius && std::abs(dy)<nav.radius;
    if (near) {
        const int step=local(goal);
        if(step>=0) return allowed(step,false) ? step : -1;
    }
    std::shared_ptr<const LandSectors> playerSectors;
    auto& sectors=u.owner ? landSectors_ : playerSectors;
    if (!sectors) {
        auto terrain=grid;
        terrain.cell=[&](int x,int y) {
            LandRouteCell c;c.valid=true;const auto& t=*tile(x,y);c.land=(!u.owner && !t.explored) || rules_.terrains[size_t(t.terrain)].land;return c;
        };
        sectors=std::make_shared<LandSectors>(terrain);
    }
    const auto via=sectors->waypoint(grid,start,goal,landRouteField_);
    if (via || !near) {
        const int step=local(via.value_or(goal));
        if(step>=0) return allowed(step,false) ? step : -1;
    }
    int chosen=-1;int64_t best=rules_.rivalMissions.scoreLimit;
    for(size_t i=0;i<rules_.rivalOpening.directions.size();++i) {
        const auto d=rules_.rivalOpening.directions[i];const int nx=wrap(int64_t(u.x)+d.first),ny=u.y+d.second;
        if(!allowed(int(i)) || strongestDefender(u,nx,ny)) continue;
        const auto* town=cityAt(nx,ny);if(town && town->owner!=u.owner) continue;
        const auto* to=tile(nx,ny);
        const auto score=landRouteScore(rules_.rivalMissions,nav,dx-d.first,dy-d.second,rules_.terrains[size_t(to->terrain)].movement,
            tile(u.x,u.y)->road && to->road,rules_.units[size_t(u.type)].movement<=3,int(i),u.landHeading);
        if(score<best){best=score;chosen=int(i);}
    }
    // Preserve the original one-based heading test, including its direction8 case.
    if(chosen<0 || (u.landHeading>=0 && ((u.landHeading+1)^4)==chosen+1)) {
        u.landHeading=-1;return -2;
    }
    u.landHeading=chosen;
    return chosen;
}
}
