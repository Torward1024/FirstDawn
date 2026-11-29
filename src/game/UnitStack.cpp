#include "Game.h"
#include "UnitStack.h"
#include <unordered_set>

namespace firstdawn {
void Game::enterStack(Unit& unit,int x,int y) {
    std::vector<Unit*> members;
    for (auto& u:units_) if (&u!=&unit && u.x==x && u.y==y && u.owner==unit.owner) members.push_back(&u);
    unit.x=x;unit.y=y;unit.stackOrder=0;
    tiles_.at(size_t(y)*rules_.width+x).landClaim=unit.owner;
    if (members.empty()) return;
    orderUnitStack(members);
    // Insert immediately after the previous head, even when the arrival becomes the new head.
    members.front()->stackOrder=0;
    unit.stackOrder=1;
    for (size_t i=1;i<members.size();++i) members[i]->stackOrder=i+1;
}

std::vector<Unit*> Game::ridersInOrder(Unit& ship) {
    auto& spec=rules_.units[size_t(ship.type)];
    std::vector<Unit*> members;
    size_t loaded=0;
    for (auto& u:units_) if (u.owner==ship.owner && u.x==ship.x && u.y==ship.y) {
        members.push_back(&u);
        if (u.transport==ship.id) ++loaded;
    }
    orderUnitStack(members);
    const auto current=std::find(members.begin(),members.end(),&ship);
    std::rotate(members.begin(),current+1,members.end());
    members.pop_back();
    std::vector<Unit*> riders;
    for (auto* u:members) {
        if (ridesWith(*u,ship)) riders.push_back(u);
        else if (!ship.owner && !u->transport && u->activity==Activity::Sentry &&
                 rules_.units[size_t(u->type)].domain==Domain::Land && loaded<size_t(spec.capacity)) {
            u->transport=ship.id;++loaded;riders.push_back(u);
        }
    }
    return riders;
}

const Unit* Game::stackHeadAt(int x,int y) const {
    const Unit* head=nullptr;
    for (const auto& u:units_) if (u.x==x && u.y==y && (!head || u.rosterSlot<head->rosterSlot)) head=&u;
    return head;
}

std::set<EntityId> Game::foreignMapUnits(const std::vector<Unit>& occupants,const std::vector<City>& towns,int observer,bool reveal) const {
    std::set<EntityId> sprites;
    std::unordered_set<size_t> citySquares;
    for (const auto& c:towns) citySquares.insert(size_t(c.y)*rules_.width+c.x);
    for (const auto& entry:groupUnitStacks(occupants,rules_.width,observer)) {
        const auto& stack=entry.second;
        const Unit& head=*stack.front();const auto& terrain=rules_.terrains[size_t(tiles_[entry.first].terrain)];
        if (citySquares.count(entry.first)) continue;
        const bool marked=rules_.coastalSight.enabled && !terrain.land;
        const bool reported=head.owner==barbarianOwner() && head.seenBy.count(observer);
        if (!reveal && !reported && !(marked ? head.seenBy.count(observer)!=0 : observes(observer,head.x,head.y))) continue;
        if (!terrain.land && rules_.units[size_t(head.type)].domain!=Domain::Sea) {
            const auto ship=std::find_if(stack.begin(),stack.end(),[&](auto u){return rules_.units[size_t(u->type)].domain==Domain::Sea;});
            if (ship!=stack.end()) {sprites.insert((*ship)->id);continue;}
            if (!head.transport) sprites.insert(head.id);
            continue;
        }
        if (const auto* u=stackDefender(stack,tiles_[entry.first]); u && !u->transport) sprites.insert(u->id);
    }
    return sprites;
}

} // namespace firstdawn
