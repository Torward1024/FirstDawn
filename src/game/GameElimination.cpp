#include "Game.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
bool permanentRivalLoss(const RivalEliminationRules& p,uint64_t turn,int difficulty,bool human,bool barbarian,bool hasCity) {
    if(difficulty<0 || difficulty>4 || p.lastRespawnBase<0 || p.difficultyStep<0 || p.difficultyStep>p.lastRespawnBase/4)
        throw std::invalid_argument("Invalid rival elimination gate");
    return !human && !barbarian && !hasCity && turn>uint64_t(p.lastRespawnBase-difficulty*p.difficultyStep);
}
bool Game::eliminated(int owner) const {
    return std::any_of(eliminations_.begin(),eliminations_.end(),[&](const CivilizationLoss& loss){return loss.owner==owner;});
}
bool Game::conquestReady() const {
    bool rival=false;
    for(const auto& player:participants_) if(player.owner) {rival=true;if(!eliminated(player.owner)) return false;}
    return rival;
}
bool Game::humanDefeatReady() const {
    return std::none_of(cities_.begin(),cities_.end(),[](const City& c){return !c.owner;}) &&
        std::none_of(units_.begin(),units_.end(),[&](const Unit& u){return !u.owner && rules_.units[size_t(u.type)].foundCity;});
}
void Game::checkRivalLoss(int owner,int captor) {
    const bool unattributed=captor==-1;
    if((unattributed && !rules_.civilizationLifecycle.nonMilitaryLoss) || captor<-1 ||
       !rules_.rivalElimination.enabled || !rules_.generation.native || !owner || !participant(owner) || (!unattributed && !participant(captor)) || eliminated(owner) ||
       std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==owner;})) return;
    const bool late=permanentRivalLoss(rules_.rivalElimination,turn_,difficulty_,false,false,false);
    if(!late && (!rules_.replacementSearch.enabled || !turn_)) return;
    if(!captor && conquestChoice()) {pendingElimination_={owner,captor};return;}
    const std::string previous=participant(owner)->civilization;
    auto lossNotice=[&]() {
        TurnEvent event{unattributed ? "notice.civilization_collapsed" : "notice.civilization_eliminated",{{"civilization",previous}}};
        if(!unattributed) event.arguments.emplace_back("captor_civilization",participant(captor)->civilization);
        return event;
    };
    std::set<EntityId> lost;for(const auto& u:units_) if(u.owner==owner) lost.insert(u.id);
    removeUnits(std::move(lost));
    foreignTreasuries_.erase(owner);foreignEconomies_.erase(owner);foreignResearch_.erase(owner);
    foreignKnowledge_.erase(owner);startingKnowledge_.erase(owner);rivalExploration_.erase(owner);
    embassies_.erase(owner);contacts_.erase(owner);
    for(auto it=peaceTreaties_.begin();it!=peaceTreaties_.end();) {
        if(it->first==owner || it->second==owner)it=peaceTreaties_.erase(it);else ++it;
    }
    for(auto it=pendingTurn_.postures.begin();it!=pendingTurn_.postures.end();) {
        if(it->first.first==owner)it=pendingTurn_.postures.erase(it);else ++it;
    }
    // Native initialization borrows knowledge before deciding whether to respawn.
    borrowReplacementKnowledge(owner);
    std::string reason;
    if(rules_.replacementSearch.enabled) {
        std::vector<int> terrain;for(const auto& t:tiles_) terrain.push_back(t.terrain);
        std::vector<std::array<int,2>> cities;for(const auto& c:cities_) cities.push_back({c.x,c.y});
        auto state=uint32_t(randomCounter_);
        const auto site=findReplacementSite(rules_,seed_,terrain,replacementSites_,cities,turn_,year_,state);
        randomCounter_=state;
        const bool used=std::any_of(replacements_.begin(),replacements_.end(),[&](const auto& r){return r.owner==owner;});
        if(!late && site.found && !used) {
            if(!Limits::allows(limits_.units,uint64_t(units_.size())+1) || !Limits::allows(limits_.money,rules_.replacementSearch.money) || nextId_==UINT64_MAX)
                throw std::runtime_error("Replacement exceeds limits.json or entity ids");
            auto player=std::find_if(participants_.begin(),participants_.end(),[&](const auto& p){return p.owner==owner;});
            const auto& pair=rules_.competition.slots.at(size_t(player->slot-1));
            player->civilization=pair[previous==pair[0] ? 1 : 0];player->x=site.x;player->y=site.y;
            const auto finance=startingFinances(rules_,difficulty_,false,player->civilization);
            foreignTreasuries_[owner]=rules_.replacementSearch.money;
            foreignEconomies_[owner]={rules_.defaultGovernment,finance.rates};
            // The successful initializer overwrites the counter with one. Borrowed
            // advances are now the new civilization's count-exempt initial package.
            if(foreignKnowledge_.count(owner)) startingKnowledge_[owner]=foreignKnowledge_.at(owner);
            const int type=rules_.unit(rules_.source["start_unit"].asString());
            Unit settler;settler.id=nextId_++;settler.type=type;settler.owner=owner;
            settler.x=site.x;settler.y=site.y;settler.moves=unitMovement(settler);settler.fuel=rules_.units.at(size_t(type)).fuel;
            units_.push_back(settler);
            replacements_.push_back({owner,captor,site.x,site.y,turn_,previous,player->civilization});
            pendingElimination_={};(void)researchAdvanceCount(owner);updateVision();
            turnEvents_.push_back(lossNotice());
            return;
        }
        if(!late) reason=used ? "variant_used" : "no_site";
    }
    // Historical participants remain available for saved reports and names.
    eliminations_.push_back({owner,captor,turn_,reason});pendingElimination_={};
    (void)researchAdvanceCount(owner);
    turnEvents_.push_back(lossNotice());
    updateVision();
}
}
