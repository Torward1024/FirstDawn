#include "Game.h"
#include <algorithm>
#include <tuple>

namespace firstdawn {
namespace {
bool sameVisual(const Unit& a,const Unit& b) {
    return std::tie(a.type,a.x,a.y,a.moves,a.activity,a.work,a.veteran,a.owner,a.transport,a.stackOrder,a.seenBy)==
        std::tie(b.type,b.x,b.y,b.moves,b.activity,b.work,b.veteran,b.owner,b.transport,b.stackOrder,b.seenBy);
}
}
bool Game::allied(int first,int second) const {
    if (!second) if (auto it=dosRivalTreaties_.find(first);it!=dosRivalTreaties_.end()) return it->second&4;
    const auto it=peaceTreaties_.find(std::minmax(first,second));
    return it!=peaceTreaties_.end() && it->second;
}
bool Game::atPeace(int first,int second) const {
    const auto attack=surpriseAttacks_.find(first);
    if (!second && attack!=surpriseAttacks_.end() && attack->second) return false;
    if (!second) if (auto it=dosRivalTreaties_.find(first);it!=dosRivalTreaties_.end()) return it->second&2;
    return first==second || peaceTreaties_.count(std::minmax(first,second))!=0;
}
std::vector<Unit> Game::moveObservers(const Unit& mover,int x,int y) const {
    std::vector<Unit> before{mover};
    const auto& vessel=rules_.units[size_t(mover.type)];
    for (const auto& u:units_) {
        if (u.id==mover.id) continue;
        if (u.owner==mover.owner) {
            if ((u.x==x && u.y==y) || ((vessel.capacity || vessel.carrier) && u.x==mover.x && u.y==mover.y)) before.push_back(u);
        } else if (rules_.coastalSight.enabled && std::abs(y-u.y)<=2) {
            int dx=std::abs(x-u.x);if (rules_.wrapX) dx=std::min(dx,rules_.width-dx);
            if (dx<=2) before.push_back(u);
        }
    }
    return before;
}
void Game::recordMove(WorldAction& action,const std::vector<Unit>& before) const {
    for (const auto& u:before) if (const auto* after=unit(u.id); after && !sameVisual(u,*after)) {
        action.before.push_back(u);action.after.push_back(*after);
    }
}
bool Game::moveWithReplay(EntityId id,int dx,int dy,std::string& message,const std::string& confirmation) {
    const auto* actor=unit(id);if (!actor) return false;
    WorldAction action;action.actor=id;action.dx=dx;action.dy=dy;action.x=wrap(int64_t(actor->x)+dx);action.y=actor->y+dy;
    const auto* destination=tile(action.x,action.y);if (!destination) {message="notice.world_edge";return false;}
    const bool sea=rules_.coastalSight.enabled && (rules_.units[size_t(actor->type)].domain==Domain::Sea ||
        !rules_.terrains[size_t(tile(actor->x,actor->y)->terrain)].land || !rules_.terrains[size_t(destination->terrain)].land);
    action.visible=seesUnit(0,*actor) || (!sea && destination->visible);
    const auto* defender=strongestDefender(*actor,action.x,action.y);
    const bool automated=actor->owner!=0;
    const bool battle=defender!=nullptr;const auto attackerType=rules_.units[size_t(actor->type)].id;
    const auto defenderType=battle ? rules_.units[size_t(defender->type)].id : std::string{};
    const int attackingOwner=actor->owner,defendingOwner=battle ? defender->owner : -1;
    const auto* city=cityAt(action.x,action.y);
    const bool nuclear=rules_.units[actor->type].ability=="nuclear" && (battle || (city && city->owner!=actor->owner));
    const bool capture=!nuclear && !battle && city && city->owner!=actor->owner;
    const bool human=battle ? (actor->owner==0 || defender->owner==0) : (capture || nuclear) && (actor->owner==0 || city->owner==0);
    const auto previous=(battle || capture || nuclear) ? units_ : moveObservers(*actor,action.x,action.y);
    std::vector<City> empire;
    if (capture && rules_.civilWar.enabled && capitalLossEligible(*city))
        for (const auto& c:cities_) if (c.owner==city->owner && c.id!=city->id) empire.push_back(c);
    if(battle || capture || nuclear) {
        action.kind=nuclear ? WorldActionKind::Nuclear : battle ? WorldActionKind::Battle : WorldActionKind::Capture;
        action.visible=action.visible || human || (sea && defender && seesUnit(0,*defender));
        if (nuclear) {
            for (const auto& nearby:cities_) if (mapDistance(nearby.x,nearby.y,action.x,action.y)<=1) action.citiesBefore.push_back(nearby);
        } else if(city) action.citiesBefore.push_back(*city);
    }
    bool nuclearRoll=false;
    if (!moveUnit({Order::Move,id,dx,dy,confirmation},message,automated,&nuclearRoll)) return false;
    if ((battle || capture) && (message=="notice.audience_requested" || message=="notice.insufficient_movement")) return true;
    if (!battle && !capture && !nuclear) {
        const auto* after=unit(id);
        if (!after || (previous.front().x==after->x && previous.front().y==after->y)) return true;
        if (sea && seesUnit(0,*after)) action.visible=true;
        recordMove(action,previous);
        if (message=="notice.air_landed") action.event={message,{}};
    } else {
        for (const auto& before:previous) {
            const auto* after=unit(before.id);
            if (!after || !sameVisual(before,*after)) {action.before.push_back(before);if (after) action.after.push_back(*after);}
        }
        // A last-city loss may create a replacement settler. Include additions
        // in this same atomic delta so replay cannot show it before the loss.
        std::set<EntityId> previousIds;for(const auto& u:previous) previousIds.insert(u.id);
        for(const auto& after:units_) if(!previousIds.count(after.id)) action.after.push_back(after);
        // Both opponents must be present while the battle is shown, even if one
        // survived without a visual change (for example, an existing veteran).
        for (const auto& before:previous) if (before.id==id || (before.x==action.x && before.y==action.y)) {
            if (std::none_of(action.before.begin(),action.before.end(),[&](const Unit& u){return u.id==before.id;})) {
                action.before.push_back(before);if (const auto* after=unit(before.id)) action.after.push_back(*after);
            }
        }
        action.event=capture ? TurnEvent{"notice.rival_city_captured",noticeArguments_} :
            TurnEvent{"notice.rival_battle",{{"attacker",attackerType},{"defender",defenderType},{"winner",unit(id) ? attackerType : defenderType}}};
        if (battle) {
            action.attackerWon=nuclear ? nuclearRoll : unit(id)!=nullptr;
            const auto& winner=rules_.units[size_t(rules_.unit(action.attackerWon ? attackerType : defenderType))];
            const bool friendly=(action.attackerWon ? attackingOwner : defendingOwner)==0;
            action.battleCue=action.attackerWon && attackerType=="bomber" ? 4 :
                (winner.attack>4 || winner.defense>2 ? 2 : 0)+(friendly ? 0 : 1);
        }
        if (nuclear) {
            if (battle) {
                WorldAction opening;opening.actor=id;opening.x=action.x;opening.y=action.y;opening.dx=dx;opening.dy=dy;
                opening.kind=WorldActionKind::Battle;opening.visible=action.visible;
                opening.before=action.before;opening.after=opening.before;opening.attackerWon=nuclearRoll;opening.battleCue=action.battleCue;
                worldActions_.push_back(std::move(opening));
            }
            action.battleCue=5;
            action.event={"world.nuclear_strike",{},std::make_pair(action.x,action.y)};
            for (const auto& nearby:action.citiesBefore) if (const auto* after=cityAt(nearby.x,nearby.y)) action.citiesAfter.push_back(*after);
        } else if (!action.citiesBefore.empty()) {
            if (const auto* city=cityAt(action.x,action.y)) action.citiesAfter.push_back(*city);
            else {action.event.key=capture ? "notice.rival_city_razed" : "notice.rival_city_destroyed";action.event.arguments.emplace_back("city",action.citiesBefore.front().name);}
        }
        for (const auto& before:empire) {
            const auto* after=cityAt(before.x,before.y);
            if (after && (after->owner!=before.owner || after->buildings!=before.buildings || after->production!=before.production)) {
                action.citiesBefore.push_back(before);action.citiesAfter.push_back(*after);
            }
        }
        if(capture && human && std::any_of(action.event.arguments.begin(),action.event.arguments.end(),[](const auto& p){return p.first=="technology";}))
            action.event.key+="_technology";
        if (human && automated && !nuclear) turnEvents_.push_back(action.event);
    }
    worldActions_.push_back(std::move(action));return true;
}
}
