#include "Game.h"
#include "UnitStack.h"

#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
bool randomIdentity(int slot,int competition,const std::string& previous,const CivilWarRules& rules) {
    return previous.empty() || slot>competition || (slot%2!=0 && slot!=rules.unconditionalPairSlot);
}
}

size_t Game::generation(int owner) const {
    return size_t(std::count_if(civilWars_.begin(),civilWars_.end(),[&](const auto& war){return war.owner==owner;}));
}

const CivilWarSuccession* Game::succession(int owner,size_t index) const {
    if (index) for (const auto& war:civilWars_) if (war.owner==owner && --index==0) return &war;
    return nullptr;
}

bool Game::withinGeneration(int owner,size_t index,uint64_t turn) const {
    const auto* start=succession(owner,index);
    const auto* end=succession(owner,index+1);
    return (!index || (start && start->turn<=turn)) && (!end || (!end->previous.empty() && turn<=end->turn));
}

bool Game::replacementVariantUsed(int owner,size_t index,const std::string& identity) const {
    const auto* player=participant(owner);
    if (!player) return false;
    const auto& pair=rules_.competition.slots.at(size_t(player->slot-1));
    const auto original=std::find_if(replacements_.begin(),replacements_.end(),[&](const auto& r){return r.owner==owner && !r.generation;});
    const auto* first=succession(owner,1);
    bool high=(original!=replacements_.end() ? original->previous : first ? first->previous : identity)==pair[1];
    if (dosTribeFlags_) high=(*dosTribeFlags_&(1<<player->slot))!=0;
    // A random upper identity sets the original-variant bit. A paired toggle leaves it alone.
    for (const auto& war:civilWars_) {
        if (war.owner!=owner) continue;
        if (!index) break;
        if (randomIdentity(owner,competition_,war.previous,rules_.civilWar) && war.civilization==pair[1]) high=true;
        --index;
    }
    return (identity==pair[1])!=high;
}

void Game::readCivilWars(const scrp::JsonValue& root) {
    civilWars_.clear();
    if (root.contains("civil_wars")) {
        const auto& rows=root["civil_wars"];
        if (!rules_.civilWar.enabled || !rules_.generation.native || !rules_.powerStandings.enabled || !rows.isArray())
            throw std::runtime_error("Unavailable saved civil wars");
        for (const auto& row:rows.array) {
            CivilWarSuccession war;
            auto owner=[&](const char* field) {
                uint64_t n=0;
                if (row[field].type!=scrp::JsonValue::Type::Number || !scrp::Json::readUInt64(row[field],n) ||
                    !n || n>rules_.competition.slots.size() || !participant(int(n))) throw std::runtime_error("Invalid civil war owner");
                return int(n);
            };
            war.owner=owner("owner");war.parent=owner("parent");
            war.previous=row["previous"].asString();war.civilization=row["civilization"].asString();
            const auto& pair=rules_.competition.slots.at(size_t(war.owner-1));
            if (!row.isObject() || row.object.size()!=5 || war.parent==war.owner ||
                !scrp::Json::readUInt64(row["turn"],war.turn) || war.turn>turn_ || (!civilWars_.empty() && war.turn<civilWars_.back().turn) ||
                row["previous"].type!=scrp::JsonValue::Type::String || rules_.competition.slot(war.civilization)!=war.owner ||
                (!war.previous.empty() && rules_.competition.slot(war.previous)!=war.owner) ||
                (war.previous.empty() && generation(war.owner)) ||
                (!randomIdentity(war.owner,competition_,war.previous,rules_.civilWar) && war.civilization!=(war.previous==pair[0] ? pair[1] : pair[0])))
                throw std::runtime_error("Invalid civil war succession");
            civilWars_.push_back(std::move(war));
        }
    }
    size_t initialPlayers=0;
    for (const auto& player:participants_) {
        const auto* first=succession(player.owner,1);
        if ((first && first->previous.empty()) || (dosTribeFlags_ && player.slot>competition_)) continue;
        if (++initialPlayers>size_t(competition_) || (competition_>1 && player.slot>competition_))
            throw std::runtime_error("Invalid saved starting roster");
    }
    // The parent must already be on the roster when a previously vacant slot enters play.
    std::set<int> present;
    for (const auto& player:participants_) {
        const auto* first=succession(player.owner,1);
        if (!first || !first->previous.empty()) present.insert(player.owner);
    }
    for (const auto& war:civilWars_) {
        if (!present.count(war.parent)) throw std::runtime_error("Missing civil war parent");
        present.insert(war.owner);
    }
}

