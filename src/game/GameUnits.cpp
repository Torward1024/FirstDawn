#include "Game.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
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
    if (from.road && to.road) return to.railroad && !goTo ? 0 : rules_.improvements.roadMovement;
    return ground.movement*3;
}
bool Game::moveUnit(const Command& command,std::string& message,bool automated) {
    auto it=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==command.unit;});
    auto fail=[&](const char* key){message=key;return false;};
    if (it==units_.end() || (it->owner!=0 && !automated)) return fail("notice.no_unit");
    if (command.dx<-1 || command.dx>1 || command.dy<-1 || command.dy>1 || (!command.dx && !command.dy)) return fail("notice.invalid_direction");
    const int x=wrap(int64_t(it->x)+command.dx),y=it->y+command.dy;
    const auto* target=tile(x,y);if (!target) return fail("notice.world_edge");
    const auto& terrain=rules_.terrains[size_t(target->terrain)];const auto& spec=rules_.units[size_t(it->type)];
    std::array<EntityId,2> guards{};
    const bool blocked=controlBlocks(*it,x,y,it->owner ? nullptr : &guards);
    for (const auto id:guards) if (id) {
        auto guard=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
        guard->seenBy.insert(0);
        tiles_[size_t(guard->y)*rules_.width+guard->x].explored=true;
    }
    if (blocked) {it->goTo.reset();return fail("notice.zone_of_control");}
    const auto* destCity=cityAt(x,y);
    if (spec.ability=="nuclear" && ((destCity && destCity->owner!=it->owner) ||
        std::any_of(units_.begin(),units_.end(),[&](const Unit& v){return v.x==x && v.y==y && v.owner!=it->owner;}))) {
        const auto* defender=stackHeadAt(x,y);
        if (atPeace(it->owner,destCity ? destCity->owner : defender->owner)) return fail("notice.peace_treaty");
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
        if (!automated && defender && !atPeace(it->owner,defender->owner) && spec.domain==Domain::Land && terrain.land &&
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
        for (const auto& ship:units_) if (ship.owner==it->owner && ship.x==x && ship.y==y && rules_.units[size_t(ship.type)].capacity) {
            const auto aboard=std::count_if(units_.begin(),units_.end(),[&](const Unit& u){return u.transport==ship.id;});
            if (aboard<rules_.units[size_t(ship.type)].capacity) {transport=ship.id;break;}
        }
        if (!transport) return fail("notice.needs_ship");
    }
    if (spec.domain==Domain::Sea && terrain.land && !cityAt(x,y)) return fail("notice.needs_coast");
    const int cost=travelCost(*it,*tile(it->x,it->y),*target,command.order==Order::GoTo);
    if (cost>it->moves && !(rules_.allowFirstStep && it->moves==unitMovement(*it))) {
        it->moves=0;message="notice.insufficient_movement";return true;
    }
    if (capture) {
        Game next=*this;
        try { if (!next.occupyCity(it->id,city->id,cost,message)) return false; }
        catch (const std::exception&) { return fail("notice.capture_overflow"); }
        *this=std::move(next);return true;
    }
    const auto riders=spec.capacity || spec.carrier ? ridersInOrder(*it) : std::vector<Unit*>{};
    enterStack(*it,x,y);
    for (auto* passenger:riders) {
        auto& cargo=*passenger;enterStack(cargo,x,y);cargo.seenBy.clear();
        const auto& carried=rules_.units[size_t(cargo.type)];
        if (carried.domain==Domain::Air) {cargo.fuel=carried.fuel;cargo.fuelCharged=false;cargo.returningToBase=false;}
        if (it->owner) revealVision(cargo.owner,x,y,carried.sight);
    }
    it->transport=transport;it->moves=std::max(0,it->moves-cost);it->seenBy.clear();
    const bool landed=spec.domain==Domain::Air && spec.fuel && airbaseAt(it->owner,x,y);
    if (landed) {
        it->fuel=spec.fuel;it->moves=0;it->goTo.reset();it->returningToBase=false;it->fuelCharged=false;
    }
    if (transport) it->activity=Activity::Sentry;
    if (it->owner && it->owner!=barbarianOwner()) {
        revealVision(it->owner,it->x,it->y,spec.sight);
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
bool Game::specialOrder(const Command& command,std::string& message) {
    if (command.order==Order::Unload) {
        const auto* ship=unit(command.unit);if (!ship || ship->owner!=0 || !rules_.units[size_t(ship->type)].capacity) {message="notice.no_transport";return false;}
        for (auto& u:units_) if (u.transport==ship->id) {u.activity=Activity::Active;if (rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) u.transport=0;}
        message="notice.transport_unloaded";return true;
    }
    message="notice.unsupported_order";return false;
}
} // namespace firstdawn
