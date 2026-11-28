#include "Game.h"
#include "Research.h"
#include <algorithm>

namespace firstdawn {
void Game::advanceDisasters() {
    const auto& p=rules_.disasters;
    if (p.outcomes.empty() || turn_<uint64_t(p.firstTurn)) return;
    uint64_t slots=uint64_t(p.citySlots);
    for (const auto& c:cities_) slots=std::max(slots,c.planningSlot+1);
    // DOS reuses the loop counter for the city draw. Only slot zero repeats it.
    uint64_t index;
    do {
        index=raidDraw(slots);
        auto town=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.planningSlot==index;});
        if (town!=cities_.end() && town->population>=uint64_t(p.minimumSize) &&
            std::count_if(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==town->owner;})>1)
            cityDisaster(*town,random(int(p.outcomes.size())));
    } while (!index && !gameOver());
}
void Game::cityDisaster(City& city,int kind) {
    const auto& disaster=rules_.disasters.outcomes.at(size_t(kind));
    auto near=[&](const std::string& terrain){
        const int id=rules_.terrain(terrain);
        for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
            const auto* t=tile(wrap(int64_t(city.x)+dx),city.y+dy);
            if (t && t->terrain==id) return true;
        }
        return false;
    };
    auto vulnerable=[&](const std::string& id) {
        const int index=rules_.building(id);if (index<0 || city.buildings.count(id)) return false;
        const auto& required=rules_.buildings[size_t(index)].required;
        return std::all_of(required.begin(),required.end(),[&](const auto& tech){return knows(tech,city.owner);});
    };
    const bool visible=!city.owner || exploredBy(0,city.x,city.y);
    TurnEvent report{"world.disaster_"+disaster,{{"city",city.name}},std::make_pair(city.x,city.y)};
    if (disaster=="earthquake" || disaster=="fire") {
        if (disaster=="earthquake" ? !near("hills") : !vulnerable("aqueduct")) return;
        const auto& list=rules_.specialMissions.sabotageTargets;
        // The eligibility mask covers the first sixteen slots, excluding the palace.
        if (list.size()<2 || std::none_of(list.begin()+1,list.begin()+std::min<size_t>(16,list.size()),
            [&](const auto& id){return city.buildings.count(id);})) return;
        size_t slot=0;
        do {slot=size_t(random(int(list.size())));} while (!slot || !city.buildings.count(list[slot]));
        const auto& id=list[slot];city.buildings.erase(id);
        if (rules_.buildings[size_t(rules_.building(id))].walls) city.walls=false;
        report.arguments.emplace_back("item",id);
    } else if (disaster=="plague" || disaster=="flood" || disaster=="volcano" || disaster=="famine") {
        if ((disaster=="plague" && (knows("medicine",city.owner) || !vulnerable("aqueduct"))) ||
            (disaster=="flood" && (!near("river") || !vulnerable("city_walls"))) ||
            (disaster=="volcano" && (!near("mountains") || !vulnerable("temple"))) ||
            (disaster=="famine" && !vulnerable("granary"))) return;
        city.population-=city.population/(disaster=="plague" || disaster=="flood" ? 4 : 3);
        if (disaster=="famine") city.food=city.foodDeficit=0;
    } else if (disaster=="piracy") {
        if (!near("ocean") || city.buildings.count("barracks")) return;
        city.food=city.foodDeficit=city.shields=0;
    } else {
        const auto out=cityOutput(city.id);
        if (out.happy>=out.unhappy) return;
        const std::array<std::string,3> names={"riot","corruption","scandal"};
        report.key="world.disaster_"+names[size_t(random(3))];
        std::string demand="lower_taxes";
        for (const auto& id:rules_.disasters.demands) if (!city.buildings.count(id) &&
            (id!="cathedral" || vulnerable(id))) {demand=id;break;}
        report.arguments.emplace_back("demand",demand);
        city.food=city.foodDeficit=city.shields=0;
        if (visible) turnEvents_.push_back(report);
        if (cityEffect(city,"capital") || std::count_if(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==city.owner;})<=3) return;
        int64_t best=4;const City* next=nullptr;
        for (uint64_t slot=0;;++slot) {
            const auto other=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.planningSlot==slot;});
            if (other==cities_.end() || other->id==city.id) break;
            const auto otherMood=cityOutput(other->id);if (otherMood.happy<=otherMood.unhappy) continue;
            const auto surplus=std::min<uint64_t>(otherMood.happy-otherMood.unhappy,uint64_t(INT64_MAX)/32);
            const auto weight=int64_t(surplus*32)/std::max(1,mapDistance(other->x,other->y,city.x,city.y));
            if (weight>best) {best=weight;next=&*other;}
        }
        if (next && next->owner!=city.owner) {
            std::string message;
            if (!revoltCity(city,next->owner,0,message)) throw TreasuryLimitError{};
        }
        return;
    }
    normalizeWorkers();
    if (visible) turnEvents_.push_back(std::move(report));
}
void Game::publishHistorian() {
    const auto& policy=rules_.campaignDifficulty;
    const auto interval=uint64_t(policy.historianInterval)+random(policy.historianIntervalRange);
    nextHistorianTurn_=turn_+std::min(interval,UINT64_MAX-turn_);
    const int category=random(5);
    TurnEvent publication{"world.historian",{{"category",std::to_string(category)},{"author",std::to_string(random(4))}}};
    std::vector<std::pair<uint64_t,int>> ranking;
    for (const auto& nation:participants_) if (!eliminated(nation.owner)) {
        const int owner=nation.owner;
        uint64_t score=0;
        auto add=[&](uint64_t amount){score+=std::min(amount,UINT64_MAX-score);};
        if (category==0) score=money(owner);
        else if (category==1) {
            for (const auto& unit:units_) if (unit.owner==owner && unit.type!=policy.excludedForceUnit) {
                const auto& spec=rules_.units.at(size_t(unit.type));add(uint64_t(spec.attack)+uint64_t(spec.defense));
            }
        } else if (category==2) {
            for (const auto& tech:rules_.technologies) if (!tech.repeatable && knows(tech.id,owner)) ++score;
        } else for (const auto& city:cities_) if (city.owner==owner) {
            if (category==4) add(city.population);
            else {
                const auto out=cityOutput(city.id);
                add(city.population-std::min(city.population,out.unhappy));add(out.happy);
            }
        }
        ranking.emplace_back(score,nation.slot);
    }
    std::sort(ranking.rbegin(),ranking.rend());
    for (size_t i=0;i<ranking.size();++i) {
        const int slot=ranking[i].second;
        const auto nation=std::find_if(participants_.begin(),participants_.end(),[&](const auto& p){return p.slot==slot;});
        if (!difficulty_ || !nation->owner || embassies_.count(nation->owner))
            publication.arguments.emplace_back("rank."+std::to_string(i+1),nation->civilization);
    }
    turnEvents_.push_back(std::move(publication));
}
void Game::reviewRivalGovernment(int owner,const GovernmentSurvey& survey) {
    const auto& p=rules_.campaignDifficulty;
    if (p.wonderDraws.empty() || !rules_.generation.native || !participant(owner) || owner==barbarianOwner() ||
        (turn_%uint64_t(p.governmentPeriod)+uint64_t(owner))%uint64_t(p.governmentPeriod)) return;
    const auto knowsForm=[&](size_t index) {
        const auto& techs=rules_.governments.at(size_t(rules_.government(p.governments[index]))).required;
        return std::all_of(techs.begin(),techs.end(),[&](const auto& tech){return knows(tech,owner);});
    };
    size_t choice;
    if (survey.support>0) choice=3;
    else if (survey.trade>=0 && knowsForm(0)) choice=0;
    else if (knowsForm(1) && std::count_if(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==owner;})>p.communistCityThreshold) choice=1;
    else if (knowsForm(2)) choice=2;
    else return;
    setRivalGovernment(owner,p.governments[choice]);
}
void Game::setRivalGovernment(int owner,const std::string& form) {
    // Callers may be re-announcing the government's current value.
    const std::string next=form;
    const bool changed=government(owner)!=next;
    auto rates=tradeRates(owner);
    const auto& forms=rules_.campaignDifficulty.governments;
    const int tier=next==forms[0] ? 4 : next==forms[1] ? 3 : next==forms[2] ? 2 : next==forms[3] ? 1 : 0;
    rates[1]=4-tier/2;
    rates[2]=std::min(rates[2],10-rates[1]);
    rates[0]=10-rates[2]-rates[1];
    auto& state=foreignEconomies_[owner];
    if (participant(owner) && embassies_.count(owner) && (changed || state.unrest)) {
        turnEvents_.push_back({state.unrest ? "world.foreign_government" : "world.foreign_revolt",
            {{"government",next},{"civilization",participant(owner)->civilization}}});
        state.unrest=!state.unrest;
    }
    state.government=next;state.rates=rates;
    if (changed) history_.events.push_back(historicalEvent(HistoryKind::Government,owner,next));
}

