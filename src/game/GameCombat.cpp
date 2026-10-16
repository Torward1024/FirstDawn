#include "Game.h"
#include <algorithm>
#include <set>

namespace firstdawn {
namespace {
uint64_t percent(uint64_t value,int factor) { return value*uint64_t(factor)/100; }
uint64_t veteran(const Rules& rules,const Unit& unit,uint64_t strength) {
    return unit.veteran ? percent(strength,effect(rules.policies,"veteran_percent")) : strength;
}
uint64_t selectionStrength(const Rules& rules,const Unit& unit,const TerrainRule& terrain) {
    const auto& spec=rules.units[size_t(unit.type)];
    // The executable chooses a defender before applying walls and fortresses.
    uint64_t strength=uint64_t(spec.defense)*16;
    if (spec.domain==Domain::Land) {
        strength=percent(strength*2,terrain.defensePercent);
        if (unit.activity==Activity::Fortified) strength=percent(strength,effect(rules.policies,"fortify_defense_percent"));
    }
    return veteran(rules,unit,strength);
}
uint64_t defenseStrength(const Rules& rules,const Unit& attacker,const Unit& defender,
                         const Tile& tile,const City* city) {
    const auto& a=rules.units[size_t(attacker.type)];
    const auto& d=rules.units[size_t(defender.type)];
    uint64_t strength=uint64_t(d.defense)*8;
    const auto landStrength=percent(strength,rules.terrains[size_t(tile.terrain)].defensePercent);
    if (d.domain==Domain::Land) {
        strength=landStrength;
        if (tile.fortress) strength=percent(strength,effect(rules.policies,"fortress_defense_percent"));
        else if (defender.activity==Activity::Fortified) strength=percent(strength,effect(rules.policies,"fortify_defense_percent"));
    }
    // Walls replace other protection, and also protect ships stationed in cities.
    if (city && city->walls && !a.ignoresWalls && d.domain!=Domain::Air)
        strength=percent(landStrength,effect(rules.policies,"walls_defense_percent"));
    return veteran(rules,defender,strength);
}
}
bool Game::attackUnit(EntityId attackerId,int x,int y,std::string& message) {
    auto fail=[&](const char* key){message=key;return false;};
    auto attacker=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==attackerId;});
    if (attacker==units_.end()) return fail("notice.no_unit");
    const auto& a=rules_.units[size_t(attacker->type)];
    const auto& target=*tile(x,y);
    const auto& terrain=rules_.terrains[size_t(target.terrain)];
    const auto* city=cityAt(x,y);
    if (a.ability=="nuclear") return fail("notice.nuclear_pending");
    if (a.ability=="diplomat") return fail("notice.diplomacy_pending");
    if (a.domain==Domain::Land && !rules_.terrains[size_t(tile(attacker->x,attacker->y)->terrain)].land)
        return fail("notice.no_amphibious_attack");
    if (a.submarine && terrain.land) return fail("notice.submarine_target");
    auto defender=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.owner!=attacker->owner && u.x==x && u.y==y;});
    if (defender==units_.end()) return fail("notice.no_combat_target");
    // Eligibility uses the encountered unit before selecting the best defender.
    if (!city && rules_.units[size_t(defender->type)].domain==Domain::Air && !a.interceptsAir)
        return fail("notice.needs_interceptor");
    // A lone unit, or a stack with no scored candidates, retains its first unit.
    uint64_t best=0;bool scored=false;
    for (auto it=units_.begin();it!=units_.end();++it) {
        if (it->owner==attacker->owner || it->x!=x || it->y!=y) continue;
        if (!terrain.land && rules_.units[size_t(it->type)].domain!=Domain::Sea) continue;
        const auto score=selectionStrength(rules_,*it,terrain);
        if (!scored || score>best) {defender=it;best=score;scored=true;}
    }

    uint64_t attack=veteran(rules_,*attacker,uint64_t(a.attack)*8);
    if (attacker->moves<3) attack=attack*uint64_t(attacker->moves)/3;
    const size_t difficulty=size_t(rules_.research.difficulty);
    if (!attacker->owner) attack=percent(attack,rules_.combat.humanAttackPercent[difficulty]);
    else if (!defender->owner) attack=percent(attack,rules_.combat.enemyAttackPercent[difficulty]);
    const auto defense=defenseStrength(rules_,*attacker,*defender,target,city);
    // Bounds from parsed rules fit uint64_t, including modded factors. Both draws
    // are consumed even with zero strength; equal rolls always favor the defender.
    const uint64_t defenseRoll=uint64_t(random(32768))*defense/32768;
    const uint64_t attackRoll=uint64_t(random(32768))*attack/32768;
    const bool won=attackRoll>defenseRoll;
    auto& winner=won ? *attacker : *defender;
    const bool promoted=random(100)>=100-rules_.combat.promotionPercent;
    winner.veteran=winner.veteran || promoted;
    const auto loserType=rules_.units[size_t(won ? defender->type : attacker->type)].id;
    std::set<EntityId> lost;
    if (won) {
        lost.insert(defender->id);
        if (rules_.combat.stackLoss && !city && !target.fortress)
            for (const auto& u:units_) if (u.owner==defender->owner && u.x==x && u.y==y) lost.insert(u.id);
        attacker->moves=a.attackExhaustsMovement ? 0 : std::max(0,attacker->moves-rules_.combat.movementCost);
    } else lost.insert(attacker->id);
    std::string destroyedCity;
    if (won && city && !city->walls && rules_.terrains[size_t(tile(attacker->x,attacker->y)->terrain)].land &&
        (city->owner!=0 || rules_.research.difficulty!=0)) {
        auto damaged=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==city->id;});
        --damaged->population;
        if (!damaged->population) {
            const EntityId id=damaged->id;const int owner=damaged->owner;
            destroyedCity=damaged->name;
            for (const auto& u:units_) if ((u.owner==owner && u.home==id) ||
                (u.x==x && u.y==y && rules_.units[size_t(u.type)].domain!=Domain::Land)) lost.insert(u.id);
            for (const auto& b:damaged->buildings)
                if (rules_.buildings[size_t(rules_.building(b))].category=="wonder") builtWonders_.insert(b);
            cities_.erase(damaged);
            for (auto& c:cities_) c.tradeRoutes.erase(std::remove(c.tradeRoutes.begin(),c.tradeRoutes.end(),id),c.tradeRoutes.end());
            if (capital_==id) capital_=0;
            auto& cell=tiles_[size_t(y)*rules_.width+x];
            cell.road=cell.railroad=cell.irrigation=cell.mine=cell.pollution=cell.fortress=false;
        }
    }
    // Native ships carry the land units in their ocean stack. A second transport
    // does not rescue that stack's passengers when a carrying ship is destroyed.
    for (const auto& ship:units_) if (lost.count(ship.id) && !rules_.terrains[size_t(tile(ship.x,ship.y)->terrain)].land) {
        const auto& vessel=rules_.units[size_t(ship.type)];
        for (const auto& u:units_) if (u.owner==ship.owner && u.x==ship.x && u.y==ship.y) {
            const auto domain=rules_.units[size_t(u.type)].domain;
            if ((vessel.capacity && domain==Domain::Land) || (vessel.carrier && domain==Domain::Air)) lost.insert(u.id);
        }
    }
    for (auto& u:units_) if (u.transport && lost.count(u.transport)) {
        if (rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) u.transport=0;
        else lost.insert(u.id);
    }
    units_.erase(std::remove_if(units_.begin(),units_.end(),[&](const Unit& u){return lost.count(u.id)!=0;}),units_.end());
    normalizeWorkers();updateVision();
    noticeArguments_={{"item",loserType},{"count",std::to_string(lost.size())}};
    message=won ? "notice.battle_won" : "notice.battle_lost";
    if (!destroyedCity.empty()) {message="notice.battle_city_destroyed";noticeArguments_.emplace_back("city",destroyedCity);}
    return true;
}
} // namespace firstdawn
