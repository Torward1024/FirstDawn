#pragma once
#include "data/Rules.h"
#include <set>
#include <stdexcept>

namespace firstdawn {
struct RivalScienceResult { uint64_t progress=0; bool attempted=false; uint64_t collected=0; };
class ResearchLimitError : public std::runtime_error {
public:
    ResearchLimitError() : std::runtime_error("Research exceeds limits.json") {}
};
uint64_t rivalResearchCost(const RivalResearchRules& rules,uint64_t count,int difficulty,int catchup,int64_t year);
RivalScienceResult collectRivalScience(uint64_t progress,uint64_t science,int bonusPercent,bool anarchy,uint64_t cost);
// Advances are selected at completion, without the human research-menu filter.
int selectRivalAdvance(const Rules& rules,const std::set<std::string>& known,
    const std::set<std::string>& human,int personality,int difficulty,uint64_t turn,uint32_t& state,int omitWinner=-1);
// Capture uses deterministic valuation and descending native-ID tie order.
int selectCapturedAdvance(const Rules& rules,const std::set<std::string>& known,
    const std::set<std::string>& former,int personality);
}
