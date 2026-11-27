#include "CoastalSight.h"
#include "Game.h"
#include "UnitStack.h"

namespace firstdawn {
bool coastalCitySees(const UnitRule& mover,int distance,bool human,bool explored) {
    return (distance==1 && mover.domain==Domain::Land) || (distance==2 && human && explored);
}
CoastContact coastalContact(const UnitRule& mover,CoastSquare from,const UnitRule& other,CoastSquare to,
    int distance,bool peace) {
    if (distance==1) return {!to.city,!from.city,to.water && !peace,false};
    if (distance!=2) return {};
    const bool outward=mover.extendedLookout && !other.submarine && (mover.domain!=Domain::Sea || to.water);
    const bool inward=other.extendedLookout && !mover.submarine && (other.domain!=Domain::Sea || from.water);
    return {outward && !to.city,inward && !from.city,
        outward && to.water && !peace,inward && to.water && !peace,inward};
}

bool Game::seesUnit(int owner,const Unit& target) const {
    if (owner==target.owner) return true;
    if (target.transport) return false;
    const auto& spec=rules_.units[size_t(target.type)];
    if (rules_.coastalSight.enabled && (spec.domain==Domain::Sea || !rules_.terrains[size_t(tile(target.x,target.y)->terrain)].land)) {
        const auto* head=stackHeadAt(target.x,target.y);
        return head && head->seenBy.count(owner)!=0;
    }
    return observes(owner,target.x,target.y) || (target.owner==barbarianOwner() && target.seenBy.count(owner));
}

void Game::scanCoast(EntityId mover,bool activeScan) {
    if (!rules_.coastalSight.enabled) return;
    auto index=[&](int x,int y){return size_t(y)*rules_.width+x;};
    const auto stacks=groupUnitStacks(units_,rules_.width);
    std::unordered_map<size_t,int> ports;
    for (const auto& c:cities_) ports.emplace(index(c.x,c.y),c.owner);
    auto report=[&](int owner,int x,int y){
        if (activeScan && owner && rules_.rivalMissions.enabled && rules_.rivalFleet.enabled && participant(owner))
            insertLandMission(rules_.rivalMissions,rivalMissionRequests_[owner],{x,y,0,3,rules_.coastalSight.reportPriority,0,0,false,true});
    };
    auto scan=[&](Unit& u){
        if (u.transport) return;
        const auto start=index(u.x,u.y);
        const auto& spec=rules_.units[size_t(u.type)];
        const CoastSquare from{!rules_.terrains[size_t(tiles_[start].terrain)].land,ports.count(start)!=0};
        auto visit=[&](const std::pair<int,int>& delta,int distance){
            const int x=wrap(int64_t(u.x)+delta.first),y=u.y+delta.second;
            const auto* ground=tile(x,y);
            if (!ground) return;
            int dx=std::abs(x-u.x);if (rules_.wrapX) dx=std::min(dx,rules_.width-dx);
            if (std::max(dx,std::abs(y-u.y))!=distance) return;
            const auto cell=index(x,y);const auto port=ports.find(cell);
            const CoastSquare to{!rules_.terrains[size_t(ground->terrain)].land,port!=ports.end()};
            if (to.city && u.owner!=port->second && coastalCitySees(spec,distance,!port->second,tiles_[start].explored))
                u.seenBy.insert(port->second);
            const auto found=stacks.find(cell);
            if (found==stacks.end() || found->second.front()->owner==u.owner) return;
            const auto& stack=found->second;
            auto& other=*stack.front();
            const auto contact=coastalContact(spec,from,rules_.units[size_t(other.type)],to,distance,atPeace(u.owner,other.owner));
            if (activeScan && distance==1) {
                for (size_t i=0;i<stack.size() && i<rules_.coastalSight.stackVisitLimit.value_or(UINT64_MAX);++i) {
                    auto& guard=*stack[i];
                    if (guard.activity==Activity::Sentry && (!to.water || rules_.units[size_t(guard.type)].domain!=Domain::Land))
                        guard.activity=Activity::Active;
                }
            } else if (activeScan && contact.lookoutAlert && other.activity==Activity::Sentry) other.activity=Activity::Active;
            if (contact.seesOther) other.seenBy.insert(u.owner);
            if (contact.seenByOther) u.seenBy.insert(other.owner);
            if (contact.reportOther) report(u.owner,x,y);
            if (contact.reportMover && from.water) report(other.owner,u.x,u.y);
        };
        for (const auto& d:rules_.rivalOpening.directions) visit(d,1);
        for (const auto& d:rules_.coastalSight.outerRing) visit(d,2);
    };
    if (!mover) {for (auto& u:units_) scan(u);}
    else if (auto* u=editableUnit(mover)) scan(*u);
}

void Game::resolveNavalReport(int owner,int x,int y) {
    if (!owner || !rules_.coastalSight.enabled || !rules_.improvedRivalRoutes) return;
    if (std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner!=owner && u.x==x && u.y==y && !u.transport;})) return;
    auto group=rivalMissionRequests_.find(owner);
    if (group!=rivalMissionRequests_.end()) {
        auto& tasks=group->second;
        tasks.erase(std::remove_if(tasks.begin(),tasks.end(),[&](const LandMission& t){return t.sighting && t.x==x && t.y==y;}),tasks.end());
        if (tasks.empty()) rivalMissionRequests_.erase(group);
    }
    for (auto& u:units_) if (u.owner==owner && u.followingReport && u.navalStation==std::make_pair(x,y)) {
        u.navalStation.reset();u.followingReport=false;
    }
}
}