void Game::clearPeaceFrontier(int owner) {
    const auto& p=rules_.campaignDifficulty;
    if (p.wonderDraws.empty()) return;
    std::set<EntityId> lost;
    for (const auto& unit:units_) if (unit.owner==owner) {
        const auto* city=nearestCityBySlot(unit.x,unit.y);
        if (city && !city->owner && mapDistance(city->x,city->y,unit.x,unit.y)<=p.peaceRadius) lost.insert(unit.id);
    }
    if (!lost.empty()) removeUnits(std::move(lost));
}

bool Game::canExtendPalace(int section) const {
    if (section<1 || section>11 || section==8) return false;
    unsigned spent=0;
    for (int height:palaceHeights_) spent+=unsigned(std::max(0,height));
    if (spent>=palaceAwards_) return false;
    if (section>=9) return palaceHeights_[section]<3;
    return palaceHeights_[section]<4 && (palaceHeights_[section]>=0 || palaceHeights_[section-1]>0 || palaceHeights_[section+1]>0);
}

bool Game::extendPalace(int section,int style) {
    if (!canExtendPalace(section) || style<0 || style>(section<9 ? 2 : 0)) return false;
    palaceHeights_[section]=std::max(1,palaceHeights_[section]+1);
    palaceStyles_[section]=style;
    return true;
}

