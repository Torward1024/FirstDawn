#pragma once
#include "Game.h"
#include "ChoiceMenu.h"
#include "scrp/Localization.h"
#include <SDL.h>
#include <functional>

namespace firstdawn {
struct EndgameInk {
    std::function<void(SDL_Rect,int)> fill,box;
    std::function<void(int,int,const std::string&,int,bool,const char*)> text;
    std::function<void(const std::string&,SDL_Rect,SDL_Rect,bool)> picture;
};
class EndgameView {
public:
    enum Page { Closed, Nations, Dock, Fittings, Confirm, Launch, Arrival, Colony, Archaeology, Conquerors, Dynasty, Advertisement, ArrivalNews, ConquestNews };
    Page page=Closed;
    int owner=0,partKind=-1,selection=0;
    uint64_t started=0;
    bool finalBanner=false;
    void open(Page next,int civ=0);
    void fitting(Game&,int kind);
    void inspect(const Game&);
    ChoiceMenu menu(const Game&,const scrp::Localization&,const std::function<int(const std::string&)>& measure) const;
    void input(Game&,SDL_Keycode key,bool click,int x,int y,const ChoiceMenu* menu=nullptr);
    void draw(const Game&,const scrp::Localization&,const scrp::JsonValue& binding,const EndgameInk&,
              int nationColor,const ReplayStyle& calendar,const std::vector<std::string>& story,uint64_t elapsed) const;
    bool scene() const {return page>=Arrival;}
private:
    bool enabled(const Game&,int option) const;
    std::vector<int> choices(const Game&) const;
};
}