void Game::clearRivalSlot(int owner) {
    populationCensus_.erase(owner);
    for (auto it=combatLosses_.lower_bound({owner,0});it!=combatLosses_.end() && it->first.first==owner;)
        it=combatLosses_.erase(it);
    std::set<EntityId> removed;
    for (const auto& u:units_) if (u.owner==owner) removed.insert(u.id);
    removeUnits(std::move(removed));
    for (auto& u:units_) u.seenBy.erase(owner);
    foreignTreasuries_.erase(owner);foreignEconomies_.erase(owner);foreignResearch_.erase(owner);dosResearchAdjustment_.erase(owner);
    technologySources_.erase(owner);
    foreignKnowledge_.erase(owner);startingKnowledge_.erase(owner);rivalExploration_.erase(owner);
    rivalMissionRequests_.erase(owner);
    settlementSites_.erase(owner);
    for (auto it=dosForceAdjustment_.lower_bound({owner,0});it!=dosForceAdjustment_.end() && it->first.first==owner;)
        it=dosForceAdjustment_.erase(it);
    if (const auto* player=participant(owner)) {
        if (dosRegionPlans_) (*dosRegionPlans_)[player->slot]={};
        if (dosTroopCensus_) (*dosTroopCensus_)[player->slot]=0;
        if (dosMilitaryPower_) (*dosMilitaryPower_)[player->slot]=0;
    }
    embassies_.erase(owner);contacts_.erase(owner);nuclearWarnings_.erase(owner);surpriseAttacks_.erase(owner);spacecraft_.erase(owner);
    dosRivalTreaties_.erase(owner);
    for (auto it=hostilities_.begin();it!=hostilities_.end();) {
        if (it->first.first==owner || it->first.second==owner) it=hostilities_.erase(it);else ++it;
    }
    for (auto it=pairContacts_.begin();it!=pairContacts_.end();) {
        if (it->first.first==owner || it->first.second==owner) it=pairContacts_.erase(it); else ++it;
    }
    for (auto it=peaceTreaties_.begin();it!=peaceTreaties_.end();) {
        if (it->first.first==owner || it->first.second==owner) it=peaceTreaties_.erase(it); else ++it;
    }
    for (auto it=pendingTurn_.postures.begin();it!=pendingTurn_.postures.end();) {
        if (it->first.first==owner) it=pendingTurn_.postures.erase(it); else ++it;
    }
}

std::optional<uint64_t> Game::splitCapital(const City& capital,int captor) {
    if (!rules_.civilWar.enabled || !capitalLossEligible(capital)) return std::nullopt;
    const int parent=capital.owner;
    const auto plan=civilWarPlan(capital.id);
    const auto* human=participant(0);
    if (!plan || plan->anchor!=capital.id || (human && plan->rebelSlot==human->slot) || plan->rebelSlot==captor) {
        std::vector<CivilWarCity> remaining;
        for (const auto& city:cities_) if (city.owner==parent && city.id!=capital.id)
            remaining.push_back({city.id,city.planningSlot,city.population,city.x,city.y});
        const auto palace=fallbackPalace(rules_,std::move(remaining));
        for (auto& city:cities_) if (city.id==palace) {city.production="palace";city.inheritedProduction=true;}
        return std::nullopt;
    }

    const int rebel=plan->rebelSlot;
    const auto& pair=rules_.competition.slots.at(size_t(rebel-1));
    const auto* old=participant(rebel);
    const std::string previous=old ? old->civilization : std::string{};
    clearRivalSlot(rebel);
    borrowReplacementKnowledge(rebel);
    const bool upper=randomIdentity(rebel,competition_,previous,rules_.civilWar) ? random(2)==0 : previous==pair[0];
    civilWars_.push_back({parent,rebel,turn_,previous,pair[upper ? 1 : 0]});
    const auto& identity=civilWars_.back().civilization;

    const auto total=money(parent), share=total/uint64_t(rules_.civilWar.treasuryDivisor);
    foreignTreasuries_[parent]=total-share;
    foreignTreasuries_[rebel]=share;
    foreignEconomies_[rebel]={government(parent),rules_.civilWar.initialRates};
    // The initializer may pass borrowed discoveries to the Great Library. The
    // split then overwrites the successor's own knowledge and advance counter.
    technologySources_.erase(rebel);
    if (technologySources_.count(parent)) technologySources_[rebel]=technologySources_.at(parent);
    foreignKnowledge_.erase(rebel);
    if (foreignKnowledge_.count(parent)) foreignKnowledge_[rebel]=foreignKnowledge_.at(parent);
    if (startingKnowledge_.count(parent)) startingKnowledge_[rebel]=startingKnowledge_.at(parent);
    if (foreignResearch_.count(parent)) foreignResearch_[rebel]=foreignResearch_.at(parent);
    const std::set<EntityId> transferred(plan->rebelCities.begin(),plan->rebelCities.end());
    for (auto& city:cities_) {
        if (transferred.count(city.id)) {forgetGarrisonRequest(city);city.owner=rebel;city.celebrating=false;}
        if (city.id==plan->loyalPalace || city.id==plan->rebelPalace) {
            city.buildings.insert("palace");city.inheritedProduction=false;
        }
        if (city.id==plan->rebelPalace) {
            StartingCivilization successor{rebel,rebel,city.x,city.y,identity};
            auto slot=std::find_if(participants_.begin(),participants_.end(),[&](const auto& p){return p.slot==rebel;});
            if (slot!=participants_.end()) *slot=std::move(successor);
            else participants_.push_back(std::move(successor));
        }
    }
    divideCivilWarUnits(parent,rebel);
    for (const auto& city:cities_) if (transferred.count(city.id)) recordCity(HistoryKind::Transfer,city);
    return plan->movedPopulation;
}

