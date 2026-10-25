#include "Finance.h"
#include "Game.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t add(uint64_t a,uint64_t b) {
    if (b>UINT64_MAX-a) throw std::runtime_error("Finance counter overflow");
    return a+b;
}
}
std::array<uint64_t,3> allocateTrade(uint64_t trade,uint64_t corruption,const std::array<int,3>& rates) {
    for (const auto rate:rates) if (rate<0 || rate>10) throw std::runtime_error("Invalid trade rate");
    if (rates[0]+rates[1]+rates[2]!=10 || corruption>trade) throw std::runtime_error("Invalid trade allocation");
    const uint64_t clean=trade-corruption;
    auto rounded=[&](int rate) {return (clean/10)*uint64_t(rate)+((clean%10)*uint64_t(rate)+5)/10;};
    const auto luxury=std::min(clean,rounded(rates[0]));
    const auto taxes=std::min(clean-luxury,rounded(rates[1]));
    return {luxury,taxes,clean-luxury-taxes};
}
uint64_t buildingMaintenance(const BuildingRule& building,int barracksExtra) {
    if (effect(building.effects,"maintenance_exempt")) return 0;
    if (barracksExtra<0) throw std::runtime_error("Invalid barracks maintenance");
    return add(building.upkeep,building.id=="barracks" ? uint64_t(barracksExtra) : 0);
}
CityFinances settleCityFinances(const Rules& rules,uint64_t treasury,uint64_t taxes,
                               const std::set<std::string>& buildings,bool anarchy,int barracksExtra) {
    CityFinances result{treasury,{}};
    if (anarchy) return result;
    result.treasury=add(treasury,taxes);
    // The catalog preserves native building order. An insolvent building clears
    // the shortfall, sells for its shield cost, and later buildings still charge.
    for (const auto& building:rules.buildings) if (buildings.count(building.id)) {
        const auto upkeep=buildingMaintenance(building,barracksExtra);
        if (result.treasury>=upkeep) result.treasury-=upkeep;
        else {result.treasury=building.cost;result.sold.push_back(building.id);}
    }
    return result;
}
uint64_t Game::money(int owner) const {
    if (!owner) return money_;
    const auto found=foreignTreasuries_.find(owner);
    return found==foreignTreasuries_.end() ? 0 : found->second;
}
BudgetSummary Game::budget(int owner,const std::array<int,3>* rates) const {
    if (rates) {
        allocateTrade(0,0,*rates);
        Game preview=*this;
        if (!owner) preview.tradeRates_=*rates;
        else preview.foreignEconomies_[owner]={government(owner),*rates};
        return preview.budget(owner);
    }
    BudgetSummary result;result.treasury=money(owner);
    const bool anarchy=effect(rules_.governments[size_t(rules_.government(government(owner)))].effects,"no_economy")!=0;
    const auto outputs=cityOutputs();
    for (size_t i=0;i<cities_.size();++i) if (cities_[i].owner==owner) {
        result.luxuries=add(result.luxuries,outputs[i].luxuries);
        if (anarchy) continue;
        result.taxes=add(result.taxes,outputs[i].taxes);
        result.science=add(result.science,outputs[i].science);
        for (const auto& id:cities_[i].buildings)
            result.upkeep=add(result.upkeep,buildingMaintenance(rules_.buildings[size_t(rules_.building(id))],technologyEffect("barracks_maintenance",owner)));
    }
    return result;
}
void Game::payCityFinances(City& city) {
    if (city.owner && !rules_.rivalFinances) return;
    const bool anarchy=effect(rules_.governments[size_t(rules_.government(government(city.owner)))].effects,"no_economy")!=0;
    const auto result=settleCityFinances(rules_,money(city.owner),anarchy ? 0 : cityOutput(city.id).taxes,
        city.buildings,anarchy,technologyEffect("barracks_maintenance",city.owner));
    if (city.owner) foreignTreasuries_[city.owner]=result.treasury;
    else money_=result.treasury;
    for (const auto& id:result.sold) {
        city.buildings.erase(id);
        if (!city.owner) turnEvents_.push_back({"notice.building_sold",{{"city",city.name},{"item",id},{"population",std::to_string(city.population)}}});
    }
    if (std::any_of(result.sold.begin(),result.sold.end(),[&](const std::string& id){return rules_.buildings[size_t(rules_.building(id))].walls;}))
        city.walls=std::any_of(city.buildings.begin(),city.buildings.end(),[&](const std::string& id){return rules_.buildings[size_t(rules_.building(id))].walls;});
}
}
