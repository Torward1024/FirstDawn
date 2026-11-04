#pragma once
#include "data/Visuals.h"
#include "scrp/Gfx.h"

namespace firstdawn {
// Original leader scenes have their own palette; world atlases stay unchanged.
class MeetingArt {
public:
    bool draw(scrp::Gfx& gfx,const MeetingVisual& visual,const std::string& civilization,
              const std::string& government,bool modern,int x,int y,std::string& error);
private:
    std::string cached_;
};
}