void Game::divideCivilWarUnits(int parent,int rebel) {
    std::map<EntityId,int> homeOwners;
    for (const auto& c:cities_) homeOwners.emplace(c.id,c.owner);
    auto homeOwner=[&](EntityId home){return home ? homeOwners.at(home) : parent;};
    auto closestHome=[&](const Unit& u) -> EntityId {
        const City* nearest=nullptr;
        uint64_t minimum=UINT64_MAX;
        for (const auto& c:cities_) {
            const auto distance=civilWarDistance(rules_,u.x,u.y,c.x,c.y);
            if (distance<minimum || (distance==minimum && c.planningSlot<nearest->planningSlot)) {
                minimum=distance;nearest=&c;
            }
        }
        return nearest && nearest->owner==rebel ? nearest->id : 0;
    };
    std::map<std::pair<int,int>,std::vector<Unit*>> stacks;
    for (auto& u:units_) if (u.owner==parent) stacks[{u.x,u.y}].push_back(&u);
    std::map<EntityId,EntityId> changedIds;
    std::set<EntityId> lost;
    std::vector<std::vector<Unit*>*> ordered;
    for (auto& entry:stacks) {orderUnitStack(entry.second);ordered.push_back(&entry.second);}
    std::sort(ordered.begin(),ordered.end(),[](auto* a,auto* b){return a->front()->rosterSlot<b->front()->rosterSlot;});
    for (auto* group:ordered) {
        auto& stack=*group;
        const Unit leader=*stack.front();
        const auto* city=cityAt(leader.x,leader.y);
        const int side=city ? city->owner : homeOwner(leader.home);
        const bool atSea=!rules_.terrains[size_t(tile(leader.x,leader.y)->terrain)].land;
        bool loseLand=false,loseAir=false;
        std::optional<EntityId> localHome;
        for (auto* u:stack) {
            const auto& type=rules_.units[size_t(u->type)];
            if ((loseLand && type.domain==Domain::Land) || (loseAir && type.domain==Domain::Air)) {
                lost.insert(u->id);continue;
            }
            const bool matching=homeOwner(u->home)==side;
            if (side==parent && (!city || matching)) {
                if (!matching) u->home=leader.home;
                continue;
            }
            if (atSea) {
                // Removing a ship destroys passengers still on the old side.
                // Earlier members of this stack have already been reallocated.
                loseLand|=type.capacity>0;loseAir|=type.carrier;
            }
            // DOS removes and allocates a new unit. Fresh IDs also keep obsolete
            // military orders out of an in-progress rival turn after a reload.
            if (nextId_==UINT64_MAX) throw std::overflow_error("Civil war unit ID exhausted");
            const bool first=u->id==leader.id;
            const auto& flags=city ? *u : leader;
            const auto activity=flags.activity;
            const bool veteran=flags.veteran;
            changedIds.emplace(u->id,nextId_);
            u->rosterSlot=freeUnitSlot(side,u);
            u->id=nextId_++;u->owner=side;
            enterStack(*u,u->x,u->y);
            if (city) u->home=city->id;
            else if (first || !matching) u->home=leader.home;
            else {
                if (!localHome) localHome=closestHome(*u);
                u->home=*localHome;
            }
            const bool copyFlags=!city || matching;
            u->veteran=copyFlags && veteran;
            u->activity=copyFlags && (activity==Activity::Sentry || activity==Activity::Fortified) ? activity : Activity::Active;
            u->work=Work::None;u->workTerrain=-1;u->workRemaining=0;
            u->settlementHeading=u->landHeading=u->patrolHeading=-1;u->clearLandDestination();
            u->voyage.reset();u->navalStation.reset();u->followingReport=false;u->patrolStation.reset();u->seenBy.clear();
            u->goTo.reset();u->returningToBase=false;u->fuelCharged=false;
            u->fuel=std::max(0,type.fuel-1);
            u->moves=u->activity==Activity::Active ? unitMovement(*u) : 0;
        }
    }
    removeUnits(std::move(lost));
    for (auto& u:units_) if (const auto carrier=changedIds.find(u.transport);carrier!=changedIds.end()) u.transport=carrier->second;
}
} // namespace firstdawn
