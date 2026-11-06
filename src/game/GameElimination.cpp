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
void Game::checkRivalLoss(int owner,int captor) {
    if(!rules_.rivalElimination.enabled || !rules_.generation.native || !owner || !participant(owner) || !participant(captor) || eliminated(owner) ||
       !permanentRivalLoss(rules_.rivalElimination,turn_,difficulty_,false,false,
            std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==owner;}))) return;
    if(!captor && conquestChoice()) {pendingElimination_={owner,captor};return;}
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
    // Historical participants remain available for saved reports and names.
    eliminations_.push_back({owner,captor,turn_});pendingElimination_={};
    (void)researchAdvanceCount(owner);
    turnEvents_.push_back({"notice.civilization_eliminated",{{"civilization",participant(owner)->civilization},
        {"captor_civilization",participant(captor) ? participant(captor)->civilization : civilization_}}});
    updateVision();
}
}
