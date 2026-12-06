#include "Game.h"
#include "NavalPatrol.h"
#include "scrp/WeightedPath.h"
#include <algorithm>
#include <tuple>
#include <unordered_set>

namespace firstdawn {
bool Game::rivalTransport(const Unit& unit) const {
    const auto& spec=rules_.units[size_t(unit.type)];
    if (!unit.owner || !rules_.rivalTransport.enabled || !rules_.rivalLand.enabled ||
        !rules_.generation.native || spec.domain!=Domain::Sea || !spec.capacity) return false;
    const auto role=rules_.rivalSelection.roles.find(spec.id);
    return role!=rules_.rivalSelection.roles.end() && role->second==5;
}

int Game::transportRole(const Unit& unit) const {
    const auto& spec=rules_.units[size_t(unit.type)];
    const auto role=rules_.rivalSelection.roles.find(spec.id);
    if (spec.domain!=Domain::Land || role==rules_.rivalSelection.roles.end() || role->second<0 || role->second>2) return -1;
    return role->second;
}

std::vector<size_t> Game::choosePickupPort(Unit& ship,const WorldSites& sites) {
    ship.voyage.reset();
    const auto& policy=rules_.rivalTransport;
    auto regionAt=[&](int x,int y){return sites.region[size_t(y)*rules_.width+x];};
    struct Strength {int64_t attack=0,defense=0;};
    std::map<size_t,Strength> forces;
    std::set<std::pair<int,int>> occupiedPorts;
    for (const auto& other:units_) if (other.owner==ship.owner) {
        if (other.id!=ship.id && rivalTransport(other)) occupiedPorts.emplace(other.x,other.y);
        if (!rules_.terrains[size_t(tile(other.x,other.y)->terrain)].land) continue;
        auto& force=forces[regionAt(other.x,other.y)];
        force.attack+=rules_.units[size_t(other.type)].attack;
        force.defense+=rules_.units[size_t(other.type)].defense;
    }
    struct Port {int64_t score;const City* city;int posture;};
    std::vector<Port> choices;
    for (const auto& town:cities_) if (town.owner==ship.owner) {
        const auto region=regionAt(town.x,town.y);
        if (forces[region].defense<policy.portDefense) continue;
        const auto& dirs=rules_.rivalOpening.directions;
        if (std::none_of(dirs.begin(),dirs.end(),[&](auto d){
            const auto* t=tile(town.x+d.first,town.y+d.second);return t && !rules_.terrains[size_t(t->terrain)].land;
        })) continue;
        const int posture=regionalPosture(ship.owner,region,sites);
        int64_t score=int64_t(civilWarDistance(rules_,ship.x,ship.y,town.x,town.y));
        if (occupiedPorts.count({town.x,town.y})) score+=policy.portPenalty;
        score+=posture==5 ? -(forces[region].attack/policy.attackDivisor) : policy.portPenalty;
        choices.push_back({score,&town,posture});
    }
    std::sort(choices.begin(),choices.end(),[](const Port& a,const Port& b){
        return std::tie(a.score,a.city->planningSlot)<std::tie(b.score,b.city->planningSlot);
    });
    for (const auto& choice:choices) {
        const auto& town=*choice.city;
        auto path=travelPath(ship,town.x,town.y,0);
        if ((town.x!=ship.x || town.y!=ship.y) && path.empty()) continue;
        const int priority=choice.posture==5 ? policy.expeditionPriority : policy.priority;
        ship.voyage=Voyage{VoyageStage::Pickup,town.x,town.y};
        if (choice.score<=int64_t(policy.requestRange)*priority) ship.voyage->requestPosture=choice.posture;
        return path;
    }
    return {};
}

// The last cell identifies the shore. Only passengers take that final step.
std::vector<size_t> Game::coastalRoute(const Unit& ship,const WorldSites& sites,int cargoRoles,bool patrol) {
    const auto& p=rules_.rivalTransport;
    auto index=[&](int x,int y){return size_t(y)*rules_.width+x;};
    auto land=[&](size_t i){return rules_.terrains[size_t(tiles_[i].terrain)].land;};
    const auto start=index(ship.x,ship.y),sink=tiles_.size();
    const bool pinned=!patrol && ship.voyage && ship.voyage->stage!=VoyageStage::Pickup;
    std::unordered_set<size_t> blocked,settled;
    std::map<size_t,int> shoreStacks;
    for (const auto& u:units_) {
        const auto cell=index(u.x,u.y);
        if (u.owner!=ship.owner) {
            if (land(cell)) {
                if (!patrol) blocked.insert(cell);
            } else if ((!patrol && !rules_.coastalSight.enabled) || seesUnit(ship.owner,u)) blocked.insert(cell);
        } else if (!patrol && land(cell) && ++shoreStacks[cell]>=p.landingStackLimit) blocked.insert(cell);
    }
    for (const auto& city:cities_) {
        const auto cell=index(city.x,city.y);
        if (city.owner==ship.owner) settled.insert(sites.region[cell]);
        else if (!patrol) blocked.insert(cell);
    }
    auto roleMatches=[cargoRoles](int posture){return posture>=0 && posture<=2 && (cargoRoles & (1<<posture));};
    if (!patrol && !pinned && !land(start)) {
        for (const auto& d:rules_.rivalOpening.directions) {
            const int x=wrap(int64_t(ship.x)+d.first),y=ship.y+d.second;
            if (!tile(x,y)) continue;
            const auto cell=index(x,y);if (!land(cell) || blocked.count(cell)) continue;
            const auto region=sites.region[cell];
            if (sites.regionAreas[region]>=size_t(p.minimumArea) && y>=p.polarMargin && y<rules_.height-p.polarMargin) {
                int64_t defense=0;
                for (const auto& u:units_) if (u.owner==ship.owner && sites.region[index(u.x,u.y)]==region)
                    defense+=rules_.units[size_t(u.type)].defense;
                const int posture=regionalPosture(ship.owner,region,sites);
                if ((defense<p.portDefense && posture!=5) || (posture!=0 && roleMatches(posture))) return {cell};
            }
            break;
        }
    }
    auto sameIsland=[&](size_t region){return land(start) && sites.region[start]==region;};
    const uint64_t step=uint64_t(tiles_.size())+1; // Minimize sailing steps, then unnecessary diagonals.
    using Point=std::pair<int,int>;
    auto search=[&](std::optional<Point> aim,bool favorNearestBeach=false) {
        const auto goalRegion=aim ? sites.region[index(aim->first,aim->second)] : size_t{};
        const bool steerToPoint=aim && !favorNearestBeach;
        const auto exact=pinned ? index(ship.voyage->x,ship.voyage->y) : sink;
        auto distance=[&](int x,int y,int gx,int gy){
            int dx=std::abs(x-gx);if (rules_.wrapX) dx=std::min(dx,rules_.width-dx);
            const int dy=std::abs(y-gy);return step*uint64_t(std::max(dx,dy))+uint64_t(std::min(dx,dy));
        };
        auto neighbors=[&](size_t at,const auto& emit){
            const int x=int(at%rules_.width),y=int(at/rules_.width);
            if (at!=start && land(at)) {
                emit(sink,steerToPoint ? distance(x,y,aim->first,aim->second) : 0);return;
            }
            for (const auto& d:rules_.rivalOpening.directions) {
                const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
                if (nx<0 || nx>=rules_.width || ny<0 || ny>=rules_.height) continue;
                const auto next=index(nx,ny);if (next==start || blocked.count(next)) continue;
                if (land(next)) {
                    // A docked ship has to enter the water before putting troops ashore.
                    if (land(at) || (!patrol && (ny<p.polarMargin || ny>=rules_.height-p.polarMargin))) continue;
                    const auto region=sites.region[next];
                    if (sameIsland(region) || (!patrol && sites.regionAreas[region]<size_t(p.minimumArea))) continue;
                    if (pinned && next!=exact) continue;
                    if (!pinned && (aim ? region!=goalRegion : settled.count(region)!=0)) continue;
                }
                emit(next,step+(d.first!=0 && d.second!=0));
            }
        };
        auto estimate=[&](size_t at)->uint64_t {
            if (at==sink) return 0;
            const int x=int(at%rules_.width),y=int(at/rules_.width);
            if (pinned) return distance(x,y,ship.voyage->x,ship.voyage->y);
            return steerToPoint ? distance(x,y,aim->first,aim->second) : 0;
        };
        std::vector<size_t> path;
        if (scrp::PathFinder::findWeighted(start,sink,neighbors,estimate,path)) path.pop_back();
        return path;
    };
    if (pinned) return search({});
    const bool trireme=rules_.units[size_t(ship.type)].trireme;
    std::vector<std::tuple<int,uint64_t,uint64_t,const City*>> aims;
    for (const auto& city:cities_) {
        const auto region=sites.region[index(city.x,city.y)];
        if (trireme || sameIsland(region) || (!patrol && sites.regionAreas[region]<size_t(p.minimumArea))) continue;
        auto distance=civilWarDistance(rules_,ship.x,ship.y,city.x,city.y);
        if (city.owner!=ship.owner) {
            if ((!(cargoRoles&2) && (cargoRoles&1)) || atPeace(ship.owner,city.owner) ||
                (powerRanking()>=7 && city.owner) || city.planningSlot%p.foreignCityPeriod!=turn_%p.foreignCityPeriod) continue;
            if (patrol && rules_.improvedRivalRoutes) {
                const auto seen=rivalExploration_.find(ship.owner);
                if (seen==rivalExploration_.end() || !seen->second.count(index(city.x,city.y))) continue;
            }
            aims.emplace_back(0,distance,city.planningSlot,&city);
        } else {
            if (distance<uint64_t(p.friendlyCityDistance)) continue;
            const int posture=regionalPosture(ship.owner,region,sites);if (posture==5) continue;
            if (!roleMatches(posture)) distance*=2;
            aims.emplace_back(1,distance,city.planningSlot,&city);
        }
    }
    std::sort(aims.begin(),aims.end());
    std::set<size_t> attempted;
    for (const auto& aim:aims) {
        const auto* city=std::get<3>(aim);
        if (!attempted.insert(sites.region[index(city->x,city->y)]).second) continue;
        auto path=search(Point{city->x,city->y});if (!path.empty()) return path;
    }
    if (rules_.navalPatrol.enabled) {
        const auto aim=sampleNavalFrontier(rules_,ship.x,ship.y,[&](int bound){return random(bound);},
            [&](int x,int y){const auto at=index(x,y);return land(at) && !settled.count(sites.region[at]);});
        if (aim) {
            auto path=search(aim,!patrol && rules_.improvedRivalRoutes);
            if (!path.empty()) return path;
        }
        if (patrol || !rules_.improvedRivalRoutes) return {};
    }
    return search({});
}

void Game::advancePortReinforcement(Unit& reinforcement,const WorldSites& sites) {
    const auto id=reinforcement.id;
    const int posture=rivalPosture(reinforcement,sites);
    auto& visited=pendingTurn_.visited;pendingTurn_.started=true;
    std::vector<size_t> path;
    auto* current=&reinforcement;
    while (current->moves>0 && (current->x!=current->landTargetX || current->y!=current->landTargetY)) {
        auto& u=*current;
        if (!visited.insert(size_t(u.y)*rules_.width+u.x).second) break;
        const int heading=rivalRouteDirection(u,posture,true,path);if (heading<0) break;
        const auto d=rules_.rivalOpening.directions[size_t(heading)];
        if (strongestDefender(u,wrap(int64_t(u.x)+d.first),u.y+d.second)) break;
        std::string message;
        if (!moveWithReplay(id,d.first,d.second,message)) break;
        current=editableUnit(id);
        if (!current) return;
        if (rules_.improvedRivalRoutes) current->landHeading=heading;
        if (requestSightContact(*current)) return;
    }
}

void Game::advanceRivalTransport(Unit& ship,const WorldSites& sites) {
    const auto* port=cityAt(ship.x,ship.y);
    const auto& spec=rules_.units[size_t(ship.type)];
    std::vector<Unit*> waiting,guards;
    int aboard=0,roles=0;
    for (auto& u:units_) {
        if (u.transport==ship.id) {
            ++aboard;const int role=transportRole(u);if (role>=0) roles|=1<<role;
        } else if (port && port->owner==ship.owner && u.owner==ship.owner && u.x==ship.x && u.y==ship.y &&
                   !u.transport && u.activity!=Activity::Working && transportRole(u)>=0) {
            (u.activity==Activity::Fortified ? guards : waiting).push_back(&u);
        }
    }
    if (ship.voyage && ship.voyage->stage==VoyageStage::Landing) {
        const auto& v=*ship.voyage;
        const auto* town=cityAt(v.x,v.y);
        if (aboard && (!town || town->owner==ship.owner) && !strongestDefender(ship,v.x,v.y)) {ship.moves=0;return;}
        ship.voyage.reset();
    }
    auto rosterOrder=[](const Unit* a,const Unit* b){return a->rosterSlot<b->rosterSlot;};
    // DOS releases surplus fortified units at an expedition port. Their role bits
    // become visible on the next scan, after their fortification has been cleared.
    const int aboardRoles=roles;
    for (const auto* u:waiting) roles|=1<<transportRole(*u);
    if (!guards.empty() && rivalPosture(ship,sites)==5) {
        std::sort(guards.begin(),guards.end(),rosterOrder);
        const auto lastGuard=port->population/uint64_t(rules_.rivalTransport.garrisonPopulationStep);
        for (size_t i=0;i<guards.size();++i) if (i>lastGuard) {
            guards[i]->activity=Activity::Active;guards[i]->cityReserve=false;waiting.push_back(guards[i]);
        }
    }
    std::sort(waiting.begin(),waiting.end(),rosterOrder);
    // A settler-only stack keeps collecting. Reserve a place for its first military passenger.
    if (!(aboardRoles&6)) {
        auto soldier=std::find_if(waiting.begin(),waiting.end(),[&](const Unit* u){return transportRole(*u)>0;});
        if (soldier!=waiting.end() && soldier-waiting.begin()>=spec.capacity-aboard && spec.capacity>aboard)
            std::iter_swap(soldier,waiting.begin()+(spec.capacity-aboard-1));
    }
    const size_t assembled=size_t(aboard)+waiting.size();
    const auto spaces=size_t(std::max(0,spec.capacity-aboard));
    if (waiting.size()>spaces) waiting.resize(spaces);
    if (assembled<size_t(port ? rules_.rivalTransport.portLoad : 1) || roles==1) {
        const auto route=choosePickupPort(ship,sites);
        for (auto next:route) {
            if (!ship.moves) break;
            const int direction=pathDirection(ship,next);if (direction<0) break;
            const auto d=rules_.rivalOpening.directions[size_t(direction)];std::string message;
            if (!moveWithReplay(ship.id,d.first,d.second,message)) break;
        }
        return;
    }
    int cargoRoles=aboardRoles;
    for (auto* u:waiting) cargoRoles|=1<<transportRole(*u);
    auto route=coastalRoute(ship,sites,cargoRoles,false);
    if (route.empty()) {ship.voyage.reset();return;}
    const auto shore=route.back();route.pop_back();
    ship.voyage=Voyage{VoyageStage::Crossing,int(shore%rules_.width),int(shore/rules_.width)};
    for (auto* u:waiting) {
        u->transport=ship.id;u->activity=Activity::Sentry;
        u->clearLandDestination();u->seenBy.clear();
    }
    for (auto next:route) {
        if (!ship.moves) return;
        signalNavalEscort(ship,sites,false);
        const int direction=pathDirection(ship,next);if (direction<0) return;
        const auto d=rules_.rivalOpening.directions[size_t(direction)];std::string message;
        if (!moveWithReplay(ship.id,d.first,d.second,message) || size_t(ship.y)*rules_.width+ship.x!=next) return;
    }
    if (ship.moves>0) {
        signalNavalEscort(ship,sites,true);
        ship.voyage->stage=VoyageStage::Landing;ship.moves=0;
        for (auto& u:units_) if (u.transport==ship.id) u.activity=Activity::Active;
    }
}

void Game::landPassenger(Unit& u) {
    const auto* ship=unit(u.transport);if (!ship || !ship->voyage || !u.moves) return;
    const auto& target=*ship->voyage;const auto* town=cityAt(target.x,target.y);
    if ((town && town->owner!=u.owner) || strongestDefender(u,target.x,target.y)) return;
    const int direction=pathDirection(u,size_t(target.y)*rules_.width+target.x);if (direction<0) return;
    const auto d=rules_.rivalOpening.directions[size_t(direction)];std::string message;
    const auto id=u.id;
    if (moveWithReplay(id,d.first,d.second,message)) {
        const auto* landed=unit(id);
        if (landed && !landed->transport) requestSightContact(*landed);
    }
}
}
