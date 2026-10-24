#pragma once
#include "data/Rules.h"
#include <optional>

namespace firstdawn {
// Inputs to the bounded economic selector. Strategic updates, diplomacy and
// special/naval/air candidate evaluation are separate, still pending phases.
struct ProductionContext {
    int64_t population=1, food=0, shields=0, trade=0, corruption=0, army=0, defenders=0;
    int personality=0;
    bool advancedGovernment=false, occupied=false, barracks=false, granary=false, palace=false, disorder=false;
    std::map<std::string,int64_t> units, queues, totalUnits;
};
std::optional<std::string> selectEconomicProduction(const Rules& rules,const ProductionContext& context,
                                                  const std::vector<std::string>& available);
}
