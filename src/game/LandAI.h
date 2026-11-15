#pragma once
#include "Settlement.h"

namespace firstdawn {
struct GarrisonContext {
    uint64_t population=1, defenders=0, earlierDefenders=0;
    int defense=0, otherDefense=-1, posture=0;
    bool home=false, threat=false, palace=false, bestAfterFortify=false;
};
struct GarrisonDecision { bool hold, request; };
GarrisonDecision assessGarrison(const RivalLandRules& rules,const GarrisonContext& city);
struct LandRoam : SettlementRoam {
    int terrainDefense=2;
    int movement=1;
    bool observed=false;
    int64_t friendlyAttack=0, friendlyDefense=0, count=0;
};
int64_t landRoamScore(const RivalLandRules& rules,const LandRoam& cell,int role,int roll,int direction,int heading);
struct LandAttack {
    uint64_t estimate=0, stackCost=0, attackerCost=1, attack=0, force=0;
    int role=1, posture=0;
    bool city=false;
};
int64_t landAttackScore(const RivalAttackRules& rules,const LandAttack& target);
int64_t landOccupationScore(const RivalOccupationRules& rules,int64_t base,bool city,bool foreign);
}
