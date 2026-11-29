#include "EndgameView.h"
#include "PalaceView.h"
#include <algorithm>
#include <array>

namespace firstdawn {
void EndgameView::open(Page next,int civ) {
    page=next;owner=civ;selection=0;started=SDL_GetTicks64();finalBanner=false;
    dockSteps_=0;
    if (!dockPage()) starsReady_=false;
}
void EndgameView::advanceDock(Game& game,uint64_t now) {
    if (!dockPage()) return;
    auto random=[&](int limit){return game.random(limit);};
    if (!starsReady_) {stars_.start(random);starsReady_=true;}
    if (page!=Dock) return;
    const auto* ship=game.spacecraft(owner);
    const auto target=1+ticks(now-started)/(ship && ship->launched ? 2 : 4);
    while (dockSteps_<target) {stars_.step(random);++dockSteps_;}
}
std::vector<int> EndgameView::choices(const Game& game) const {
    std::vector<int> result;
    if (page==Nations) {
        result.assign(7,-1);
        for (const auto& p:game.participants())
            if (p.slot>=1 && p.slot<=7) result[size_t(p.slot-1)]=p.owner;
        if (game.participants().empty()) result.front()=0;
    } else if (page==Fittings) {
        for (int i=0;i<6;++i) if ((i==0 ? 0 : i<3 ? 1 : 2)==partKind) result.push_back(i);
    } else if (page==Confirm) result={0,1};
    return result;
}
bool EndgameView::enabled(const Game& game,int option) const {
    if (page==Nations) return option>=0 && (game.spacecraft(option) ||
        (!option && std::any_of(game.unfittedParts().begin(),game.unfittedParts().end(),[](auto n){return n!=0;})));
    return page!=Fittings || game.canFitShipPart(option);
}
void EndgameView::inspect(const Game& game) {
    open(Nations);
    const auto options=choices(game);
    const auto first=std::find_if(options.begin(),options.end(),[&](int n){return enabled(game,n);});
    if (first==options.end()) open(Closed);else selection=int(first-options.begin());
}
ChoiceMenu EndgameView::menu(const Game& game,const scrp::Localization& loc,
                             const std::function<int(const std::string&)>& measure) const {
    ChoiceMenu result;
    if (page!=Nations && page!=Fittings && page!=Confirm) return result;
    result.heading.push_back(loc.text(page==Confirm ? "ship.confirm" : page==Fittings ? "ship.type" : "ship.nation"));
    if (page==Confirm) result.heading.push_back(loc.text("ship.odds",{{"value",std::to_string(game.shipStatistics().success)}}));
    for (int n:choices(game)) {
        std::string value;
        if (page==Nations && n>=0) {
            const auto* p=game.participant(n);
            value=loc.text("civilization_adjective."+(p ? p->civilization : game.civilization()));
        } else if (page==Fittings) value=loc.text("ship.part."+std::to_string(n));
        else if (page==Confirm) value=loc.text(n ? "ship.yes" : "ship.no");
        result.items.push_back(std::move(value));result.disabled.push_back(!enabled(game,n));
    }
    result.layout(page==Confirm ? 80 : 100,page==Confirm ? 100 : 80,8,selection,false,measure);
    return result;
}
void EndgameView::fitting(Game& game,int kind) {
    open(Fittings);partKind=kind;
    const auto options=choices(game);
    const auto first=std::find_if(options.begin(),options.end(),[&](int n){return enabled(game,n);});
    if (first==options.end()) {open(Dock);return;}
    selection=int(first-options.begin());
    if (kind==0 && game.canFitShipPart(0)) {
        std::string result;game.apply({Order::ShipPart,0,0},result);open(Dock);
    }
}
void EndgameView::input(Game& game,SDL_Keycode key,bool click,int x,int y,const ChoiceMenu* menu) {
    const bool accept=key==SDLK_RETURN || key==SDLK_KP_ENTER || key==SDLK_SPACE;
    if (page==Nations || page==Fittings || page==Confirm) {
        const auto options=choices(game);if (options.empty()) {open(Closed);return;}
        if (key==SDLK_ESCAPE) {open(page==Confirm ? Dock : Closed);return;}
        if (key==SDLK_UP || key==SDLK_DOWN) {
            const int n=int(options.size());
            for (int i=0;i<n;++i) {
                selection=(selection+n+(key==SDLK_UP ? -1 : 1))%n;
                if (enabled(game,options[size_t(selection)])) break;
            }
            return;
        }
        if (click) {
            const int row=menu ? menu->hit(x,y) : -1;
            if (row<0 || !enabled(game,options[size_t(row)])) return;
            selection=row;
        } else if (!accept) return;
        const int value=options.at(size_t(selection));std::string message;
        if (page==Nations) {
            if (!enabled(game,value)) return;
            if (value) {open(Closed);return;} // The stock viewer reveals only the player's design.
            for (int i=0;i<6;++i) if (game.canFitShipPart(i)) {fitting(game,i==0 ? 0 : i<3 ? 1 : 2);return;}
            open(Dock,value);
        } else if (page==Fittings) {
            if (game.apply({Order::ShipPart,0,value},message)) open(Dock);
        } else if (!value) open(Dock);
        else if (game.apply({Order::Launch},message)) open(Launch);
        return;
    }
    if (page==Dock && game.canLaunch() && (key==SDLK_l || (click && x>242 && y>=190))) {open(Confirm);return;}
    if (!click && key==SDLK_UNKNOWN) return;
    if (page==Launch) {open(owner ? Closed : Dock,owner);return;}
    if (page==Arrival) {open(Colony,owner);return;}
    if (page==Colony) {open(ArrivalNews,owner);return;}
    if (page==ConquestNews) {open(Conquerors);return;}
    if (page==Conquerors && !finalBanner) {finalBanner=true;return;}
    if ((page==ArrivalNews || page==Conquerors) && game.rules().retirement.yearLimit &&
        game.year()==game.rules().retirement.finalYear(game.difficulty())) {open(Dynasty);return;}
    open(Closed);
}
const HistoryEvent* EndgameView::tribute(const Game& game,uint64_t elapsed) const {
    if (page!=Conquerors || finalBanner) return nullptr;
    auto index=elapsed/tributeDuration();
    if (index>=14) return nullptr;
    for (const auto& event:game.history().events)
        if (event.kind==HistoryKind::Elimination && index--==0) return &event;
    return nullptr;
}
void EndgameView::draw(const Game& game,const scrp::Localization& loc,const scrp::JsonValue& b,const EndgameInk& ink,
                      int national,const ReplayStyle& calendar,const std::vector<std::string>& story,uint64_t elapsed,bool tributeRevealed) const {
    ink.fill({0,0,320,200},0);
    const auto* player=game.participant(owner);
    const auto civ=player ? player->civilization : game.civilization();
    const auto adjective=loc.text("civilization_adjective."+civ);
    const auto leader=owner ? loc.text("leader."+civ) : game.leader();
    const auto& shipArt=b["dock"];const auto* ship=game.spacecraft(owner);const auto stats=game.shipStatistics(owner);
    auto image=[&](const char* key,SDL_Rect src,SDL_Rect dst,bool mask=false){ink.picture(b[key].str,src,dst,mask);};
    auto full=[&](const char* key){image(key,{0,0,320,200},{0,0,320,200});};
    auto title=[&](int y,const std::string& text,int color=15){ink.text(160,y,text,color,true,"body");};
    if (scene()) {
        const auto clock=ticks(elapsed);
        const auto textLine=[&](size_t n,const std::string& fallback){return n<story.size() ? story[n] : fallback;};
        if (page==Archaeology) {
            full("defeat");const auto line=textLine(std::min<size_t>(archaeologyLine(story,clock),story.empty() ? 0 : story.size()-1),loc.text("notice.game_over"));
            ink.text(160,7,line,15,true,"discovery");ink.text(160,9,line,13,true,"discovery");ink.text(160,8,line,14,true,"discovery");
        } else if (page==Arrival) {
            const int frame=std::min(319,int(std::min<uint64_t>(clock/8,319)));
            const int shown=frame;ink.fill({0,0,320,200},236);
            if (shown) image("planet",{0,24,shown,176},{320-shown,12,shown,176});
            const int phase=(frame+1)%23;
            const int planetX=320-shown+135,visible=std::min(49,320-planetX);
            if (visible>0) image("rotation",{1+50*(phase%6),1+50*(phase/6),visible,49},{planetX,63,visible,49},true);
            if ((frame&1) && frame>=19) ink.fill({frame/2-9,92,1,1},15);
            const auto line=textLine(size_t(frame/22),"");
            ink.text(160,40,line,56,true,"discovery");ink.text(160,39,line,60,true,"discovery");
        } else if (page==Colony) {
            if (!owner) full("colony");
            else {full("rival_colony");drawPalace(game.palaceHeights(),game.palaceStyles(),b["palace"],ink);}
            const size_t n=std::min<size_t>(15+clock/160,story.empty() ? 0 : story.size()-1);
            const auto line=textLine(n,loc.text("world.space_arrival",{{"civilization",adjective}}));
            ink.text(160,5,line,11,true,"discovery");ink.text(160,4,line,15,true,"discovery");
            if (story.size()>15) ink.fill({280,32,1,1},clock<(story.size()-15)*160 && clock%160<80 ? 15 : 0);
        } else if (page==Conquerors) {
            full("conquest");
            std::vector<const HistoryEvent*> defeated;
            for (const auto& event:game.history().events)
                if (event.kind==HistoryKind::Elimination && defeated.size()<14) defeated.push_back(&event);
            const auto index=finalBanner ? defeated.size() : std::min(defeated.size(),size_t(elapsed/tributeDuration()));
            const bool shocked=elapsed%tributeDuration()>=milliseconds(240);
            const size_t heads=std::min(defeated.size(),index+size_t(tributeRevealed));
            for (size_t i=0;i<heads;++i) {
                const auto& portrait=b["portraits"][defeated[i]->nation.c_str()];
                if (portrait.type!=scrp::JsonValue::Type::Number) continue;
                const int p=portrait.asInt(),k=int(i%7),place=(k&1 ? 6-k/2 : k/2)+7*int(i/7);
                image("conquered_heads",{1+p%7*28,p/7*34,27,33},{8+46*(place%7),49-42*(place/7),27,33});
            }
            auto banner=[&](int y,const std::string& line) {
                ink.text(160,y+1,line,20,true,"discovery");ink.text(160,y,line,23,true,"discovery");
            };
            if (index==defeated.size()) {
                ink.fill({18,150,284,32},34);
                banner(151,loc.text("ending.hail"));banner(167,loc.text("ending.conqueror",{{"leader",leader}}));
            } else {
                const auto& loss=*defeated[index];
                const auto& portrait=b["portraits"][loss.nation.c_str()];
                if (!tributeRevealed && portrait.type==scrp::JsonValue::Type::Number) {
                    const auto& pose=b["rulers"].at(size_t(portrait.asInt()));
                    const auto& sheet=pose.at(0).str;
                    ink.picture(sheet,{181,67,139,133},{90,0,139,133},true);
                    ink.picture(sheet,{1,shocked ? 151 : 51,59,49},{pose.at(1).asInt(),pose.at(2).asInt(),59,49},true);
                }
                if (shocked) {
                    const auto captor=loss.detail.empty() ? game.civilization() : loss.detail;
                    banner(151,loc.text("ending.fall",{{"year",calendar.date(loss.turn,loc)},{"nation",loc.text("civilization."+captor)}}));
                    banner(167,loc.text("ending.fallen",{{"nation",loc.text("civilization_adjective."+loss.nation)}}));
                }
            }
        } else if (page==Advertisement) full("advert");
        return;
    }
    if (page==Launch) {
        title(92,loc.text("ship.launch_title",{{"nation",loc.text("civilization."+civ)}}));
        title(100,loc.text("ship.eta",{{"year",ship && ship->arrival ? std::to_string(*ship->arrival) : ""}}));return;
    }
    if (page!=Nations) {
        for (size_t i=0;i<stars_.positions.size();++i) {
            const auto& p=stars_.positions[i];
            if (starsReady_) ink.fill({p.x,p.y,1,1},i%4==0 ? 7 : i%4==1 ? 3 : 8);
        }
        ink.fill({0,0,320,8},national);ink.fill({240,8,80,192},national);
        ink.fill({0,8,1,192},national);ink.fill({0,199,241,1},national);
        size_t initial=1;
        while (initial<adjective.size() && (static_cast<unsigned char>(adjective[initial])&0xc0)==0x80) ++initial;
        title(1,loc.text("ship.title",{{"nation",adjective},{"initial",adjective.substr(0,initial)},{"leader",leader}}),0);
        auto blitPart=[&](int type,int x,int y) {
            const auto& a=b["tiles"].at(size_t(type));SDL_Rect r{a.at(0).asInt(),a.at(1).asInt(),a.at(2).asInt(),a.at(3).asInt()};
            ink.picture(shipArt.str,r,{x,y,r.w,r.h},true);
        };
        if (ship) for (const auto& p:game.rules().rivalShipLayout) {
            const auto part=ship->parts.find({p[0],p[1]});if (part==ship->parts.end()) continue;
            const int type=part->second,x=p[0]*16-16,y=p[1]*16+8;
            blitPart(type,x,y);
            if (!game.connectedPart(*ship,p[0],p[1],type)) ink.box({x,y,(type==3 || type>=6) ? 32 : 16,type>=6 ? 32 : 16},12);
        }
        if (stats.mass>=80) blitPart(5,152,88);
        auto line=[&](int y,const std::string& value,int color=0){ink.text(242,y,value,color,false,"body");};
        auto percent=[&](int y,const char* key,int val){line(y,loc.text(key,{{"value",std::to_string(val)}}),val<100 ? 4 : 0);};
        line(16,loc.text("ship.population"));line(24,std::to_string(stats.connected[6])+"0,000");
        percent(32,"ship.support",stats.support);percent(40,"ship.energy",stats.energy);
        line(56,loc.text("ship.mass"));line(64,loc.text("ship.tons",{{"hi",std::to_string(stats.mass/10)},{"lo",std::to_string(stats.mass%10)}}));
        percent(72,"ship.fuel",stats.fuel);line(80,loc.text("ship.time"));
        line(88,loc.text("ship.years",{{"hi",std::to_string(stats.flightTenths/10)},{"lo",std::to_string(stats.flightTenths%10)}}));
        line(104,loc.text("ship.chance"));line(112,"--- "+std::to_string(stats.success)+"% ---");
        if (ship && ship->launched) line(128,loc.text(ship->arrival && *ship->arrival<game.year() ? "ship.landed" : "ship.launched"));
        else if (game.canLaunch()) {ink.box({242,188,77,10},0);ink.text(256,190,loc.text("ship.launch"),0,false,"body");}
    }
}
} // namespace firstdawn
