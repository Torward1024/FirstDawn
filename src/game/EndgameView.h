#pragma once
#include "Game.h"
#include "ChoiceMenu.h"
#include "VgaDissolve.h"
#include "DosPalette.h"
#include "scrp/Localization.h"
#include <SDL.h>
#include <functional>

namespace firstdawn {
struct EndgameInk {
    std::function<void(SDL_Rect,int)> fill,box;
    std::function<void(int,int,const std::string&,int,bool,const char*)> text;
    std::function<void(const std::string&,SDL_Rect,SDL_Rect,bool)> picture;
};
struct DockStars {
    std::array<SDL_Point,20> positions{};
    unsigned phase=0;
    void start(const std::function<int(int)>& random) {
        phase=0;
        for (auto& p:positions) p={random(240),8+random(192)};
    }
    void step(const std::function<int(int)>& random) {
        for (size_t i=0;i<positions.size();++i) {
            auto& p=positions[i];
            p.x+=i%4==0 ? 2 : i%4==1 ? 1 : int(phase&1);
            if (p.x>=240) p={1,8+random(192)};
        }
        ++phase;
    }
};
class EndgameView {
public:
    enum Page { Closed, Nations, Dock, Fittings, Confirm, Launch, Arrival, Colony, Archaeology, Conquerors, Dynasty, Advertisement, ArrivalNews, ConquestNews };
    Page page=Closed;
    int owner=0,partKind=-1,selection=0;
    uint64_t started=0;
    bool finalBanner=false;
    void advanceDock(Game& game,uint64_t now);
    void open(Page next,int civ=0);
    void fitting(Game&,int kind);
    void inspect(const Game&);
    ChoiceMenu menu(const Game&,const scrp::Localization&,const std::function<int(const std::string&)>& measure) const;
    void input(Game&,SDL_Keycode key,bool click,int x,int y,const ChoiceMenu* menu=nullptr);
    void draw(const Game&,const scrp::Localization&,const scrp::JsonValue& binding,const EndgameInk&,
              int nationColor,const ReplayStyle& calendar,const std::vector<std::string>& story,uint64_t elapsed,bool tributeRevealed=false) const;
    static constexpr uint64_t milliseconds(uint64_t ticks) {return (ticks*1000*0x4dae + 1193181)/1193182;}
    static constexpr uint64_t tributeDuration() {return milliseconds(300)+VgaDissolve::durationMs(30);}
    const HistoryEvent* tribute(const Game&,uint64_t elapsed) const;
    static uint64_t ticks(uint64_t ms) {return dosTimerTicks(ms);}
    static size_t archaeologyLine(const std::vector<std::string>& lines,uint64_t ticks) {
        size_t line=0;
        for (;line<lines.size();++line) {
            const auto wait=!lines[line].empty() && lines[line].back()=='!' ? 0u : 200u;
            if (ticks<wait) break;
            ticks-=wait;
        }
        return line;
    }
    bool scene() const {return page>=Arrival;}
private:
    DockStars stars_;
    bool starsReady_=false;
    uint64_t dockSteps_=0;
    bool dockPage() const {return page==Dock || page==Fittings || page==Confirm;}
    bool enabled(const Game&,int option) const;
    std::vector<int> choices(const Game&) const;
};
}
