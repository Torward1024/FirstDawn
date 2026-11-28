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
    bool first=true,forcedPeace=false,rivalSenate=false,grudge=false,dominantHuman=false;
    int rivalRank=0;
};
struct MeetingAssessment { uint64_t tribute=0;bool hostile=false;uint64_t mercy=0;bool senateFalls=false; };
MeetingAssessment assessMeeting(const PeaceMeetingRules& rules,const MeetingContext& context);
}
