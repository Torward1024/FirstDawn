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
    const auto current=generation(owner);
    return std::any_of(eliminations_.begin(),eliminations_.end(),[&](const auto& loss){return loss.owner==owner && loss.generation==current;});
}
bool Game::conquestReady() const {
    // DOS compares the surviving mask with the human bit plus bit zero.
    if (!barbarianSlotActive_) return false;
    bool rival=false;
    for(const auto& player:participants_) if(player.owner) {rival=true;if(!eliminated(player.owner)) return false;}
    return rival;
}
bool Game::humanDefeatReady() const {
    return std::none_of(cities_.begin(),cities_.end(),[](const City& c){return !c.owner;}) &&
        std::none_of(units_.begin(),units_.end(),[&](const Unit& u){return !u.owner && rules_.units[size_t(u.type)].foundCity;});
}
uint64_t Game::conquestScore() const {
    if (outcome_!=GameOutcome::Conquest || continuedAfterLimit_) return 0;
    const uint64_t lastOrder=eliminations_.back().turn;
    // DOS increments the round before the conquest-only total replaces the ordinary score.
    const uint64_t completed=lastOrder==UINT64_MAX ? lastOrder : lastOrder+1;
    return rules_.conquestVictory.score(completed,competition_-1);
}
std::optional<uint64_t> Game::finalScore() const {
    if (recordedScore_) return recordedScore_->total(rules_.civilizationScore);
    if (outcome_==GameOutcome::Conquest && !continuedAfterLimit_) return conquestScore();
    return std::nullopt;
}
const char* Game::outcomeName() const {
    switch (outcome_) {
        case GameOutcome::Defeat: return "defeat";
        case GameOutcome::Conquest: return "conquest";
        case GameOutcome::Retired: return "retired";
        case GameOutcome::YearLimit: return "year_limit";
        case GameOutcome::SpaceVictory: return "space_victory";
        case GameOutcome::SpaceLoss: return "space_loss";
        case GameOutcome::Ongoing: return "ongoing";
    }
    return "ongoing";
}
const char* Game::endingNotice() const {
    switch (outcome_) {
        case GameOutcome::Defeat: return "notice.game_over";
        case GameOutcome::Conquest: return "notice.world_conquered";
        case GameOutcome::Retired: return "retirement.voluntary";
        case GameOutcome::YearLimit: return "retirement.finished";
        case GameOutcome::SpaceVictory: return "ship.victory";
        case GameOutcome::SpaceLoss: return "ship.loss";
        case GameOutcome::Ongoing: if (spaceArrival_ && spaceArrival_->pending) return spaceArrival_->owner ? "ship.loss" : "ship.victory";
            return awaitingYearLimitChoice() ? "retirement.question" : "notice.await_orders";
    }
    return "notice.await_orders";
}
bool Game::canRetire() const {
    return rules_.retirement.voluntary && !tiles_.empty() && !gameOver() && !awaitingYearLimitChoice() &&
        !turnPending() && audience_.owner<0 && !governmentChoice_ && !conquestChoice();
}
void Game::checkRetirementDate() {
    const auto& p=rules_.retirement;
    if (!p.yearLimit || yearLimitTurn_) return;
    const int last=p.finalYear(difficulty_);
    if (!gameOver() && year_==last) {
        recordCivilizationScore();
        yearLimitTurn_=turn_;deadlinePending_=continuedAfterLimit_;
        turnEvents_.push_back({"retirement.question",{}});
    } else if (p.noticeYears && year_==int64_t(last)-p.noticeYears) {
        turnEvents_.push_back({"retirement.warning",{{"years",std::to_string(p.noticeYears)}}});
    }
}
void Game::finishConquestRound() {
    pendingTurn_={};
    // A mod may cap the playable clock. The result still uses the native scoring round.
    if (turn_==UINT64_MAX || !Limits::allows(limits_.turns,turn_+1)) return;
    ++turn_;
    advanceCalendar();
    checkRetirementDate();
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
    history_.events.push_back(historicalEvent(HistoryKind::Elimination,owner,
        unattributed ? std::string{} : participant(captor)->civilization));
    auto lossNotice=[&]() {
        TurnEvent event{unattributed ? "notice.civilization_collapsed" : "notice.civilization_eliminated",{{"civilization",previous}}};
        if(!unattributed) event.arguments.emplace_back("captor_civilization",participant(captor)->civilization);
        return event;
    };
    clearRivalSlot(owner);
    // Native initialization borrows knowledge before deciding whether to respawn.
    borrowReplacementKnowledge(owner);
    std::string reason;
    if(rules_.replacementSearch.enabled) {
        std::vector<int> terrain;for(const auto& t:tiles_) terrain.push_back(t.terrain);
        std::vector<std::array<int,2>> cities;for(const auto& c:cities_) cities.push_back({c.x,c.y});
        auto state=uint32_t(randomCounter_);
        const auto site=findReplacementSite(rules_,seed_,terrain,replacementSites_,cities,turn_,year_,state);
        randomCounter_=state;
        const bool used=replacementVariantUsed(owner,generation(owner),previous);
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
            addUnit(std::move(settler));
            replacements_.push_back({owner,captor,site.x,site.y,turn_,previous,player->civilization,generation(owner)});
            pendingElimination_={};(void)researchAdvanceCount(owner);updateVision();
            turnEvents_.push_back(lossNotice());
            return;
        }
        if(!late) reason=used ? "variant_used" : "no_site";
    }
    // Historical participants remain available for saved reports and names.
    eliminations_.push_back({owner,captor,turn_,reason,generation(owner)});pendingElimination_={};
    (void)researchAdvanceCount(owner);
    turnEvents_.push_back(lossNotice());
    updateVision();
    if (rules_.conquestVictory.enabled && conquestReady()) {
        outcome_=GameOutcome::Conquest;
        turnEvents_.push_back({endingNotice(),{}});
        if (!turnPending()) finishConquestRound();
    }
}
}
