#pragma once
#include "data/Rules.h"

namespace firstdawn {
// -1 leaves this settlement branch; 0 founds here; 1..N moves in JSON order.
// Qualities contain the center followed by the configured neighboring cells.
int openingSettlementDecision(const RivalOpeningRules& rules,const std::vector<int>& qualities,
                              int64_t nearestCityDistance,bool blocked,bool firstEarthTurn=false);
struct SettlementRoam {
    int friendlyPenalty=0, unseen=0, food=0, occupied=0;
    bool emptyAhead=false;
};
int64_t settlementRoamScore(const RivalExpansionRules& rules,const SettlementRoam& cell,int direction,int heading);
}
