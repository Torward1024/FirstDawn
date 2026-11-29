#include "Game.h"
#include "UnitStack.h"
#include <algorithm>
#include <set>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t percent(uint64_t value,int factor) { return value*uint64_t(factor)/100; }
uint64_t veteran(const Rules& rules,const Unit& unit,uint64_t strength) {
    return unit.veteran ? percent(strength,effect(rules.policies,"veteran_percent")) : strength;
}
} // namespace
uint64_t Game::defenderScore(const Unit& unit,const Tile& tile) const {
    const auto& rules=rules_;const auto& terrain=rules.terrains[size_t(tile.terrain)];
    const auto& spec=rules.units[size_t(unit.type)];
    // The executable chooses a defender before applying walls and fortresses.
    uint64_t strength=uint64_t(spec.defense)*16;
    if (spec.domain==Domain::Land) {
        strength=percent(strength*2,terrain.defensePercent);
        if (unit.activity==Activity::Fortified) strength=percent(strength,effect(rules.policies,"fortify_defense_percent"));
    }
    return veteran(rules,unit,strength);
}
namespace {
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
const Unit* Game::stackDefender(const std::vector<const Unit*>& stack,const Tile& ground) const {
    if (stack.empty()) return nullptr;
    const Unit* best=nullptr;uint64_t value=0;
    for (size_t i=0;i<stack.size() && i<rules_.coastalSight.stackVisitLimit.value_or(UINT64_MAX);++i) {
        const auto& u=*stack[i];
        if (!rules_.terrains[size_t(ground.terrain)].land && rules_.units[size_t(u.type)].domain!=Domain::Sea) continue;
        const auto score=defenderScore(u,ground);
        if (!best || score>value) {best=&u;value=score;}
    }
    return best ? best : stack.front();
}
const Unit* Game::strongestDefender(const Unit& attacker,int x,int y) const {
    const auto* ground=tile(x,y);if (!ground) return nullptr;
    std::vector<const Unit*> stack;
    for (const auto& u:units_) if (u.owner!=attacker.owner && u.x==x && u.y==y) stack.push_back(&u);
    orderUnitStack(stack);
    return stackDefender(stack,*ground);
}
uint64_t Game::attackEstimate(const Unit& attacker,const Unit& defender) const {
    auto attack=veteran(rules_,attacker,uint64_t(rules_.units[size_t(attacker.type)].attack)*8);
    if (attacker.moves<3) attack=attack*uint64_t(attacker.moves)/3;
    const auto& ground=*tile(defender.x,defender.y);
    const auto defense=defenseStrength(rules_,attacker,defender,ground,cityAt(defender.x,defender.y));
    if (defense==UINT64_MAX || attack>UINT64_MAX/uint64_t(rules_.rivalAttack.estimateScale)) throw std::overflow_error("Attack estimate overflow");
    return attack*uint64_t(rules_.rivalAttack.estimateScale)/(defense+1);
}
bool Game::attackUnit(EntityId attackerId,int x,int y,std::string& message,bool* attackerWon) {
    auto fail=[&](const char* key){message=key;return false;};
    auto attacker=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==attackerId;});
    if (attacker==units_.end()) return fail("notice.no_unit");
    const auto& a=rules_.units[size_t(attacker->type)];
    const auto& target=*tile(x,y);
    const auto& terrain=rules_.terrains[size_t(target.terrain)];
    const auto* city=cityAt(x,y);
    if (a.ability=="diplomat") return fail("notice.diplomacy_pending");
    if (a.domain==Domain::Land && !rules_.terrains[size_t(tile(attacker->x,attacker->y)->terrain)].land)
        return fail("notice.no_amphibious_attack");
    if (a.submarine && terrain.land) return fail("notice.submarine_target");
    const auto* head=stackHeadAt(x,y);
    if (!head || head->owner==attacker->owner) return fail("notice.no_combat_target");
    // Eligibility uses the encountered unit before selecting the best defender.
    if (!city && rules_.units[size_t(head->type)].domain==Domain::Air && !a.interceptsAir)
        return fail("notice.needs_interceptor");
    // A lone unit, or a stack with no scored candidates, retains its first unit.
    const auto chosen=strongestDefender(*attacker,x,y)->id;
    auto defender=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==chosen;});

    const int defendingOwner=defender->owner;
    const bool raiding=attacker->owner==barbarianOwner();
    uint64_t attack=uint64_t(a.attack)*8;
    if (raiding) {
        attack=defender->owner ? attack/2 : attack*uint64_t(difficulty_+1)/4;
        if (city) {
            if (std::count_if(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==defender->owner;})==1) attack=0;
            else if (cityEffect(*city,"capital")) attack/=2;
        }
    }
    attack=veteran(rules_,*attacker,attack);
    if (attacker->moves<3) attack=attack*uint64_t(attacker->moves)/3;
    const size_t difficulty=size_t(difficulty_);
    if (!attacker->owner) attack=percent(attack,rules_.combat.humanAttackPercent[difficulty]);
    else if (!defender->owner) attack=percent(attack,rules_.combat.enemyAttackPercent[difficulty]);
    const auto defense=defenseStrength(rules_,*attacker,*defender,target,city);
    // Bounds from parsed rules fit uint64_t, including modded factors. Both draws
    // are consumed even with zero strength; equal rolls always favor the defender.
    const uint64_t defenseRoll=uint64_t(random(32768))*defense/32768;
    const uint64_t attackRoll=uint64_t(random(32768))*attack/32768;
    bool won=attackRoll>defenseRoll;
    if (won && raiding && city) {
        const uint64_t secondDefense=uint64_t(random(32768))*defense/32768;
        won=uint64_t(random(32768))*attack/32768>=secondDefense;
    }
    if (attackerWon) *attackerWon=won;
    if (!defender->owner && surpriseAttacks_.count(attacker->owner) && !atPeace(attacker->owner,0)) {
        turnEvents_.push_back({"world.surprise_attack",{{"civilization",participant(attacker->owner)->civilization}},std::make_pair(x,y)});
        setRivalAccord(attacker->owner,0,false);
    }
    if (!raiding && defender->owner!=barbarianOwner()) peaceTurns_=0;
    if (won && defender->owner==barbarianOwner() && rules_.units[size_t(defender->type)].ability=="diplomat") {
        const uint64_t reward=uint64_t(rules_.huts.leaderRansom),balance=money(attacker->owner);
        if (reward>UINT64_MAX-balance || !Limits::allows(limits_.money,balance+reward)) return fail("notice.money_limit");
        if (attacker->owner) foreignTreasuries_[attacker->owner]=balance+reward;
        else {money_=balance+reward;turnEvents_.push_back({"world.barbarian_ransom",{{"gold",std::to_string(reward)}},std::make_pair(x,y)});}
    }
    if (campaignCouncil() && !raiding && defender->owner!=barbarianOwner() && participant(attacker->owner) && participant(defender->owner)) {
        hostilities_[{attacker->owner,defender->owner}].battle=true;
        hostilities_[{defender->owner,attacker->owner}].battle=true;
    }
    if (a.ability=="nuclear") {
        return detonate(attackerId,x,y,message);
    }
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
    if (won && city && std::none_of(units_.begin(),units_.end(),[&](const Unit& other) {
            return other.id!=defender->id && other.owner==defender->owner && other.x==x && other.y==y;
        })) {
        for (auto& nearby:units_) if (nearby.owner && mapDistance(nearby.x,nearby.y,x,y)<=1) {
            if (nearby.activity==Activity::Sentry || nearby.activity==Activity::Fortified || nearby.activity==Activity::Working)
                nearby.moves=rules_.units[nearby.type].movement;
            cancelWork(nearby);nearby.goTo.reset();nearby.clearLandDestination();
        }
    }
    std::string destroyedCity;
    EntityId razed=0;int destroyedOwner=0;const int captor=attacker->owner;
    if (won && city && !city->walls && rules_.terrains[size_t(tile(attacker->x,attacker->y)->terrain)].land &&
        (city->owner!=0 || difficulty_!=0)) {
        auto damaged=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==city->id;});
        --damaged->population;
        if (!damaged->population) {razed=damaged->id;destroyedCity=damaged->name;destroyedOwner=damaged->owner;}
    }
    std::set<EntityId> before;for(const auto& u:units_) before.insert(u.id);
    removeUnits(std::move(lost),!captor || !defendingOwner);
    if (won && !terrain.land) resolveNavalReport(captor,x,y);
    if (razed) {destroyCity(razed);checkRivalLoss(destroyedOwner,captor);}
    normalizeWorkers();updateVision();
    for(const auto& u:units_) before.erase(u.id);
    noticeArguments_={{"item",loserType},{"count",std::to_string(before.size())}};
    if (before.size()>1 && won && !city && !target.fortress && (!captor || !defendingOwner))
        turnEvents_.push_back({"world.stack_destroyed",noticeArguments_,std::make_pair(x,y)});
    message=won ? "notice.battle_won" : "notice.battle_lost";
    if (!destroyedCity.empty()) {message="notice.battle_city_destroyed";noticeArguments_.emplace_back("city",destroyedCity);}
    return true;
}
} // namespace firstdawn
