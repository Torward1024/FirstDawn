#pragma once
#include "data/Rules.h"
#include <cstdint>

namespace firstdawn {
struct Unit;
struct Tile;
struct City;
struct LandMission {
    int x=0,y=0,region=0,role=1,priority=0;
    uint64_t assigned=0;
    uint64_t city=0; // A field request keeps its tile even if the settler moves.
    bool embark=false;
    bool sighting=false;
};
int localDefensePriority(const Rules&,const Unit&,const std::vector<Unit>&,const Tile&,const City*);
int vacantCityPriority(const RivalMissionRules& rules,bool own,bool occupied);
int assaultPriority(const RivalMissionRules&,uint64_t turn,int difficulty,uint64_t slot,
                    bool human,bool known,bool peace,bool walls);
void insertLandMission(const RivalMissionRules&,std::vector<LandMission>&,LandMission);
uint64_t missionAssignmentBase(const RivalMissionRules&,uint64_t units);
int selectLandMission(const RivalMissionRules&,const std::vector<LandMission>&,
                      uint64_t base,int width,bool wrapX,int x,int y,int region,int role,bool sleeping,bool city,int bomberRange=0,uint64_t turn=0);
int64_t landRouteScore(const RivalMissionRules&,const LandNavigationRules&,int64_t dx,int64_t dy,
                       int movement,bool connectedRoad,bool singleMove,int direction,int heading);
}
