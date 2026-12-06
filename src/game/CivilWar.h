#pragma once
#include "data/Rules.h"
#include <cstdint>
#include <map>
#include <optional>

namespace firstdawn {
struct PowerCensus {
    bool active=false;
    uint64_t money=0,population=0,advances=0;
    std::vector<int64_t> units;
};
struct PowerStandings {
    std::vector<uint64_t> scores;
    std::vector<int> ranks;
};
using PowerHistory = std::map<unsigned,std::vector<uint8_t>>;
void recordPowerSample(PowerHistory&,const PowerStandingRules&,uint64_t turn,const std::vector<uint64_t>& scores);
// Unrepresentable extended totals have no ranking; game counters remain valid.
std::optional<PowerStandings> calculatePowerStandings(const Rules&,const std::vector<PowerCensus>&,
                                                      const std::vector<int>& previousRanks={});
struct CivilWarCity {
    uint64_t id=0,slot=0,population=0;
    int x=0,y=0;size_t region=0;
    bool palace=false;
};
struct CivilWarPlan {
    int rebelSlot=0;
    uint64_t anchor=0,rebelPalace=0,loyalPalace=0,movedPopulation=0;
    std::vector<uint64_t> rebelCities;
    bool wholeRegions=false;
};
uint64_t civilWarDistance(const Rules&,int x,int y,int otherX,int otherY);
uint64_t fallbackPalace(const Rules&,std::vector<CivilWarCity>);
bool civilWarCaptureEligible(const CivilWarPlanningRules&,bool humanVictim,bool palace,
    uint64_t cityCount,int humanRank,int victimRank,bool specialCapture=false);
std::optional<CivilWarPlan> planCivilWar(const Rules&,std::vector<CivilWarCity>,int originalStartX);
}
