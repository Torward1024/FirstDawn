#pragma once
#include "data/Rules.h"
#include <vector>

namespace firstdawn {
struct MeetingForce { int64_t attack=0,defense=0,cities=0; };
struct MeetingRegion { MeetingForce human,rival; };
struct MeetingContext {
    std::vector<MeetingRegion> regions;
    uint64_t humanPower=0,rivalPower=0,humanNuclear=0,rivalNuclear=0,money=0;
    uint64_t rivalCities=0;
    int difficulty=0;
    bool first=true,forcedPeace=false,rivalSenate=false;
};
struct MeetingAssessment { uint64_t tribute=0;bool hostile=false; };
MeetingAssessment assessMeeting(const PeaceMeetingRules& rules,const MeetingContext& context);
}
