#pragma once
#include "data/Rules.h"
#include <optional>
#include <functional>

namespace firstdawn {
struct ContinentForce {
    int64_t attack=0, defense=0, cities=0;
    bool human=false, peace=false, hostile=false;
};
struct ContinentContext {
    ContinentForce own;
    // Native aggregation includes the evaluating civilization in this roster.
    std::vector<ContinentForce> players;
    int64_t area=0, sites=0, barbarianCities=0;
    bool technology=false;
};
int continentStrategy(const RivalStrategyRules& rules,const ContinentContext& context);
// Inputs to the bounded production selector. Scheduled strategy updates,
// diplomacy and remaining special completions remain separate pending phases.
struct ProductionContext {
    int64_t population=1, food=0, shields=0, trade=0, corruption=0, army=0, defenders=0;
    int personality=0;
    int strategy=-1;
    int64_t continentDefense=0;
    int64_t humanBombers=0,tradeRoutes=0,ownAdvances=0,humanAdvances=0;
    bool humanPresent=true,peaceWithHuman=false,diplomatOpportunity=false;
    bool campaign=false,atWar=false,humanShipBuilt=false,humanShipLaunched=false;
    int64_t support=0;
    std::vector<bool> missingKnowledgeGroups;
    bool advancedGovernment=false, occupied=false, barracks=false, granary=false, palace=false, disorder=false;
    std::map<std::string,int64_t> units, queues, totalUnits, totalQueues;
};
std::optional<std::string> selectEconomicProduction(const Rules& rules,const ProductionContext& context,
                                                  const std::vector<std::string>& available,
                                                  const std::function<int(int)>& random={},std::array<std::string,2>* advice=nullptr);
}
