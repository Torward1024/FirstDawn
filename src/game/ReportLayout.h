#pragma once
#include "Game.h"
#include <algorithm>
#include <cstdlib>

namespace firstdawn {
struct GraphLine {int slot,x1,y1,x2,y2;};
// The DOS VGA driver starts at the upper endpoint and rounds half steps forward.
template<class Paint> void plotGraphPixels(GraphLine l,Paint paint) {
    if (l.y1>l.y2) {std::swap(l.x1,l.x2);std::swap(l.y1,l.y2);}
    const int dx=l.x2-l.x1,dy=l.y2-l.y1;
    const int run=std::abs(dx),length=std::max(run,dy);
    if (!length) {paint(l.x1,l.y1);return;}
    for (int i=0;i<=length;++i) {
        const int across=(i*run+length/2)/length;
        paint(l.x1+(dx<0 ? -across : across),l.y1+(i*dy+length/2)/length);
    }
}
struct GraphTick {uint64_t turn;int x;bool label;};
struct PowerPlot {
    std::vector<GraphTick> ticks;
    std::vector<GraphLine> lines;
    int maximum=50;
};
PowerPlot powerPlot(const PowerStandingRules&,uint64_t turn,const PowerHistory&,const std::vector<bool>& visible);

struct ScorePortrait {int sprite,x,y;};
struct ScoreIcon {size_t building;int x,y;};
struct ScoreLayout {
    std::vector<ScorePortrait> portraits;
    std::vector<ScoreIcon> wonders;
    int achievementsY=0,shipY=0,bonusesY=0,totalY=0;
    bool moreCitizens=false,moreWonders=false;
};
ScoreLayout scoreLayout(const ScoreDetails&,bool ship,bool bonuses);
}
