#include "NavalPatrol.h"
#include "Game.h"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace firstdawn {
bool adjacentNavalContact(const Game& game,const Unit& ship) {
    const auto& rules=game.rules();
    const bool land=rules.terrains[size_t(game.tile(ship.x,ship.y)->terrain)].land;
    return std::any_of(game.units().begin(),game.units().end(),[&](const Unit& other){
        if (other.owner==ship.owner || other.transport || std::abs(ship.y-other.y)>1) return false;
        int dx=std::abs(ship.x-other.x);
        if (rules.wrapX) dx=std::min(dx,rules.width-dx);
        return dx<=1 && (dx || ship.y!=other.y) && game.seesUnit(ship.owner,other) &&
            rules.terrains[size_t(game.tile(other.x,other.y)->terrain)].land==land;
    });
}

std::optional<std::pair<int,int>> sampleNavalFrontier(const Rules& rules,int x,int y,
    const std::function<int(int)>& draw,const std::function<bool(int,int)>& uncolonizedLand) {
    const auto& policy=rules.navalPatrol;
    const auto& directions=rules.rivalOpening.directions;
    for (int radius=policy.firstRadius;radius<=policy.lastRadius;++radius) {
        // Entry zero in the original nine-way draw samples the ship's own square.
        const int roll=draw(int(directions.size())+1);
        const auto offset=roll ? directions.at(size_t(roll-1)) : std::pair<int,int>{0,0};
        int64_t column=int64_t(x)+int64_t(offset.first)*radius;
        const int64_t row=int64_t(y)+int64_t(offset.second)*radius;
        if (rules.wrapX) column=(column%rules.width+rules.width)%rules.width;
        if (column<0 || column>=rules.width || row<policy.polarMargin || row>=rules.height-policy.polarMargin) continue;
        if (uncolonizedLand(int(column),int(row))) return std::make_pair(int(column),int(row));
    }
    return {};
}

int64_t navalPatrolScore(const RivalLandRules& p,const SettlementRoam& vicinity,bool seaOrObserved,
    bool friendly,int terrainDefense,int roll,int direction,int heading) {
    int64_t score=roll+settlementRoamScore(p,vicinity,direction,heading);
    if (!seaOrObserved) score-=int64_t(p.defenseTerrainPenalty)*terrainDefense;
    else if (!friendly) score+=int64_t(p.terrainDefenseWeight)*terrainDefense;
    return score;
}

int Game::localPatrolDirection(const Unit& ship) {
    const auto& policy=rules_.rivalLand;
    const auto& directions=rules_.rivalOpening.directions;
    auto cell=[&](int x,int y){return size_t(y)*rules_.width+x;};
    const auto known=rivalExploration_.find(ship.owner);
    const auto origin=cell(ship.x,ship.y);
    const bool seaOrObserved=!rules_.terrains[size_t(tiles_[origin].terrain)].land ||
        (rules_.coastalSight.enabled ? !ship.seenBy.empty() :
            tiles_[origin].explored || std::any_of(rivalExploration_.begin(),rivalExploration_.end(),[&](const auto& owner){
                return owner.first!=ship.owner && owner.second.count(origin);
            }));
    std::unordered_map<size_t,size_t> friendly;
    std::unordered_set<size_t> foreign,sectors;
    const bool danger=adjacentNavalContact(*this,ship);
    for (const auto& unit:units_) {
        const auto position=cell(unit.x,unit.y);
        if (unit.owner==ship.owner) {
            ++friendly[position];sectors.insert(cell(unit.x/policy.sector,unit.y/policy.sector));
        } else {
            int dx=std::abs(ship.x-unit.x);
            if (rules_.wrapX) dx=std::min(dx,rules_.width-dx);
            const int distance=std::max(dx,std::abs(ship.y-unit.y));
            if (distance<=policy.lookahead+1 && seesUnit(ship.owner,unit)) {
                foreign.insert(position);
            }
        }
    }
    const auto& spec=rules_.units[size_t(ship.type)];
    int winner=-1;int64_t best=INT64_MIN;
    for (size_t i=0;i<directions.size();++i) {
        const auto [dx,dy]=directions[i];
        const int x=wrap(int64_t(ship.x)+dx),y=ship.y+dy;
        const auto* target=tile(x,y);
        if (!target || rules_.terrains[size_t(target->terrain)].land || foreign.count(cell(x,y))) continue;
        const auto stack=friendly.find(cell(x,y));
        if (stack!=friendly.end() && stack->second>=size_t(policy.stackLimit)) continue;
        SettlementRoam vicinity;
        if (stack!=friendly.end()) vicinity.friendlyPenalty=spec.defense;
        if (!danger) {
            const int64_t fx=int64_t(ship.x)+int64_t(dx)*policy.lookahead,fy=int64_t(ship.y)+int64_t(dy)*policy.lookahead;
            if (fx>=0 && fx<rules_.width && fy>=0 && fy<rules_.height)
                vicinity.emptyAhead=rules_.terrains[size_t(tiles_[cell(int(fx),int(fy))].terrain)].land &&
                    !sectors.count(cell(int(fx)/policy.sector,int(fy)/policy.sector));
            for (const auto& offset:directions) {
                const int tx=wrap(fx+offset.first);
                const int64_t ty=fy+offset.second;
                if (tx<0 || tx>=rules_.width || ty<0 || ty>=rules_.height) continue;
                const auto next=cell(tx,int(ty));
                if (known==rivalExploration_.end() || !known->second.count(next)) ++vicinity.unseen;
                if (friendly.count(next) || foreign.count(next)) ++vicinity.occupied;
            }
        }
        const int defense=rules_.terrains[size_t(target->terrain)].defensePercent/policy.terrainDefenseUnit;
        const int roll=random(seaOrObserved ? policy.randomBound : policy.unseenRandomBound);
        const auto score=navalPatrolScore(policy,vicinity,seaOrObserved,stack!=friendly.end(),defense,roll,
            int(i),danger ? -1 : ship.patrolHeading);
        if (score>best) {best=score;winner=int(i);}
    }
    return winner;
}
}
