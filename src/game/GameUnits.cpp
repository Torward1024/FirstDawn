#include "Game.h"
#include "UnitStack.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
bool Game::oceanProbe(int x,int y) const {
    if (rules_.width!=rules_.generation.referenceWidth || rules_.height!=rules_.generation.referenceHeight) {
        const auto* cell=tile(x,y);
        return cell && !rules_.terrains[size_t(cell->terrain)].land;
    }
    // The unwrapped DOS pixel read crosses into the minimap on the previous row
    // at the west edge. The eastern neighbor is in the starting-quality plane.
    if (y<0) y=0;
    if (x<0) {
        if (!y) return false;
        const auto& mini=tiles_[size_t(y-1)*rules_.width+rules_.width-1];
        return mini.explored && !rules_.terrains[size_t(mini.terrain)].land;
    }
    if (x>=rules_.width) return false;
    if (y>=rules_.height) {
        // The first row beneath the terrain contains the north row's DOS region
        // ranks. Both land and water ranks start at one (the largest region).
        const auto& north=replacementSites_.northRankOne;
        return size_t(x)<north.size() && north[size_t(x)];
    }
    return !rules_.terrains[size_t(tiles_[size_t(y)*rules_.width+x].terrain)].land;
}

void Game::finishUnitMovement(EntityId id,std::string& message) {
    auto* u=editableUnit(id);
    if (!u || u->moves>0) return;
    const auto& type=rules_.units[size_t(u->type)];
    if (type.trireme && !u->owner) {
        if (u->triremeChecked) return;
        u->triremeChecked=true;
        City probe;probe.x=u->x;probe.y=u->y;probe.owner=u->owner;
        if (cityEffect(probe,"safe_triremes")) return;
        const int risk=effect(rules_.policies,"trireme_loss_percent");
        if (risk==50 ? random(2)==0 : random(100)<100-risk) return;
        for (const auto& d:rules_.rivalOpening.directions)
            if (!oceanProbe(u->x+d.first,u->y+d.second)) return;
        message="notice.unit_lost";
        turnEvents_.push_back({message,{{"item",type.id},{"error_topic","trireme"}}});
    } else {
        if (!consumeFlightFuel(*u)) return;
        message="notice.air_fuel_lost";
    }
    noticeArguments_={{"item",type.id}};
    removeUnits({id});updateVision();
}

bool Game::ridesWith(const Unit& passenger,const Unit& ship) const {
    if (passenger.transport==ship.id) return true;
    if (passenger.owner!=ship.owner || passenger.x!=ship.x || passenger.y!=ship.y ||
        !rules_.units[size_t(ship.type)].carrier || rules_.units[size_t(passenger.type)].domain!=Domain::Air) return false;
    return passenger.activity==Activity::Sentry || !rules_.terrains[size_t(tile(ship.x,ship.y)->terrain)].land;
}

bool Game::obeysLandControl(const Unit& unit) const {
    const auto& type=rules_.units[size_t(unit.type)];
    return type.domain==Domain::Land && type.ability!="diplomat" && type.ability!="caravan";
}

