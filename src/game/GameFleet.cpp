#include "Game.h"
#include "NavalPatrol.h"
#include "scrp/WeightedPath.h"
#include <algorithm>
#include <stdexcept>
#include <unordered_set>

namespace firstdawn {
bool Game::rivalWarship(const Unit& ship) const {
    const auto& spec=rules_.units[size_t(ship.type)];
    if (!ship.owner || !rules_.rivalFleet.enabled || !rules_.rivalLand.enabled ||
        !rules_.generation.native || spec.domain!=Domain::Sea) return false;
    const auto role=rules_.rivalSelection.roles.find(spec.id);
    return role!=rules_.rivalSelection.roles.end() && role->second==3;
}

std::optional<LandMission> Game::navalEscortRequest(const Unit& ship,std::optional<int> landingPosture) const {
    const auto& fleet=rules_.rivalFleet;
    if (!fleet.enabled || !rules_.rivalMissions.enabled || !ship.voyage) return {};
    const auto& shore=*ship.voyage;
    int x=ship.x,y=ship.y,priority=fleet.landingPriority;
    if (landingPosture) {
        if (*landingPosture!=1) return {};
    } else {
        if (ship.moves>fleet.signalMoves) return {};
        int64_t sum=int64_t(x)+shore.x;
        // Classic DOS averages the stored columns even across the map seam.
        if (improvedRivalRoutes() && rules_.wrapX && std::abs(x-shore.x)>rules_.width/2) sum+=rules_.width;
        x=wrap(sum/2);y=int((int64_t(y)+shore.y)/2);priority=fleet.passagePriority;
    }
    const auto* ground=tile(x,y);
    if (!ground || rules_.terrains[size_t(ground->terrain)].land) return {};
    return LandMission{x,y,0,3,priority};
}

void Game::signalNavalEscort(const Unit& ship,const WorldSites& sites,bool landing) {
    if (!rules_.rivalFleet.enabled || !rules_.rivalMissions.enabled || !ship.voyage) return;
    std::optional<int> posture;
    if (landing) posture=regionalPosture(ship.owner,sites.region[size_t(ship.voyage->y)*rules_.width+ship.voyage->x],sites);
    if (const auto request=navalEscortRequest(ship,posture))
        insertLandMission(rules_.rivalMissions,rivalMissionRequests_[ship.owner],*request);
}

void Game::assignNavalStation(Unit& ship,std::vector<LandMission>& missions,uint64_t base,int region) {
    const bool docked=cityAt(ship.x,ship.y)!=nullptr;
    auto choices=missions;
    for (;;) {
        const int chosen=selectLandMission(rules_.rivalMissions,choices,base,rules_.width,rules_.wrapX,
            ship.x,ship.y,improvedRivalRoutes() ? -1 : region,3,ship.activity!=Activity::Active,docked);
        if (chosen<0) return;
        auto& task=missions[size_t(chosen)];
        const auto at=size_t(task.y)*rules_.width+task.x;
        if ((ship.x==task.x && ship.y==task.y) || !(rules_.coastalSight.enabled ? navalRoute(ship,false,at) : travelPath(ship,task.x,task.y,0)).empty()) {
            if (task.assigned==UINT64_MAX) throw std::overflow_error("Naval mission quota overflow");
            ++task.assigned;ship.navalStation=std::make_pair(task.x,task.y);ship.followingReport=task.sighting;
            if (!task.sighting) ship.patrolStation.reset();
            ship.activity=Activity::Active;
            return;
        }
        choices[size_t(chosen)].role=-1;
    }
}

int64_t Game::navalAttackValue(const Unit& ship,int x,int y,bool offshore) const {
    const auto& spec=rules_.units[size_t(ship.type)];
    const auto* ground=tile(x,y);
    if (!ground || !rules_.rivalAttack.enabled || !spec.attack || ship.moves<rules_.rivalAttack.minimumMoves) return 0;
    if (rules_.terrains[size_t(ground->terrain)].land && (spec.submarine || !offshore)) return 0;
    const auto* first=stackHeadAt(x,y);
    if (!first || first->owner==ship.owner || atPeace(ship.owner,first->owner) ||
        (rules_.coastalSight.enabled && !rules_.terrains[size_t(ground->terrain)].land && !first->seenBy.count(ship.owner)) ||
        (!cityAt(x,y) && rules_.units[size_t(first->type)].domain==Domain::Air && !spec.interceptsAir)) return 0;
    return rivalAttackBonus(ship,*strongestDefender(ship,x,y),0);
}

// Route to a sighted contact, a saved patrol station or unexplored water.
// A report keeps its coordinates when the sighted ship moves.
std::vector<size_t> Game::navalRoute(const Unit& ship,bool intercept,std::optional<size_t> station) const {
    const int width=rules_.width;
    auto cell=[width](int x,int y){return size_t(y)*width+x;};
    auto distance=[&](int x,int y,int tx,int ty){
        int dx=std::abs(x-tx);if (rules_.wrapX) dx=std::min(dx,width-dx);
        return std::max(dx,std::abs(y-ty));
    };
    const int64_t range=int64_t(rules_.rivalFleet.interceptionTurns)*unitMovement(ship)/3;
    const auto known=rivalExploration_.find(ship.owner);
    if (intercept && (!range || !rules_.rivalAttack.enabled)) return {};
    const auto start=cell(ship.x,ship.y),sink=tiles_.size();
    std::unordered_set<size_t> blocked,targets;
    for (const auto& other:units_) {
        if (other.owner==ship.owner || other.transport) continue;
        const int x=other.x,y=other.y;const auto at=cell(x,y);
        if (blocked.count(at)) continue;
        if (intercept && distance(ship.x,ship.y,x,y)>range) continue;
        if (!seesUnit(ship.owner,other)) continue;
        if (!station || at!=*station || atPeace(ship.owner,other.owner)) blocked.insert(at);
        if (!intercept || navalAttackValue(ship,x,y,true)<=0) continue;
        for (const auto& d:rules_.rivalOpening.directions) {
            const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
            const auto* ground=tile(nx,ny);
            if (ground && !rules_.terrains[size_t(ground->terrain)].land) targets.insert(cell(nx,ny));
        }
    }
    if (intercept && targets.empty()) return {};
    const uint64_t step=uint64_t(tiles_.size())+1;
    const bool landTarget=station && rules_.terrains[size_t(tiles_[*station].terrain)].land;
    const City* port=landTarget ? cityAt(int(*station%width),int(*station/width)) : nullptr;
    const bool enterPort=port && port->owner==ship.owner;
    auto remaining=[&](size_t at) {
        const int d=distance(int(at%width),int(at/width),int(*station%width),int(*station/width));
        return landTarget && !enterPort ? std::max(0,d-1) : d;
    };
    auto neighbors=[&](size_t at,const auto& emit) {
        const int x=int(at%width),y=int(at/width);
        const bool goal=station ? !remaining(at) : intercept ? targets.count(at)!=0 :
            known==rivalExploration_.end() || !known->second.count(at);
        if ((at!=start || landTarget) && goal) {
            emit(sink,0);return;
        }
        for (const auto& d:rules_.rivalOpening.directions) {
            const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
            const auto* ground=tile(nx,ny);if (!ground) continue;
            const auto next=cell(nx,ny);
            if (rules_.terrains[size_t(ground->terrain)].land && !(enterPort && next==*station)) continue;
            if (!blocked.count(next) && (!intercept || distance(ship.x,ship.y,nx,ny)<=range))
                emit(next,step+(d.first!=0 && d.second!=0));
        }
    };
    std::vector<size_t> path;
    auto estimate=[&](size_t at)->uint64_t {
        if (!station || at==sink) return 0;
        return step*uint64_t(remaining(at));
    };
    if (scrp::PathFinder::findWeighted(start,sink,neighbors,estimate,path)) path.pop_back();
    if (intercept && path.size()>uint64_t(range)) path.clear();
    return path;
}

void Game::advanceWarship(EntityId id,const WorldSites& sites) {
    std::vector<size_t> route;
    for (;;) {
        // Combat commits a game snapshot and can destroy the active ship or its opponent's entire stack.
        auto ship=std::find_if(units_.begin(),units_.end(),[id](const Unit& u){return u.id==id;});
        if (ship==units_.end() || !ship->moves || gameOver()) return;
        int direction=-1;int64_t best=0;
        const bool offshore=!rules_.terrains[size_t(tile(ship->x,ship->y)->terrain)].land;
        for (size_t i=0;i<rules_.rivalOpening.directions.size();++i) {
            const auto d=rules_.rivalOpening.directions[i];
            const auto value=navalAttackValue(*ship,wrap(int64_t(ship->x)+d.first),ship->y+d.second,offshore);
            if (value>best) {best=value;direction=int(i);}
        }
        if (direction>=0) route.clear();
        else {
            const auto position=std::make_pair(ship->x,ship->y);
            if (ship->navalStation==position || (!ship->navalStation && ship->patrolStation==position)) {
                if (ship->navalStation==position) {ship->navalStation.reset();ship->followingReport=false;}
                if (ship->patrolStation==position) ship->patrolStation.reset();
                ship->moves=0;return;
            }
            if (route.empty()) {
                if (ship->navalStation) {
                    const auto [x,y]=*ship->navalStation;
                    route=rules_.coastalSight.enabled ? navalRoute(*ship,false,size_t(y)*rules_.width+x) : travelPath(*ship,x,y,0);
                    if (route.empty()) {ship->navalStation.reset();ship->followingReport=false;}
                }
                if (route.empty() && improvedRivalRoutes()) route=navalRoute(*ship,true);
                if (route.empty() && ship->patrolStation) {
                    const auto [x,y]=*ship->patrolStation;
                    route=navalRoute(*ship,false,size_t(y)*rules_.width+x);
                    if (route.empty()) ship->patrolStation.reset();
                }
                if (route.empty() && rules_.navalPatrol.enabled &&
                    (cityAt(ship->x,ship->y) || !adjacentNavalContact(*this,*ship))) {
                    route=coastalRoute(*ship,sites,0,true);
                    if (!route.empty()) route.pop_back();
                    if (!route.empty()) ship->patrolStation=std::make_pair(int(route.back()%rules_.width),int(route.back()/rules_.width));
                }
                if (route.empty() && !rules_.navalPatrol.enabled) route=navalRoute(*ship,false);
                std::reverse(route.begin(),route.end());
            }
            if (!route.empty()) {
                direction=pathDirection(*ship,route.back());route.pop_back();
            } else if (rules_.navalPatrol.enabled) direction=localPatrolDirection(*ship);
            if (direction<0) return;
        }
        const auto d=rules_.rivalOpening.directions[size_t(direction)];std::string message;
        // A contact newly revealed along a planned route still passes the ordinary attack test.
        if (!best && strongestDefender(*ship,wrap(int64_t(ship->x)+d.first),ship->y+d.second)) return;
        const int x=ship->x,y=ship->y;
        if (!moveWithReplay(id,d.first,d.second,message)) return;
        if (rules_.navalPatrol.enabled) {
            auto* moved=editableUnit(id);
            if (moved && (moved->x!=x || moved->y!=y)) moved->patrolHeading=direction;
        }
    }
}
} // namespace firstdawn
