#include "Game.h"
#include <algorithm>

namespace firstdawn {
bool Game::avoidsAnarchy() const {
    return std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return !c.owner && cityEffect(c,"no_anarchy");});
}
uint64_t Game::anarchyTurns() const {
    if (!revolutionActive_ || governmentChoice_) return 0;
    const auto period=uint64_t(rules_.governmentTransition.period);
    const auto untilBoundary=period-turn_%period;
    if (avoidsAnarchy()) return overthrowDelay_ && untilBoundary==1 ? 2 : 1;
    return untilBoundary+(overthrowDelay_ ? period : 0);
}
std::vector<std::string> Game::governmentChoices() const {
    std::vector<std::string> choices;
    for (const auto& g:rules_.governments)
        if (g.id!=rules_.governmentTransition.anarchy && canGovern(g.id)) choices.push_back(g.id);
    return choices;
}
void Game::advanceGovernment() {
    if (!revolutionActive_ || governmentChoice_) return;
    const bool boundary=turn_%uint64_t(rules_.governmentTransition.period)==0;
    if (boundary && overthrowDelay_) {
        overthrowDelay_=false;
        return;
    }
    if (boundary || avoidsAnarchy()) {
        overthrowDelay_=false;
        governmentChoice_=true;
        turnEvents_.push_back({"notice.choose_government",{}});
    }
}
void Game::clearGovernmentGrudges(int owner) {
    for (auto& [pair,state]:hostilities_) if (pair.first==owner) state.grudge=false;
}
bool Game::changeGovernment(const Command& command,std::string& message) {
    auto fail=[&](const char* key){message=key;return false;};
    if (!rules_.governmentTransition.enabled) return fail("notice.unsupported_order");
    if (command.name=="revolution") {
        if (revolutionActive_) return fail("notice.revolution_active");
        const bool ready=avoidsAnarchy();
        revolutionActive_=true;government_=rules_.governmentTransition.anarchy;governmentChoice_=ready;
        if (campaignTurns_) turnEvents_.push_back({"world.revolution",{{"civilization",civilization_}}});
        message=governmentChoice_ ? "notice.choose_government" : "notice.revolution_started";return true;
    }
    if (!governmentChoice_) return fail("notice.government_not_ready");
    const auto choices=governmentChoices();
    if (std::find(choices.begin(),choices.end(),command.name)==choices.end()) return fail("notice.invalid_government");
    government_=command.name;revolutionActive_=governmentChoice_=overthrowDelay_=false;
    clearGovernmentGrudges(0);
    history_.events.push_back(historicalEvent(HistoryKind::Government,0,government_));
    if (campaignTurns_) turnEvents_.push_back({"world.new_cabinet",{{"nation",civilization_},{"government",government_}}});
    noticeArguments_={{"government",government_}};message="notice.government_changed";return true;
}
} // namespace firstdawn
