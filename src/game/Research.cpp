#include "Research.h"
#include "Game.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t add(uint64_t a,uint64_t b) {
    if (b>UINT64_MAX-a) throw std::runtime_error("Research counter overflow");
    return a+b;
}
uint64_t multiply(uint64_t a,uint64_t b) {
    if (b && a>UINT64_MAX/b) throw std::runtime_error("Research counter overflow");
    return a*b;
}
}
uint64_t rivalResearchCost(const RivalResearchRules& rules,uint64_t count,int difficulty,int catchup,int64_t year) {
    const auto factor=add(uint64_t(rules.costFactors.at(size_t(difficulty))),uint64_t(catchup));
    return multiply(add(multiply(count,factor),1),year<0 ? 1 : 2);
}
RivalScienceResult collectRivalScience(uint64_t progress,uint64_t science,int bonusPercent,bool anarchy,uint64_t cost) {
    if (!anarchy) {
        const auto bonus=add(multiply(science/100,uint64_t(bonusPercent)),multiply(science%100,uint64_t(bonusPercent))/100);
        progress=add(progress,add(science,bonus));
    }
    // The original clears the entire stock before attempting the weighted grant.
    return {progress>=cost ? 0 : progress,progress>=cost,progress};
}
int selectRivalAdvance(const Rules& rules,const std::set<std::string>& known,
    const std::set<std::string>& human,int personality,int difficulty,uint64_t turn,uint32_t& state,int omitWinner) {
    const auto& policy=rules.rivalResearch;
    auto random=[&](int range) {
        if (range<0) throw std::runtime_error("Invalid research random range");
        state=state*214013u+2531011u;
        return int(uint64_t((state>>16)&32767u)*uint64_t(range)/32768u);
    };
    int best=-1,winner=-1;
    for (const int index:rules.research.offerOrder) {
        if (index<0) continue;
        const auto& tech=rules.technologies.at(size_t(index));
        if (std::find(policy.excluded.begin(),policy.excluded.end(),tech.id)!=policy.excluded.end()) continue;
        if ((!tech.repeatable && known.count(tech.id)) ||
            !std::all_of(tech.required.begin(),tech.required.end(),[&](const auto& id){return known.count(id)!=0;})) continue;
        const auto& weights=policy.advanceWeights.at(tech.id);
        const int64_t weight=int64_t(weights[0])+int64_t(weights[1])*personality;
        if (weight<0 || weight>INT32_MAX/policy.randomMultiplier) throw std::runtime_error("Research random range overflow");
        const int score=random(int(weight*policy.randomMultiplier));
        if (score>best && index!=omitWinner) {best=score;winner=index;}
    }
    if (winner>=0 && turn && difficulty==policy.suppressionDifficulty) {
        const auto& tech=rules.technologies[size_t(winner)];
        if ((tech.repeatable || !human.count(tech.id)) && random(policy.suppressionRange)!=0) return -1;
    }
    return winner;
}
std::string Game::rollScienceAdvice(int omitWinner) {
    if (!rules_.rivalResearch.enabled) return {};
    uint32_t state=uint32_t(randomCounter_);
    const auto personality=rules_.rivalResearch.personalities.at(civilization_);
    const int recommended=selectRivalAdvance(rules_,known_,known_,personality,difficulty_,0,state,omitWinner);
    randomCounter_=state;
    return !difficulty_ && recommended>=0 ? rules_.technologies[size_t(recommended)].id : std::string{};
}
void Game::pauseForResearch(uint64_t nextSlot,std::vector<EntityId> grown,std::optional<std::string> advice) {
    researchDecision_=true;
    scienceResumeSlot_=nextSlot;
    growingDuringResearch_=std::move(grown);
    scienceRecommendation_=advice ? std::move(*advice) : rollScienceAdvice();
}
uint64_t Game::research(int owner) const {
    if (!owner) return research_;
    const auto found=foreignResearch_.find(owner);
    return found==foreignResearch_.end() ? 0 : found->second.progress;
}
int selectCapturedAdvance(const Rules& rules,const std::set<std::string>& known,
    const std::set<std::string>& former,int personality) {
    int winner=-1;int64_t best=-1;
    for(auto it=rules.research.offerOrder.rbegin();it!=rules.research.offerOrder.rend();++it) {
        if(*it<0) continue;
        const auto& tech=rules.technologies.at(size_t(*it));
        if(tech.repeatable || known.count(tech.id) || !former.count(tech.id)) continue;
        const auto& weights=rules.rivalResearch.advanceWeights.at(tech.id);
        const int64_t value=int64_t(weights[0])+int64_t(weights[1])*personality;
        if(value>best) {best=value;winner=*it;}
    }
    return winner;
}
void Game::collectRivalResearch(const City& city,uint64_t science) {
    if (!city.owner || !rules_.rivalResearch.enabled) return;
    const bool anarchy=effect(rules_.governments[size_t(rules_.government(government(city.owner)))].effects,"no_economy")!=0;
    auto& progress=foreignResearch_[city.owner].progress;
    const auto result=collectRivalScience(progress,science,cityEffect(city,"research_bonus_percent"),anarchy,researchCost(city.owner));
    if (!Limits::allows(limits_.research,result.collected)) throw ResearchLimitError{};
    progress=result.progress;
    if (!result.attempted) return;
    const auto* player=participant(city.owner);
    const int personality=player ? rules_.rivalResearch.personalities.at(player->civilization) : 0;
    uint32_t state=uint32_t(randomCounter_);
    const int index=selectRivalAdvance(rules_,foreignKnowledge_[city.owner],known_,personality,difficulty_,turn_,state);
    randomCounter_=state;
    if (index>=0) {
        discover(rules_.technologies[size_t(index)].id,city.owner);
        if (campaignTurns_ && rules_.rivalSelection.enabled)
            for (auto& own:cities_) if (own.owner==city.owner) chooseRivalProduction(own);
    }
}
}