std::optional<std::pair<int,int>> Game::palaceSprite(int section) const {
    if (section<1 || section>7 || palaceHeights_[section]<=0) return std::nullopt;
    int shape=2;
    if (section<4) shape=section==1 || palaceHeights_[section-1]<0 ? 0 : 1;
    if (section>4) shape=section==7 || palaceHeights_[section+1]<0 ? 4 : 3;
    return std::make_pair(palaceStyles_[section],5*(palaceHeights_[section]-1)+shape);
}

void Game::evaluatePalaceAward() {
    const auto& p=rules_.campaignDifficulty;
    if (p.wonderDraws.empty() || !rules_.civilizationScore.enabled || continuedAfterLimit_ || !capital_) return;
    const auto palace=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==capital_ && !c.owner;});
    if (palace==cities_.end() || !cityEffect(*palace,"capital")) return;
    // The threshold is 1 + floor((7 - level) * n * (n + 1) / 4).
    if (palaceAwards_>=UINT64_MAX-1) return;
    uint64_t a=palaceAwards_+1,b=a+1,factor=uint64_t(p.palaceFactor-difficulty_);
    if (a%2==0) a/=2;else b/=2;
    if (a>UINT64_MAX/b) return;
    const uint64_t triangular=a*b;
    if (triangular/2>UINT64_MAX/factor) return;
    const auto base=(triangular/2)*factor,extra=(triangular%2)*factor/2;
    if (base>=UINT64_MAX-extra || calculateScore().total(rules_.civilizationScore)<base+extra+1) return;
    ++palaceAwards_;
    if (palaceAwards_<=37) turnEvents_.push_back({"world.palace_award",{}});
}

void Game::advanceRivalWonders() {
    const auto& p=rules_.campaignDifficulty;
    if (p.wonderDraws.empty()) return;
    uint64_t slots=uint64_t(p.citySlots);
    for (const auto& city:cities_) slots=std::max(slots,city.planningSlot+1);
    const auto eligible=[&](const BuildingRule& b,int owner){
        return std::all_of(b.required.begin(),b.required.end(),[&](const auto& tech){return knows(tech,owner);});
    };
    const auto force=[&](int owner) {
        uint64_t value=0;
        for (const auto& u:units_) if (u.owner==owner && u.type!=p.excludedForceUnit) {
            const auto& t=rules_.units.at(size_t(u.type));
            value+=uint64_t(t.attack)+uint64_t(t.defense);
        }
        return value;
    };
    for (int attempt=0;attempt<=difficulty_;++attempt) {
        const auto& draw=p.wonderDraws.at(size_t(random(int(p.wonderDraws.size()))));
        int chosen=draw.second;
        // The Chieftain gate reads the ordinary improvement at the same native index.
        if (!difficulty_ && !eligible(rules_.buildings[size_t(draw.first)],0)) continue;
        if (difficulty_<2 && std::any_of(cities_.begin(),cities_.end(),[&](const City& c){
            return !c.owner && c.production==rules_.buildings[size_t(chosen)].id;
        })) chosen=p.specialWonder;
        const auto slot=raidDraw(slots);
        auto site=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.planningSlot==slot;});
        if (site==cities_.end() || !site->owner || site->owner==barbarianOwner()) continue;
        const int owner=site->owner;
        const auto state=foreignEconomies_.find(owner);
        if (state!=foreignEconomies_.end() && state->second.unrest) continue;
        if (chosen==p.specialWonder && !knows(p.specialAdvance,owner)) continue;
        if (!attempt && knows(p.specialAdvance,owner) && !knows(p.specialAdvance) &&
            !builtWonders_.count(rules_.buildings[size_t(p.specialWonder)].id)) chosen=p.specialWonder;
        if (chosen==p.specialWonder && knows(p.specialAdvance) && force(owner)>force(0)) continue;
        const auto& b=rules_.buildings[size_t(chosen)];
        if (builtWonders_.count(b.id) || site->population<=b.cost/uint64_t(p.populationDivisor) || !eligible(b,owner)) continue;
        const uint64_t treasury=money(owner);
        foreignTreasuries_[owner]=treasury-std::min(treasury/uint64_t(p.treasuryDivisor),b.cost);
        site->shields=0;completeBuilding(*site,b);
        turnEvents_.push_back({"world.rival_wonder",{{"city",site->name},{"item",b.id}}});
        for (int grant=0;grant<effect(b.effects,"free_advances") && rules_.rivalResearch.enabled;++grant) {
            uint32_t state=uint32_t(randomCounter_);
            const auto* player=participant(owner);
            const int personality=player ? rules_.rivalResearch.personalities.at(player->civilization) : 0;
            const int index=selectRivalAdvance(rules_,foreignKnowledge_[owner],known_,personality,difficulty_,turn_,state);
            randomCounter_=state;
            if (index<0) continue;
            discover(rules_.technologies[size_t(index)].id,owner);
            if (rules_.rivalSelection.enabled) for (auto& c:cities_) if (c.owner==owner) chooseRivalProduction(c);
        }
        break;
    }
}
}
