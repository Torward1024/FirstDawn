#include "Game.h"
#include "Research.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t add(uint64_t a,uint64_t b) {
    if (b>UINT64_MAX-a) throw std::runtime_error("Capture counter overflow");
    return a+b;
}
}
bool Game::canTakeTechnology(const std::string& id) const {
    const int index=rules_.technology(id);
    const auto nation=foreignKnowledge_.find(conquestOwner_);
    return index>=0 && nation!=foreignKnowledge_.end() && nation->second.count(id) &&
        !knows(id) && !rules_.technologies[size_t(index)].repeatable;
}
void Game::removeUnits(std::set<EntityId> lost,bool reportBattle) {
    // A lost transport takes the land units in its ocean stack; carriers also
    // take aircraft. Another ship in that stack does not rescue passengers.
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
    if (reportBattle) for (const auto& u:units_) if (lost.count(u.id)) {
        auto& count=combatLosses_[{u.owner,u.type}];
        count=add(count,1);
    }
    units_.erase(std::remove_if(units_.begin(),units_.end(),[&](const Unit& u){return lost.count(u.id)!=0;}),units_.end());
}
void Game::destroyCity(EntityId id) {
    const auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==id;});
    if (city==cities_.end()) throw std::runtime_error("Missing city during destruction");
    std::set<EntityId> lost;
    for (const auto& u:units_) if ((u.owner==city->owner && u.home==id) ||
        (u.x==city->x && u.y==city->y && rules_.units[size_t(u.type)].domain!=Domain::Land)) lost.insert(u.id);
    removeUnits(std::move(lost));
    for (const auto& b:city->buildings)
        if (rules_.buildings[size_t(rules_.building(b))].category=="wonder") builtWonders_.insert(b);
    auto& cell=tiles_[size_t(city->y)*rules_.width+city->x];
    cell.road=cell.railroad=cell.irrigation=cell.mine=cell.pollution=cell.fortress=false;
    recordCity(HistoryKind::Destroy,*city);
    forgetGarrisonRequest(*city);
    const int x=city->x,y=city->y;
    cities_.erase(city);
    updateHutSites(x,y,false);
    for (auto& c:cities_) c.tradeRoutes.erase(std::remove(c.tradeRoutes.begin(),c.tradeRoutes.end(),id),c.tradeRoutes.end());
    if (capital_==id) capital_=0;
    clampMovement();
}
bool Game::revoltCity(City& city,int owner,EntityId envoy,std::string& message) {
    std::vector<Unit> rebels;
    for (const auto& u:units_) if (u.owner==city.owner && mapDistance(city.x,city.y,u.x,u.y)<=1 &&
        ((city.x==u.x && city.y==u.y) || !cityAt(u.x,u.y))) rebels.push_back(u);
    std::sort(rebels.begin(),rebels.end(),[](const Unit& a,const Unit& b){return a.rosterSlot<b.rosterSlot;});
    for (const auto& rebel:rebels) if (unit(rebel.id)) convertUnit(rebel,owner,city.id);
    return occupyCity(envoy,city.id,0,message,owner);
}
bool Game::occupyCity(EntityId unitId,EntityId cityId,int cost,std::string& message,std::optional<int> rebelOwner) {
    const bool revolt=rebelOwner.has_value();
    auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==cityId;});
    auto mover=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==unitId;});
    if (city==cities_.end() || (mover==units_.end() && !revolt)) throw std::runtime_error("Missing capture participant");
    const int formerOwner=city->owner,captor=revolt ? *rebelOwner : mover->owner;
    if(formerOwner==captor) throw std::runtime_error("Friendly city occupation");
    const auto name=city->name;const auto location=std::make_pair(city->x,city->y);
    uint64_t total=0;
    const auto census=populationCensus_.find(formerOwner);
    if (census!=populationCensus_.end()) total=census->second;
    else for (const auto& c:cities_) if (c.owner==formerOwner) total=add(total,c.population);
    if (cityEffect(*city,"capital")) {
        if (const auto* ship=spacecraft(formerOwner);ship && !ship->parts.empty())
            turnEvents_.push_back({ship->launched ? "world.ship_returned" : "world.ship_cancelled",{{"civilization",participant(formerOwner) ? participant(formerOwner)->civilization : civilization_}}});
        spacecraft_.erase(formerOwner);
        if (!formerOwner) {spaceship_.fill(0);unfittedParts_.fill(0);spaceshipLanding_.reset();}
    }
    const auto moved=splitCapital(*city,captor);
    if (moved) {
        // The DOS census counts repeated farthest-city visits, even if that city already moved.
        total-=std::min(total,*moved);
        if (campaignTurns_) {populationCensus_[formerOwner]=total;populationCensus_[civilWars_.back().owner]=*moved;}
        mover=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==unitId;});
    }
    const auto parentIdentity=moved ? participant(formerOwner)->civilization : std::string{};
    const uint64_t gold=money(formerOwner);
    const uint64_t plunder=std::min(gold,cityTreasuryShare(*city,total));
    if (!formerOwner && surpriseAttacks_.count(captor) && !atPeace(captor,0)) {
        turnEvents_.push_back({"world.surprise_attack",{{"civilization",participant(captor)->civilization}},location});
        setRivalAccord(captor,0,false);
    }
    const bool band=captor==barbarianOwner();
    const bool sack=band && !revolt && rules_.units[size_t(mover->type)].attack<=rules_.raids.sackAttack;
    const uint64_t balance=band ? 0 : add(money(captor),plunder);
    if (!Limits::allows(limits_.money,balance)) {message="notice.money_limit";return false;}

    if (mover!=units_.end()) {
        enterStack(*mover,city->x,city->y);mover->transport=0;mover->moves=std::max(0,mover->moves-cost);mover->seenBy.clear();
    }
    if (!captor) money_=balance;else if (!band) foreignTreasuries_[captor]=balance;
    if(!formerOwner) money_-=plunder;
    else if(foreignTreasuries_.count(formerOwner)) foreignTreasuries_[formerOwner]=gold-plunder;
    if(capital_==cityId) capital_=0;
    city->shields=0;
    const std::vector<std::string>* keep=nullptr;
    if (!revolt && !sack) keep=&rules_.capture.buildingSurvivalGroups[size_t(random(int(rules_.capture.buildingSurvivalGroups.size())))];
    for (auto it=city->buildings.begin();it!=city->buildings.end();) {
        const auto& spec=rules_.buildings[size_t(rules_.building(*it))];
        const bool lost=keep ? std::find(keep->begin(),keep->end(),*it)==keep->end() :
            (*it=="palace" || *it=="temple" || *it=="courthouse" || *it=="cathedral");
        if (spec.category!="wonder" && lost) it=city->buildings.erase(it);
        else ++it;
    }
    city->walls=std::any_of(city->buildings.begin(),city->buildings.end(),[&](const std::string& id){return rules_.buildings[size_t(rules_.building(id))].walls;});
    const bool razed=sack || (!revolt && city->population<=rules_.capture.populationLoss);
    if (razed) destroyCity(cityId);
    else {
        clearSettlementSites(captor,city->x,city->y,rules_.rivalMissions.settlementClearRadius);
        city->population-=std::min(city->population-1,rules_.capture.populationLoss);
        city->technologyStolen=false;
        forgetGarrisonRequest(*city);
        city->owner=captor;city->celebrating=false;
        if (campaignTurns_ && (!formerOwner || !captor)) city->lastSeenPopulation=captor ? city->population : 0;
        recordCity(HistoryKind::Capture,*city);
        city->inheritedProduction=!captor && !canProduce(cityId,city->production);
        city->manualWorkers=false;city->workers.clear();city->specialistRoles.clear();
        city->disorderTurns=!captor && government()!="republic" && government()!="democracy" ? 1 : 0;
        std::set<EntityId> lost;
        for (const auto& u:units_) if (u.owner==formerOwner && u.home==cityId && (u.x!=city->x || u.y!=city->y)) lost.insert(u.id);
        removeUnits(std::move(lost));
    }
    std::string acquired;
    if(!captor && formerOwner!=barbarianOwner()) {
        conquestOwner_=formerOwner;
        if(std::none_of(rules_.technologies.begin(),rules_.technologies.end(),[&](const TechnologyRule& t){return canTakeTechnology(t.id);})) conquestOwner_=-1;
    } else if (captor && captor!=barbarianOwner()) {
        const auto* player=participant(captor);
        const int personality=player ? rules_.rivalResearch.personalities.at(player->civilization) : 0;
        const auto former=foreignKnowledge_.find(formerOwner);
        const int choice=formerOwner && former==foreignKnowledge_.end() ? -1 :
            selectCapturedAdvance(rules_,foreignKnowledge_[captor],formerOwner ? former->second : known_,personality);
        if(choice>=0) {acquired=rules_.technologies[size_t(choice)].id;discover(acquired,captor,formerOwner);(void)researchAdvanceCount(captor);}
        if(!razed) {
            city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==cityId;});
            city->production=rules_.economy.defaultProduction;
            chooseCityProduction(*city);
        }
    }
    checkRivalLoss(formerOwner,captor);
    clampMovement();normalizeWorkers();updateVision();if (unitId) scanCoast(unitId,true);
    const auto* player=participant(captor);
    noticeArguments_={{"city",name},{"gold",std::to_string(plunder)},{"civilization",captor==barbarianOwner() ? "barbarians" : player ? player->civilization : civilization_}};
    if(!formerOwner && !acquired.empty()) noticeArguments_.emplace_back("technology",acquired);
    if (campaignTurns_ && (!captor || !formerOwner || embassies_.count(formerOwner) || embassies_.count(captor)))
        turnEvents_.push_back({!captor || !formerOwner ? "world.occupation" : razed ? "world.city_sacked" : "world.city_taken",noticeArguments_,location});
    message=razed ? "notice.city_razed" : "notice.city_captured";
    if (moved) {
        const auto& war=civilWars_.back();
        noticeArguments_.emplace_back("parent_civilization",parentIdentity);
        noticeArguments_.emplace_back("rebel_civilization",war.civilization);
        message+="_civil_war";
        turnEvents_.push_back({"notice.civil_war",noticeArguments_});
    }
    return true;
}
} // namespace firstdawn
