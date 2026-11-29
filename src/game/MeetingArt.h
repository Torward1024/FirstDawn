#pragma once
#include "data/Visuals.h"
#include "scrp/Gfx.h"

namespace firstdawn {
struct MeetingPerformance {
    int slot=0,rank=0,tone=1;
    bool refused=false;
    uint64_t time=0;
    std::string cue;
};
// Original leader scenes have their own palette; world atlases stay unchanged.
class MeetingArt {
public:
    bool draw(scrp::Gfx& gfx,const MeetingVisual& visual,const std::string& civilization,
              const std::string& government,bool modern,int x,int y,std::string& error,const MeetingPerformance& performance={});
    bool highlight(scrp::Gfx& gfx,const SDL_Rect& source,int x,int y) const;
    SDL_Color color(int index) const;
    void close();
private:
    std::string cached_,cue_;
    scrp::Palette palette_{};
    scrp::SpriteId selection_;
    uint64_t tick_=UINT64_MAX;
    uint32_t dice_=1;
    int step_=0,speech_=0,hold_=0,eyes_=-1,mouth_=0,expression_=-1;
    void advance(const MeetingPerformance&);
    int roll(int limit);
};
}
