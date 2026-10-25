#pragma once
#include "data/Rules.h"
#include <set>

namespace firstdawn {
// Rates and outputs are ordered luxury, tax, science. Rates use tenths.
std::array<uint64_t,3> allocateTrade(uint64_t trade,uint64_t corruption,const std::array<int,3>& rates);
uint64_t buildingMaintenance(const BuildingRule& building,int barracksExtra);
struct CityFinances {
    uint64_t treasury=0;
    std::vector<std::string> sold;
};
CityFinances settleCityFinances(const Rules& rules,uint64_t treasury,uint64_t taxes,
                               const std::set<std::string>& buildings,bool anarchy,int barracksExtra);
struct BudgetSummary {
    uint64_t treasury=0,taxes=0,upkeep=0,luxuries=0,science=0;
};
}
