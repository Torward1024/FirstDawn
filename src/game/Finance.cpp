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
uint64_t multiply(uint64_t a,uint64_t b) {
    if (b && a>UINT64_MAX/b) throw std::runtime_error("Purchase price overflow");
    return a*b;
}
}
uint64_t productionPurchaseCost(const Rules& rules,const std::string& id,uint64_t shields) {
    const auto* product=rules.product(id);
    if (!product) throw std::runtime_error("Unknown purchase product");
    const auto& p=rules.purchase;
    if (p.unitLinear<1 || p.unitDivisor<1 || p.unitDivisor>10000 || p.building<1 || p.wonder<1 || p.spaceship<1 || p.empty<1)
        throw std::runtime_error("Invalid purchase coefficients");
    const uint64_t remaining=product->cost>shields ? product->cost-shields : 0;
    uint64_t price;
    if (rules.unit(id)>=0) {
        const auto divisor=uint64_t(p.unitDivisor);
        // Splitting before multiplication avoids overflowing a representable price.
        const auto quadratic=add(multiply(remaining/divisor,remaining),multiply(remaining%divisor,remaining)/divisor);
        price=add(multiply(remaining,uint64_t(p.unitLinear)),quadratic);
    } else {
        const auto& category=rules.buildings[size_t(rules.building(id))].category;
        price=multiply(remaining,uint64_t(category=="wonder" ? p.wonder : category=="spaceship" ? p.spaceship : p.building));
    }
    return shields ? price : multiply(price,uint64_t(p.empty));
}
PurchaseQuote Game::purchaseQuote(EntityId city) const {
    PurchaseQuote quote;
    const auto c=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==city;});
    if (!rules_.purchase.enabled) quote.reason="notice.purchase_disabled";
    else if (c==cities_.end() || c->owner) quote.reason="notice.unknown_city";
    else if (!canProduce(city,c->production)) quote.reason="notice.invalid_production";
    else {
        try {
            quote.cost=productionPurchaseCost(rules_,c->production,c->shields);quote.priced=true;
            if (rules_.purchase.blockUnitsInDisorder && rules_.unit(c->production)>=0 && cityOutput(city).disorder)
                quote.reason="notice.purchase_disorder";
            else if (quote.cost>money_) quote.reason="notice.purchase_funds";
        } catch (const std::exception&) {quote.reason="notice.economy_overflow";quote.priced=false;}
    }
    return quote;
}
uint64_t buildingSaleValue(const Rules& rules,const std::string& id) {
    const int index=rules.building(id);
    if (index<0) throw std::runtime_error("Unknown sale building");
    const auto cost=rules.buildings[size_t(index)].cost;
    const auto percent=uint64_t(rules.buildingSale.refundPercent);
    return add(multiply(cost/100,percent),multiply(cost%100,percent)/100);
}
SaleQuote Game::saleQuote(EntityId city,const std::string& id) const {
    SaleQuote quote;
    const auto c=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==city;});
    const int index=rules_.building(id);
    if (!rules_.buildingSale.enabled) quote.reason="notice.sale_disabled";
    else if (c==cities_.end() || c->owner) quote.reason="notice.unknown_city";
    else if (index<0 || !c->buildings.count(id)) quote.reason="notice.sale_missing";
    else if (!rules_.buildingSale.categories.count(rules_.buildings[size_t(index)].category)) quote.reason="notice.sale_protected";
    else {
        try {
            quote.proceeds=buildingSaleValue(rules_,id);quote.priced=true;
            if (rules_.buildingSale.oncePerTurn && c->hasSoldBuilding && c->soldTurn==turn_) quote.reason="notice.sale_used";
            else if (!Limits::allows(limits_.money,add(money_,quote.proceeds))) quote.reason="notice.money_limit";
        } catch (const std::exception&) {quote.reason="notice.sale_overflow";}
    }
    return quote;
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
void Game::capDosTurnTreasury(int owner) {
    if (dosTribeFlags_ && limits_.dosTurnTreasury && money(owner)>*limits_.dosTurnTreasury) {
        auto& balance=owner ? foreignTreasuries_[owner] : money_;
        balance=*limits_.dosTurnTreasury;
    }
}
StartingFinances startingFinances(const Rules& rules,int difficulty,bool human,const std::string& civilization) {
    if (difficulty<0 || difficulty>=5) throw std::runtime_error("Invalid starting finance difficulty");
    StartingFinances result{0,rules.economy.tradeRates};const auto& p=rules.financePolicy;
    if (!p.initialEnabled) return result;
    result.money=human ? p.humanMoney[size_t(difficulty)] : p.rivalMoney;
    if (human) result.rates=p.humanRates;
    if (!human) {
        const int science=p.initialScience+p.scienceBias.at(civilization);
        result.rates={p.initialLuxury,10-p.initialLuxury-science,science};
    }
    return result;
}
std::array<int,3> rivalBudgetRates(const FinancePolicy& p,const std::array<int,3>& rates,
    uint64_t turn,uint64_t money,int bias,bool disorder,bool balancedLargeCity,bool stopResearch) {
    allocateTrade(0,0,rates);
    if (!p.rivalRatesEnabled) return rates;
    int luxury=rates[0];
    if (disorder && luxury<p.luxuryMaximum) ++luxury;
    if (turn%uint64_t(p.calmPeriod)==0 && !disorder && !balancedLargeCity && rates[0]>p.calmLuxuryFloor) --luxury;
    luxury=std::clamp(luxury,0,p.luxuryMaximum);
    int science=bias+(10-luxury)/p.scienceDivisor;
    // Compare without overflowing turn+reserve, and without the DOS word wrap.
    if (money>turn && money-turn>p.treasuryReserve) science+=p.wealthScienceBonus;
    science=stopResearch ? 0 : std::clamp(science,0,10-luxury);
    return {luxury,10-luxury-science,science};
}
void Game::advanceRivalBudget(int owner,bool disorder,bool balanced) {
    if (!rules_.financePolicy.rivalRatesEnabled) return;
    const auto& p=rules_.financePolicy;
    const auto* player=participant(owner);
    const int bias=player ? p.scienceBias.at(player->civilization) : 0;
    const auto rates=rivalBudgetRates(p,tradeRates(owner),turn_,money(owner),bias,disorder,balanced,knows(p.stopTechnology,owner));
    auto& state=foreignEconomies_[owner];
    if (state.government.empty()) state.government=rules_.defaultGovernment;
    state.rates=rates;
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
        if (owner && campaignTurns_ && !rules_.rivalBuildingMaintenance) continue;
        for (const auto& id:cities_[i].buildings)
            result.upkeep=add(result.upkeep,buildingMaintenance(rules_.buildings[size_t(rules_.building(id))],technologyEffect("barracks_maintenance",owner)));
    }
    return result;
}
void Game::fundRivalDisorderProduction(City& city) {
    const auto& policy=rules_.rivalProduction;
    const int building=rules_.building(city.production);
    if (!policy.enabled || !rules_.rivalFinances || !policy.disorderTreasuryDivisor || !city.shields || building<0) return;
    const auto cost=rivalCityCost(rules_.buildings[size_t(building)].cost,policy.costPercent[size_t(difficulty_)]);
    if (city.shields>=cost) return;
    auto& treasury=foreignTreasuries_[city.owner];
    const auto affordable=treasury/std::max(policy.disorderTreasuryDivisor,policy.purchaseGoldPerShield);
    const auto shields=std::min(cost-city.shields,affordable);
    city.shields+=shields;
    treasury-=shields*policy.purchaseGoldPerShield;
}
void Game::payCityFinances(City& city,const CityOutput& output) {
    // Keep this city's allocation; discoveries affect upkeep and later cities.
    collectRivalResearch(city,output.science);
    if (city.owner && !rules_.rivalFinances) return;
    const bool anarchy=effect(rules_.governments[size_t(rules_.government(government(city.owner)))].effects,"no_economy")!=0;
    const auto taxes=anarchy || output.disorder ? 0 : output.taxes;
    if (city.owner && campaignTurns_ && !rules_.rivalBuildingMaintenance) {
        foreignTreasuries_[city.owner]=add(money(city.owner),taxes);
        return;
    }
    const auto result=settleCityFinances(rules_,money(city.owner),taxes,
        city.buildings,anarchy,technologyEffect("barracks_maintenance",city.owner));
    if (city.owner) foreignTreasuries_[city.owner]=result.treasury;
    else money_=result.treasury;
    for (const auto& id:result.sold) {
        city.buildings.erase(id);
        if (!city.owner) turnEvents_.push_back({"notice.building_sold",{{"city",city.name},{"item",id},{"population",std::to_string(city.population)}},std::make_pair(city.x,city.y)});
    }
    if (std::any_of(result.sold.begin(),result.sold.end(),[&](const std::string& id){return rules_.buildings[size_t(rules_.building(id))].walls;}))
        city.walls=std::any_of(city.buildings.begin(),city.buildings.end(),[&](const std::string& id){return rules_.buildings[size_t(rules_.building(id))].walls;});
}
}
