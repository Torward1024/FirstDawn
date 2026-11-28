#pragma once
#include "data/Rules.h"
#include <set>
#include <stdexcept>

namespace firstdawn {
struct TreasuryLimitError : std::runtime_error {
    TreasuryLimitError() : std::runtime_error("Treasury exceeds limits.json") {}
};

// Rates and outputs are ordered luxury, tax, science. Rates use tenths.
std::array<uint64_t,3> allocateTrade(uint64_t trade,uint64_t corruption,const std::array<int,3>& rates);
uint64_t buildingMaintenance(const BuildingRule& building,int barracksExtra);
// Native purchase formula extended to checked, wide counters without DOS caps.
uint64_t productionPurchaseCost(const Rules& rules,const std::string& product,uint64_t shields);
struct PurchaseQuote {
    uint64_t cost=0;
    std::string reason;
    bool priced=false;
    bool allowed() const {return reason.empty();}
};
uint64_t buildingSaleValue(const Rules& rules,const std::string& building);
struct SaleQuote {
    uint64_t proceeds=0;
    std::string reason;
    bool priced=false;
    bool allowed() const {return reason.empty();}
};
struct CityFinances {
    uint64_t treasury=0;
    std::vector<std::string> sold;
};
CityFinances settleCityFinances(const Rules& rules,uint64_t treasury,uint64_t taxes,
                               const std::set<std::string>& buildings,bool anarchy,int barracksExtra);
struct BudgetSummary {
    uint64_t treasury=0,taxes=0,upkeep=0,luxuries=0,science=0;
};
struct StartingFinances {uint64_t money=0;std::array<int,3> rates{};};
StartingFinances startingFinances(const Rules& rules,int difficulty,bool human,const std::string& civilization);
std::array<int,3> rivalBudgetRates(const FinancePolicy& policy,const std::array<int,3>& rates,
    uint64_t turn,uint64_t money,int scienceBias,bool disorder,bool balancedLargeCity,bool stopResearch);
}
