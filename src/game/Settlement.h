#pragma once
#include "data/Rules.h"

namespace firstdawn {
// -1 leaves this settlement branch; 0 founds here; 1..N moves in JSON order.
// Qualities contain the center followed by the configured neighboring cells.
int openingSettlementDecision(const RivalOpeningRules& rules,const std::vector<int>& qualities,
                              int64_t nearestCityDistance,bool blocked);
}
