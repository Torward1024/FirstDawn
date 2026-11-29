#include "Game.h"
#include "scrp/WeightedPath.h"
#include <algorithm>
#include <tuple>
#include <unordered_set>

namespace firstdawn {
namespace {
using Route=std::vector<size_t>;

int airDistance(const Rules& rules,int x,int y,int tx,int ty) {
    int dx=std::abs(tx-x);
    if (rules.wrapX) dx=std::min(dx,rules.width-dx);
    return std::max(dx,std::abs(ty-y));
}

int flightSteps(const Game& game,const Unit& plane,int moves) {
    if (moves>=3) return moves/3;
    return moves>0 && game.rules().allowFirstStep && moves==game.unitMovement(plane) ? 1 : 0;
}

// Cities and flight decks end a movement allowance on entry. Only the final
// step of a recovery or transfer may enter one, even if it lies on a shortcut.
class Airspace {
public:
    Airspace(const Game& game,int owner): game_(game),rules_(game.rules()) {
        auto addBase=[&](size_t at){if (bases_.insert(at).second) baseOrder_.push_back(at);};
        for (const auto& c:game.cities()) {
            const auto at=cell(c.x,c.y);
            if (c.owner==owner) addBase(at);
            else if (game.observes(owner,c.x,c.y)) blocked_.insert(at);
        }
        std::vector<std::pair<uint64_t,size_t>> decks;
        for (const auto& u:game.units()) {
            const auto at=cell(u.x,u.y);
            if (u.owner==owner) {
                if (rules_.units[size_t(u.type)].carrier) decks.emplace_back(u.rosterSlot,at);
            } else if (game.seesUnit(owner,u)) blocked_.insert(at);
        }
        std::sort(decks.begin(),decks.end());
        for (const auto& deck:decks) addBase(deck.second);
    }
    size_t cell(int x,int y) const {return size_t(y)*rules_.width+x;}
    int distance(size_t a,size_t b) const {
        return airDistance(rules_,int(a%rules_.width),int(a/rules_.width),int(b%rules_.width),int(b/rules_.width));
    }
    bool base(size_t at) const {return bases_.count(at)!=0;}
    std::optional<Route> recovery(size_t from,int64_t budget) const {
        if (base(from)) return Route{};
        std::optional<Route> best;
        for (const auto to:baseOrder_) {
            auto route=path(from,to,budget);
            if (route) {budget=int64_t(route->size())-1;best=std::move(route);}
        }
        return best;
    }
    std::optional<Route> approach(const Unit& plane,int tx,int ty) const {
        const auto& spec=rules_.units[size_t(plane.type)];
        const auto from=cell(plane.x,plane.y);
        const int minimum=std::max(1,rules_.rivalAttack.minimumMoves);
        if (plane.moves<minimum || plane.fuel<=0) return {};
        const int maxSteps=(plane.moves-minimum)/3;
        std::optional<Route> best;size_t bestReturn=0;
        for (const auto& d:rules_.rivalOpening.directions) {
            const int x=game_.wrap(int64_t(tx)+d.first),y=ty+d.second;
            if (!game_.tile(x,y)) continue;
            const auto firing=cell(x,y);
            if (firing!=from && base(firing)) continue;
            auto outward=path(from,firing,best ? std::min<int64_t>(maxSteps,best->size()) : maxSteps);
            if (!outward) continue;
            const int after=spec.attackExhaustsMovement ? 0 :
                std::max(0,plane.moves-int(outward->size())*3-rules_.combat.movementCost);
            const int64_t reserve=int64_t(plane.fuel-1)*flightSteps(game_,plane,game_.unitMovement(plane))+
                flightSteps(game_,plane,after);
            const auto home=recovery(firing,reserve);
            if (!home || (best && best->size()==outward->size() && bestReturn<=home->size())) continue;
            bestReturn=home->size();best=std::move(outward);
        }
        return best;
    }
    std::optional<Route> forwardBase(size_t from,size_t target,int steps) const {
        int closest=distance(from,target);std::optional<Route> best;
        for (const auto to:baseOrder_) {
            const int remaining=distance(to,target);
            if (remaining>closest || (remaining==closest && !best)) continue;
            auto route=path(from,to,steps);
            if (route && (remaining<closest || route->size()<best->size())) {
                closest=remaining;best=std::move(route);
            }
        }
        return best;
    }
private:
    const Game& game_;
    const Rules& rules_;
    std::vector<size_t> baseOrder_; // DOS scans cities before carrier roster slots.
    std::unordered_set<size_t> bases_,blocked_;
    std::optional<Route> path(size_t from,size_t to,int64_t budget) const {
        if (distance(from,to)>budget || blocked_.count(to)) return {};
        // A shorter flight always wins. Given the same arrival time, prefer
        // straight segments so an eastbound plane does not weave north and south.
        const uint64_t step=uint64_t(rules_.width)*rules_.height+1;
        auto neighbors=[&](size_t at,const auto& emit) {
            const int x=int(at%rules_.width),y=int(at/rules_.width);
            for (const auto& d:rules_.rivalOpening.directions) {
                const int nx=game_.wrap(int64_t(x)+d.first),ny=y+d.second;
                if (!game_.tile(nx,ny)) continue;
                const auto next=cell(nx,ny);
                if (blocked_.count(next) || (next!=to && base(next)) ||
                    int64_t(distance(from,next))+distance(next,to)>budget) continue;
                emit(next,step+(d.first!=0 && d.second!=0));
            }
        };
        Route route;
        if (!scrp::PathFinder::findWeighted(from,to,neighbors,[&](size_t at){return step*distance(at,to);},route) ||
            int64_t(route.size())>budget) return {};
        return route;
    }
};
}

bool Game::fliesSorties(const Unit& u) const {
    const auto& spec=rules_.units[size_t(u.type)];
    return spec.domain==Domain::Air && spec.attack>0 && spec.fuel>0 && spec.ability!="nuclear";
}

bool Game::unitObserves(const Unit& unit,int x,int y) const {
    const auto distance=airDistance(rules_,x,y,unit.x,unit.y);
    const auto& spec=rules_.units[size_t(unit.type)];
    if (!campaignTurns_ || !rules_.coastalSight.enabled) return distance<=spec.sight;
    return distance<=1 || (distance==2 && spec.extendedLookout &&
        (spec.domain!=Domain::Sea || !rules_.terrains[size_t(tile(x,y)->terrain)].land));
}
bool Game::observes(int owner,int x,int y) const {
    if (x<0 || x>=rules_.width || y<0 || y>=rules_.height) return false;
    if (!owner) return tile(x,y)->visible;
    const auto seen=rivalExploration_.find(owner);
    if (seen==rivalExploration_.end() || !seen->second.count(size_t(y)*rules_.width+x)) return false;
    for (const auto& u:units_) if (u.owner==owner && unitObserves(u,x,y)) return true;
    return std::any_of(cities_.begin(),cities_.end(),[&](const City& city){
        if (city.owner!=owner) return false;
        if (!campaignTurns_ || !rules_.coastalSight.enabled) return airDistance(rules_,x,y,city.x,city.y)<=rules_.citySight;
        if (x==city.x && y==city.y) return true;
        return std::any_of(rules_.economy.radius.begin(),rules_.economy.radius.end(),[&](const auto& d){
            return wrap(int64_t(city.x)+d.first)==x && city.y+d.second==y;
        });
    });
}

bool Game::airbaseAt(int owner,int x,int y) const {
    const auto* city=cityAt(x,y);
    if (city && city->owner==owner) return true;
    return std::any_of(units_.begin(),units_.end(),[&](const Unit& ship){
        return ship.owner==owner && ship.x==x && ship.y==y && rules_.units[size_t(ship.type)].carrier;
    });
}

Unit* Game::editableUnit(EntityId id) {
    const auto it=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
    return it==units_.end() ? nullptr : &*it;
}

bool Game::airTarget(const Unit& plane,int x,int y) const {
    // Combat tests the first encountered unit before choosing the stack's defender.
    const auto* first=stackHeadAt(x,y);
    if (!first || first->owner==plane.owner || atPeace(plane.owner,first->owner)) return false;
    const auto domain=rules_.units[size_t(first->type)].domain;
    const bool marked=rules_.coastalSight.enabled && (domain==Domain::Sea || !rules_.terrains[size_t(tile(x,y)->terrain)].land);
    const bool visible=campaignCouncil() && !cityAt(x,y) ? seesUnit(plane.owner,*first) :
        marked ? first->seenBy.count(plane.owner)!=0 : observes(plane.owner,x,y);
    return visible && (cityAt(x,y) || domain!=Domain::Air || rules_.units[size_t(plane.type)].interceptsAir);
}

bool Game::flyAirRoute(EntityId id,const Route& route,std::string& message) {
    for (const auto next:route) {
        const auto* u=unit(id);
        if (!u || !flightSteps(*this,*u,u->moves)) return false;
        const int direction=pathDirection(*u,next);
        const int x=int(next%rules_.width),y=int(next/rules_.width);
        const auto* city=cityAt(x,y);
        if (direction<0 || (city && city->owner!=u->owner) || strongestDefender(*u,x,y)) return false;
        const auto d=rules_.rivalOpening.directions[size_t(direction)];
        if (!moveWithReplay(id,d.first,d.second,message)) return false;
    }
    return true;
}

bool Game::returnToBase(EntityId id,std::string& message) {
    auto* plane=editableUnit(id);
    if (!plane) return false;
    const int initialX=plane->x,initialY=plane->y;
    plane->goTo.reset();plane->returningToBase=true;
    for (;;) {
        if (airbaseAt(plane->owner,plane->x,plane->y)) {
            plane->fuel=rules_.units[size_t(plane->type)].fuel;plane->moves=0;plane->returningToBase=false;plane->fuelCharged=false;
            message="notice.air_landed";return true;
        }
        const int remaining=flightSteps(*this,*plane,plane->moves);
        if (!remaining) {plane->moves=0;message="notice.air_returning";return true;}
        const int64_t budget=remaining+int64_t(std::max(0,plane->fuel-1))*flightSteps(*this,*plane,unitMovement(*plane));
        const Airspace sky(*this,plane->owner);
        const auto start=sky.cell(plane->x,plane->y);
        const auto route=sky.recovery(start,budget);
        if (!route) {message="notice.air_no_base";return plane->x!=initialX || plane->y!=initialY;}
        flyAirRoute(id,*route,message);
        plane=editableUnit(id);
        if (!plane || sky.cell(plane->x,plane->y)==start) {
            message="notice.air_no_base";return plane && (plane->x!=initialX || plane->y!=initialY);
        }
        // A new contact can block the route. Search again from the last safe tile.
    }
}

bool Game::flyAirStrike(EntityId id,int x,int y,std::string& message) {
    auto* plane=editableUnit(id);
    if (!plane || !airTarget(*plane,x,y)) {message="notice.air_no_target";return false;}
    const Airspace sky(*this,plane->owner);
    const auto outward=sky.approach(*plane,x,y);
    if (!outward) {message="notice.air_range";return false;}
    plane->goTo.reset();plane->returningToBase=true;
    if (flyAirRoute(id,*outward,message) && airTarget(*plane,x,y)) {
        const int direction=pathDirection(*plane,sky.cell(x,y));
        if (direction>=0) {
            const auto d=rules_.rivalOpening.directions[size_t(direction)];
            if (moveWithReplay(id,d.first,d.second,message) && (!unit(id) || gameOver())) return true;
        }
    }
    // Combat can replace all unit storage. Recovery always consults the live roster.
    returnToBase(id,message);
    return true;
}

void Game::advanceAircraft(EntityId id) {
    const auto* plane=unit(id);if (!plane) return;
    const auto& policy=rules_.airCampaign;
    const bool fighter=rules_.units[size_t(plane->type)].interceptsAir;
    const bool based=airbaseAt(plane->owner,plane->x,plane->y);
    const bool recall=policy.recall(fighter,plane->moves,unitMovement(*plane),plane->fuel);
    std::string message;
    if (plane->returningToBase || (!based && recall)) {returnToBase(id,message);return;}
    using Target=std::tuple<int,int,uint64_t,EntityId>;
    std::vector<Target> contacts;
    std::map<std::pair<int,int>,Target> sightings;
    const int minimum=std::max(1,rules_.rivalAttack.minimumMoves);
    const int strikeRange=plane->moves<minimum ? 0 : 1+(plane->moves-minimum)/3;
    for (const auto& u:units_) {
        if (u.owner==plane->owner || u.transport || !seesUnit(plane->owner,u)) continue;
        const auto& type=rules_.units[size_t(u.type)];
        const bool bomber=type.domain==Domain::Air && type.attackExhaustsMovement;
        const int distance=airDistance(rules_,plane->x,plane->y,u.x,u.y);
        if (distance>strikeRange && !(fighter && bomber)) continue;
        const auto cell=std::make_pair(u.x,u.y);
        // The DOS interceptor scans the human bomber roster in physical slot order.
        const int priority=fighter && bomber ? int(u.owner!=0) : 2;
        const Target candidate{priority,distance,u.rosterSlot,u.id};
        auto prior=sightings.find(cell);
        if (prior!=sightings.end()) prior->second=std::min(prior->second,candidate);
        else if (airTarget(*plane,u.x,u.y)) sightings.emplace(cell,candidate);
    }
    for (const auto& sighting:sightings) contacts.push_back(sighting.second);
    std::sort(contacts.begin(),contacts.end());
    if (plane->goTo && !fighter) {
        const auto [x,y]=*plane->goTo;
        const auto* city=cityAt(x,y);const auto* enemy=stackHeadAt(x,y);
        if (city && (city->owner==plane->owner || atPeace(plane->owner,city->owner))) editableUnit(id)->goTo.reset();
        else if (enemy && enemy->owner!=plane->owner && !atPeace(plane->owner,enemy->owner)) {
            if (flyAirStrike(id,x,y,message)) return;
            if (based) {
                const Airspace sky(*this,plane->owner);
                if (const auto path=sky.forwardBase(sky.cell(plane->x,plane->y),sky.cell(x,y),flightSteps(*this,*plane,plane->moves))) {
                    flyAirRoute(id,*path,message);return;
                }
            }
        } else editableUnit(id)->goTo.reset();
    }
    for (const auto& contact:contacts) {
        const auto* target=unit(std::get<3>(contact));
        if (std::get<1>(contact)<=strikeRange && flyAirStrike(id,target->x,target->y,message)) return;
    }
    if (!based) {returnToBase(id,message);return;}
    if (fighter && !contacts.empty() && std::get<0>(contacts.front())<2) {
        const auto* target=unit(std::get<3>(contacts.front()));
        const Airspace sky(*this,plane->owner);
        if (const auto route=sky.forwardBase(sky.cell(plane->x,plane->y),sky.cell(target->x,target->y),flightSteps(*this,*plane,plane->moves)))
            flyAirRoute(id,*route,message);
    }
}

bool Game::consumeFlightFuel(Unit& plane) {
    const auto& spec=rules_.units[size_t(plane.type)];
    if (spec.domain!=Domain::Air || !spec.fuel) return false;
    if (airbaseAt(plane.owner,plane.x,plane.y)) {
        plane.fuel=spec.fuel;plane.returningToBase=false;plane.fuelCharged=false;return false;
    }
    if (plane.fuelCharged) return false;
    if (plane.fuel>1) {--plane.fuel;plane.fuelCharged=true;return false;}
    WorldAction action;action.kind=WorldActionKind::FuelLoss;action.actor=plane.id;
    action.x=plane.x;action.y=plane.y;action.before={plane};action.visible=seesUnit(0,plane);
    action.event={"notice.air_fuel_lost",{{"item",spec.id}}};
    if (!plane.owner) action.event.arguments.emplace_back("error_topic","notice.air_fuel_lost");
    if (action.visible) turnEvents_.push_back(action.event);
    worldActions_.push_back(std::move(action));return true;
}

void Game::serviceAircraft(int owner) {
    std::set<EntityId> lost;
    for (auto& u:units_) if (u.owner==owner && rules_.units[size_t(u.type)].domain==Domain::Air) {
        if (consumeFlightFuel(u)) lost.insert(u.id);
        u.fuelCharged=false;
    }
    if (!lost.empty()) {removeUnits(std::move(lost));updateVision();}
}
} // namespace firstdawn