bool Game::controlBlocks(const Unit& unit,int x,int y,std::array<EntityId,2>* encountered) const {
    if (rules_.units[size_t(unit.type)].domain!=Domain::Land || stackHeadAt(x,y)) return false;
    auto controlled=[&](int cx,int cy,size_t probe) {
        if (cityAt(cx,cy)) return false;
        const bool land=rules_.terrains[size_t(tile(cx,cy)->terrain)].land;
        static constexpr int around[][2]={{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
        for (const auto& offset:around) {
            const int nx=wrap(int64_t(cx)+offset[0]),ny=cy+offset[1];
            const auto* cell=tile(nx,ny);
            if (!cell || rules_.terrains[size_t(cell->terrain)].land!=land) continue;
            const auto* head=stackHeadAt(nx,ny);
            if (!head || head->owner==unit.owner) continue;
            if (encountered) (*encountered)[probe]=head->id;
            return true;
        }
        return false;
    };
    return controlled(unit.x,unit.y,0) && controlled(x,y,1) && obeysLandControl(unit) &&
        rules_.terrains[size_t(tile(unit.x,unit.y)->terrain)].land;
}

int Game::travelCost(const Unit& unit,const Tile& from,const Tile& to,bool goTo) const {
    const auto& ground=rules_.terrains[size_t(to.terrain)];
    if (rules_.units[size_t(unit.type)].domain!=Domain::Land || !ground.land) return 3;
    if (from.road && to.road) return from.railroad && !unit.owner && !goTo ? 0 : rules_.improvements.roadMovement;
    return ground.movement*3;
}
bool Game::probeLandControl(const Unit& u,int x,int y) {
    std::array<EntityId,2> guards{};
    const bool blocked=controlBlocks(u,x,y,u.owner ? nullptr : &guards);
    for (const auto id:guards) {
        if (!id) continue;
        auto* guard=editableUnit(id);
        guard->seenBy.insert(0);
        auto& ground=tiles_[size_t(guard->y)*rules_.width+guard->x];
        ground.explored=true;ground.lastSeenImprovements=ground.improvementFlags();
        if (campaignTurns_) for (auto& c:cities_) if (c.x==guard->x && c.y==guard->y) c.lastSeenPopulation=c.population;
    }
    return blocked;
}
bool Game::moveUnit(const Command& command,std::string& message,bool automated,bool* attackerWon) {
    auto it=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==command.unit;});
    auto fail=[&](const char* key){message=key;return false;};
    if (it==units_.end() || (it->owner!=0 && !automated)) return fail("notice.no_unit");
    if (command.dx<-1 || command.dx>1 || command.dy<-1 || command.dy>1 || (!command.dx && !command.dy)) return fail("notice.invalid_direction");
    const int x=wrap(int64_t(it->x)+command.dx),y=it->y+command.dy;
    const auto* target=tile(x,y);if (!target) return fail("notice.world_edge");
    const auto& terrain=rules_.terrains[size_t(target->terrain)];const auto& spec=rules_.units[size_t(it->type)];
    if (probeLandControl(*it,x,y)) {
        it->goTo.reset();
        it->clearLandDestination();
        return fail("notice.zone_of_control");
    }
    const auto* destCity=cityAt(x,y);
    if (spec.ability=="nuclear" && ((destCity && destCity->owner!=it->owner) ||
        std::any_of(units_.begin(),units_.end(),[&](const Unit& v){return v.x==x && v.y==y && v.owner!=it->owner;}))) {
        const auto* defender=strongestDefender(*it,x,y);
        if (atPeace(it->owner,destCity ? destCity->owner : defender->owner)) return fail("notice.peace_treaty");
        if (defender) return attackUnit(it->id,x,y,message,attackerWon);
        return detonate(it->id,x,y,message);
    }
    if (destCity && destCity->owner!=it->owner && spec.ability=="caravan") {
        Game next=*this;
        Command delivery=command;delivery.order=Order::Trade;
        try {if (!next.fieldMission(delivery,message)) return false;}
        catch (const std::runtime_error&) {return fail("notice.mission_overflow");}
        *this=std::move(next);return true;
    }
    if (std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner!=it->owner && u.x==x && u.y==y;})) {
        const auto* defender=strongestDefender(*it,x,y);
        // Interrupt this human land encounter before combat. The player retries
        // the movement explicitly after the audience; no attack is hidden in a reply.
        if (!automated && command.name!="war" && defender && !atPeace(it->owner,defender->owner) && spec.domain==Domain::Land && terrain.land &&
            rules_.units[size_t(defender->type)].domain==Domain::Land && contactDue(defender->owner) && canMeet(defender->owner))
            return diplomaticAudience({Order::Audience,0,defender->owner,0,"request"},message);
        if (defender && atPeace(it->owner,defender->owner)) return fail("notice.peace_treaty");
        if (automated && (spec.attack==0 || it->moves<rules_.rivalAttack.minimumMoves)) return fail("notice.insufficient_movement");
        Game next=*this;
        try {
            if (!next.attackUnit(it->id,x,y,message)) return false;
        } catch (const std::exception&) { return fail("notice.combat_overflow"); }
        *this=std::move(next);return true;
    }
    const auto* city=cityAt(x,y);
    const bool capture=city && city->owner!=it->owner;
    if (capture) {
        if(automated && !rules_.rivalOccupation.enabled) return fail("notice.unsupported_order");
        if (atPeace(it->owner,city->owner)) return fail("notice.peace_treaty");
        if (spec.ability=="diplomat") return fail("notice.diplomacy_pending");
        if (spec.domain!=Domain::Land) return fail("notice.capture_land_only");
    }
    EntityId transport=0;
    if (spec.domain==Domain::Land && !terrain.land) {
        std::vector<const Unit*> ships;
        for (const auto& ship:units_) if (ship.owner==it->owner && ship.x==x && ship.y==y && rules_.units[size_t(ship.type)].capacity)
            ships.push_back(&ship);
        orderUnitStack(ships);
        for (const auto* ship:ships) {
            const auto aboard=std::count_if(units_.begin(),units_.end(),[&](const Unit& u){return u.transport==ship->id;});
            if (aboard<rules_.units[size_t(ship->type)].capacity) {transport=ship->id;break;}
        }
        if (!transport) return fail("notice.needs_ship");
    }
    if (spec.domain==Domain::Sea && terrain.land && !cityAt(x,y)) return fail("notice.needs_coast");
    const int cost=travelCost(*it,*tile(it->x,it->y),*target,command.order==Order::GoTo);
    const auto& origin=*tile(it->x,it->y);
    const auto entryRandom=randomCounter_;
    if (spec.domain==Domain::Land && !(origin.road && target->road)) {
        const bool refused=rules_.allowFirstStep ? (it->moves!=3 && random(cost)>it->moves) : cost>it->moves;
        if (refused) {it->moves=0;message="notice.insufficient_movement";return true;}
    }
    const bool landfall=!rules_.terrains[size_t(origin.terrain)].land && terrain.land && spec.domain!=Domain::Air;
    if (capture) {
        Game next=*this;
        try { if (!next.occupyCity(it->id,city->id,landfall ? it->moves : cost,message)) {randomCounter_=entryRandom;return false;} }
        catch (const std::exception&) {randomCounter_=entryRandom;return fail("notice.capture_overflow");}
        *this=std::move(next);return true;
    }
    const auto riders=spec.capacity || spec.carrier ? ridersInOrder(*it) : std::vector<Unit*>{};
    enterStack(*it,x,y);
    for (auto* passenger:riders) {
        auto& cargo=*passenger;enterStack(cargo,x,y);cargo.seenBy.clear();
        const auto& carried=rules_.units[size_t(cargo.type)];
        if (carried.domain==Domain::Air) {cargo.fuel=carried.fuel;cargo.fuelCharged=false;cargo.returningToBase=false;}
        if (it->owner) revealUnitVision(cargo);
    }
    it->transport=transport;it->moves=landfall ? 0 : std::max(0,it->moves-cost);it->seenBy.clear();
    const bool landed=spec.domain==Domain::Air && spec.fuel && airbaseAt(it->owner,x,y);
    if (landed) {
        it->fuel=spec.fuel;it->moves=0;it->goTo.reset();it->returningToBase=false;it->fuelCharged=false;
    }
    if (transport) it->activity=Activity::Sentry;
    if (it->owner && it->owner!=barbarianOwner()) {
        revealUnitVision(*it);
    } else {
        updateVision();
    }
    scanCoast(it->id,true);
    if (hasHut(x,y)) {
        const auto id=it->id;
        visitHut(id,message);
        const auto* explorer=unit(id);
        if (!pendingTribe_ && explorer && !explorer->owner && requestSightContact(*explorer)) message="notice.audience_requested";
        return true;
    }
    if (!it->owner && requestSightContact(*it)) {message="notice.audience_requested";return true;}
    message=landed ? "notice.air_landed" : "terrain."+terrain.id;return true;
}
int Game::pillageOwner(const Unit& unit) const {
    const auto* city=nearestCityBySlot(unit.x,unit.y);
    return city ? city->owner : unit.owner;
}
int Game::orderTreatyOpponent(const Unit& u,const Command& order) const {
    if (order.order==Order::Pillage) return pillageOwner(u);
    if (order.order!=Order::Move || std::abs(int64_t(order.dx))>1 || std::abs(int64_t(order.dy))>1) return 0;
    const auto& ability=rules_.units[u.type].ability;
    if (ability=="diplomat" || ability=="caravan") return 0;
    const int x=wrap(int64_t(u.x)+order.dx),y=u.y+order.dy;
    if (const auto* stack=stackHeadAt(x,y)) return stack->owner;
    const auto* town=cityAt(x,y);
    return town ? town->owner : 0;
}
bool Game::specialOrder(const Command& command,std::string& message) {
    if (command.order==Order::Unload) {
        const auto* ship=unit(command.unit);
        if (!ship || ship->owner || (!rules_.units[ship->type].capacity && !rules_.units[ship->type].carrier)) {
            message="notice.no_transport";return false;
        }
        const bool port=rules_.terrains[size_t(tile(ship->x,ship->y)->terrain)].land;
        for (auto& u:units_) if (u.owner==ship->owner && u.x==ship->x && u.y==ship->y) {
            u.goTo.reset();u.landHeading=-1;
            if (u.activity==Activity::Sentry) {
                u.activity=Activity::Active;u.cityReserve=false;u.moves=rules_.units[u.type].movement;
                if (rules_.units[u.type].fuel) {u.fuel=rules_.units[u.type].fuel;u.fuelCharged=false;}
            }
            if (port && u.transport==ship->id) u.transport=0;
        }
        message="notice.transport_unloaded";return true;
    }
    message="notice.unsupported_order";return false;
}
} // namespace firstdawn
