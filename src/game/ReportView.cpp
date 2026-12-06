#include "ReportView.h"
#include "scrp/MicroFont.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
SDL_Color diagnosticPalette(unsigned index) {
    constexpr std::array<SDL_Color,16> colors{{{0,0,0,255},{0,0,170,255},{0,170,0,255},{0,170,170,255},
        {170,0,0,255},{170,0,170,255},{170,85,0,255},{170,170,170,255},{85,85,85,255},{85,85,255,255},
        {85,255,85,255},{85,255,255,255},{255,85,85,255},{255,85,255,255},{255,255,85,255},{255,255,255,255}}};
    return colors[index%colors.size()];
}

std::vector<int> intelligenceOwners(const Game& game) {
    std::vector<int> owners;
    for (const auto& p:game.participants()) if (!game.eliminated(p.owner)) owners.push_back(p.owner);
    std::sort(owners.begin(),owners.end(),[&](int a,int b){return game.participant(a)->slot<game.participant(b)->slot;});
    return owners;
}

namespace {
struct ReportInk {
    scrp::Gfx& gfx;
    const MapArt* art;
    SDL_Color color(int n) const {return art ? art->paletteColor(n) : diagnosticPalette(unsigned(n));}
    int textWidth(const std::string& value,const char* font="body") const {return art ? art->textWidth(value,font) : int(value.size())*4;}
    void text(int x,int y,const std::string& value,int ink=15,bool shadow=false,bool center=false,int width=320,
              const char* font="body") const {
        if (center) x=std::max(0,x-textWidth(value,font)/2);
        auto draw=[&](int top,int palette) {
            if (art) {
                if (!art->drawText(gfx,x,top,value,color(palette),std::min(width,320-x),font)) throw std::runtime_error(SDL_GetError());
            } else scrp::MicroFont::draw(gfx,x,top,value.c_str(),color(palette));
        };
        if (shadow) draw(y+1,0);
        draw(y,ink);
    }
    void icon(const SpriteLayer& icon,int x,int y,int fallback) const {
        if (!art) {gfx.fillRectScreen(x,y,icon.source.w,icon.source.h,color(fallback));return;}
        if (!art->drawNative(gfx,icon,x,y)) throw std::runtime_error(SDL_GetError());
    }
};

void drawGraph(const Game& game,const ReplayStyle& style,const scrp::Localization& locale,const ReportInk& ink) {
    const auto& rules=game.rules();
    std::vector<bool> visible(rules.competition.slots.size());
    std::vector<std::string> nations;
    for (const auto& pair:rules.competition.slots) nations.push_back(pair.front());
    for (size_t i=0;i<visible.size();++i) visible[i]=int(i)<game.competition();
    for (const auto& p:game.participants()) {
        const auto i=size_t(p.slot-1);
        nations.at(i)=p.civilization;
        if (!game.eliminated(p.owner)) visible.at(i)=true;
    }
    const auto plot=powerPlot(rules.powerStandings,game.turn(),game.powerHistory(),visible);
    auto slotColor=[&](int slot){return style.colors[size_t(slot)%style.colors.size()];};
    ink.gfx.fillRectScreen(0,0,320,200,ink.color(8));
    ink.gfx.drawRectScreen(4,9,312,184,ink.color(0));
    for (const auto& t:plot.ticks) {
        ink.gfx.drawLineScreen(t.x,9,t.x,192,ink.color(0));
        if (t.label) ink.text(t.x-4,194,style.date(t.turn,locale,true),15,false,false,320,"small");
    }
    for (size_t i=0;i<visible.size();++i) if (visible[i]) {
        const auto key="civilization_adjective."+nations[i];
        auto name=locale.text(key);
        if (name==key) name=nations[i];
        ink.text(8,4+8*int(i+1),name,slotColor(int(i+1)));
    }
    ink.text(100,2,locale.text("graph.title"),15,true);
    for (const auto& l:plot.lines) {
        const auto color=ink.color(slotColor(l.slot));
        if (l.x1==l.x2 || l.y1==l.y2)
            ink.gfx.fillRectScreen(std::min(l.x1,l.x2),std::min(l.y1,l.y2),1+std::abs(l.x2-l.x1),1+std::abs(l.y2-l.y1),color);
        else plotGraphPixels(l,[&](int x,int y){ink.gfx.fillRectScreen(x,y,1,1,color);});
    }
}

std::string localized(const scrp::Localization& locale,const std::string& key,const std::string& fallback) {
    const auto value=locale.text(key);
    return value==key ? fallback : value;
}

void reportHeader(const Game& game,const scrp::Localization& locale,const ReportInk& ink,const char* title,int background) {
    ink.gfx.fillRectScreen(0,0,320,200,ink.color(background));
    ink.text(160,2,locale.text(title),15,false,true);
    const auto& id=game.civilization();
    const auto nation=game.tribeName().empty() ? localized(locale,"civilization."+id,id) : game.tribeName();
    const auto& gov=game.government();
    ink.text(160,10,locale.text("report.realm",{{"realm",localized(locale,"report.realm."+gov,gov)},{"nation",nation}}),15,false,true);
    const auto year=game.year();
    const auto magnitude=year<0 ? uint64_t(-(year+1))+1 : uint64_t(year);
    ink.text(160,18,locale.text("report.leader",{{"title",localized(locale,"report.title."+gov,gov)},{"leader",game.leader()},
        {"date",locale.text(year<0 ? "replay.bc" : "replay.ad",{{"year",std::to_string(magnitude)}})}}),15,false,true);
}

void drawIntelligence(const Game& game,const ReplayStyle& style,const scrp::Localization& locale,
                      const ReportInk& ink,int subject) {
    reportHeader(game,locale,ink,"intelligence.report",1);
    auto nation=[&](int owner) {
        const auto& id=game.participant(owner)->civilization;
        return !owner && !game.tribeName().empty() ? game.tribeName() : localized(locale,"civilization."+id,id);
    };
    if (subject<0) {
        int row=0;
        for (int owner:intelligenceOwners(game)) {
            const int y=32+24*row++,slot=game.participant(owner)->slot;
            const auto color=style.colors.at(size_t(slot)%style.colors.size());
            ink.gfx.drawLineScreen(4,y-2,316,y-2,ink.color(9));
            const auto report=game.embassyReport(owner,true);
            if (!report) {ink.text(96,y,locale.text("intelligence.unrepresented"),color);continue;}
            ink.text(8,y,nation(owner)+": "+report->leader,15,true,false,150);
            auto facts=localized(locale,"government."+report->government,report->government)+", "+std::to_string(report->treasury)+"$";
            if (report->troops) facts+=locale.text("intelligence.unit_count",{{"count",std::to_string(*report->troops)}});
            ink.text(160,y,facts,color);
            int number=0;
            for (const auto& [other,peace]:report->relations) {
                const int x=16+96*(number%3),line=y+8+(number/3)*8;
                const auto label=nation(other)+":";
                ink.text(x,line,label,7);
                ink.text(x+ink.textWidth(label),line," "+locale.text(game.allied(owner,other) ? "intelligence.allied" :
                    peace ? "intelligence.peace_short" : "intelligence.war_short"),peace ? 15 : 12);
                ++number;
            }
            if (owner) {
                const int top=row*24+20;
                ink.gfx.fillRectScreen(281,top,37,9,ink.color(color));
                const auto light=ink.color(color<8 ? color+8 : 7),dark=ink.color(color<8 ? 8 : color-8);
                ink.gfx.drawLineScreen(281,top,318,top,light);
                ink.gfx.drawLineScreen(281,top,281,top+9,light);
                ink.gfx.drawLineScreen(282,top+9,318,top+9,dark);
                ink.gfx.drawLineScreen(318,top,318,top+9,dark);
                ink.text(300,top+2,locale.text("intelligence.info",{{"row",std::to_string(row)}}),color^8,false,true);
            }
        }
        return;
    }
    const auto report=game.embassyReport(subject);
    if (!report) return;
    ink.text(16,32,locale.text("intelligence.subject",{{"nation",nation(subject)}}),15,true);
    int y=44;
    auto line=[&](int x,const std::string& s,int color){ink.text(x,y,s,color);y+=8;};
    auto field=[&](int x,const std::string& key,std::vector<scrp::Localization::Argument> args,int base,int highlight) {
        args.emplace_back("highlight","\1");args.emplace_back("normal","\2");
        const auto value=locale.text(key,args);
        int color=base;size_t start=0;
        while (start<value.size()) {
            const auto end=value.find_first_of("\1\2",start);
            const auto run=value.substr(start,end-start);
            ink.text(x,y,run,color);x+=ink.textWidth(run);
            if (end==std::string::npos) break;
            color=value[end]=='\1' ? highlight : base;start=end+1;
        }
        y+=8;
    };
    field(16,"intelligence.leader",{{"title",locale.text("intelligence.title."+report->government)},{"leader",report->leader}},9,15);
    constexpr const char* traits[][2]={{"friendly","aggressive"},{"perfectionist","expansionistic"},{"militaristic","civilized"}};
    for (size_t i=0;i<report->traits.size();++i) if (report->traits[i])
        line(24,locale.text(std::string("intelligence.")+traits[i][report->traits[i]>0]),7);
    y+=4;
    field(16,"intelligence.capital",{{"city",report->capital.empty() ? locale.text("intelligence.no_capital") : report->capital}},9,15);
    field(16,"intelligence.government",{{"government",localized(locale,"government."+report->government,report->government)}},9,15);
    field(16,"intelligence.treasury",{{"gold",std::to_string(report->treasury)}},9,15);
    if (report->troops) {field(16,"intelligence.military",{{"count",std::to_string(*report->troops)}},9,15);y+=4;}
    line(16,locale.text("intelligence.affairs"),9);
    for (const auto& [other,peace]:report->relations)
        field(24,peace ? "intelligence.treaty" : "intelligence.hostile",{{"nation",nation(other)}},7,peace ? 15 : 12);
    y+=4;line(16,locale.text("intelligence.advances"),9);
    for (const auto& id:report->advances)
        line(24,localized(locale,"technology."+id,game.rules().technologies.at(size_t(game.rules().technology(id))).name),7);
}

void drawScience(const Game& game,const scrp::Localization& locale,const ReportInk& ink,
                 const Visuals& visuals,const std::function<void(int,int)>& scienceFace) {
    reportHeader(game,locale,ink,"report.science",1);
    // The report draws the last tally below the breakthrough threshold.
    const auto cost=game.researchCost()-(game.year()<0 ? 1u : 2u);
    const auto step=std::clamp<uint64_t>(2432/(std::min<uint64_t>(cost,2432)+1),1,64);
    const auto span=std::min<uint64_t>(cost,2432)*step;
    const int width=std::clamp(int(span/8)+8,8,304),left=160-width/2;
    if (left>40) scienceFace(278,2);
    ink.gfx.fillRectScreen(left,25,width,16,ink.color(9));
    const auto tally=std::min(game.research(),cost);
    const auto bulb=visuals.cityResources.find("science");
    // Several beakers can occupy the same pixel column on large, modded scales.
    for (int dx=0;dx<width-7 && bulb!=visuals.cityResources.end();++dx) {
        const auto first=(uint64_t(dx)*8+step-1)/step;
        if (first>=tally) break;
        if (first*step/8==uint64_t(dx)) ink.icon(bulb->second,left+dx,33,11);
    }
    const auto& rules=game.rules();
    auto name=[&](int index) {
        const auto& tech=rules.technologies.at(size_t(index));
        return localized(locale,"technology."+tech.id,tech.name);
    };
    const int target=rules.technology(game.researchTarget());
    if (target>=0) {
        const auto text=locale.text("report.researching",{{"advance",name(target)}});
        ink.text(161,26,text,0,false,true);ink.text(160,26,text,15,false,true);
    }
    int row=0;
    for (int index:rules.research.offerOrder) {
        if (index<0) continue;
        const auto& id=rules.technologies.at(size_t(index)).id;
        if (!game.knownTechnologies().count(id)) continue;
        ink.text(8+100*(row%3),42+7*(row/3),name(index),game.technologyOrigin(id)==0 ? 15 : 11);
        if (++row==66) break;
    }
}

int ownerColor(const Game& game,const ReplayStyle& style,int owner) {
    const auto* p=game.participant(owner);
    return style.colors.at(size_t(p ? p->slot : 0)%style.colors.size());
}
std::string nationAdjective(const Game& game,const scrp::Localization& loc,int owner) {
    const auto* p=game.participant(owner);
    return p ? localized(loc,"civilization_adjective."+p->civilization,p->civilization) : loc.text("civilization.barbarians");
}
std::string number(uint64_t n) {
    std::string s=std::to_string(n);
    for (int i=int(s.size())-3;i>0;i-=3) s.insert(size_t(i),",");
    return s;
}
void citizens(const City& c,const CityOutput& o,const CityEconomy& economy,const Visuals& v,const ReportInk& ink,int x,int y,int width) {
    const uint64_t workers=o.worked.size(),content=workers-o.happy-o.unhappy;
    const uint64_t n=std::min<uint64_t>(width,c.population);
    const int step=std::min(7,width/int(std::max<uint64_t>(1,n)));
    for (uint64_t j=0;j<n;++j) {
        const SpriteLayer* face;
        if (j<o.happy) face=&v.happyCitizens[size_t(j%2)];
        else if (j<o.happy+content) face=&v.citizens[size_t((j-o.happy)%2)];
        else if (j<workers) face=&v.unhappyCitizens[size_t((j-o.happy-content)%2)];
        else {
            face=&v.specialists[size_t(c.specialistAt(j-workers,economy))];
        }
        const int gap=(j>=o.happy ? 2 : 0)+(j>=o.happy+content && content ? 2 : 0)+(j>=workers ? 4 : 0);
        ink.icon(*face,x+int(j)*step+gap,y,15);
    }
}
void buildingIcon(const Visuals& v,const ReportInk& ink,const std::string& id,int x,int y) {
    const auto it=v.buildingIcons.find(id);
    if (it!=v.buildingIcons.end()) {
        const auto& icon=it->second;
        ink.gfx.fillRectScreen(x,y,icon.source.w,icon.source.h,ink.color(0));
        ink.icon(icon,x,y,14);
    }
}

void drawDomestic(ReportPage page,int sheet,const Game& game,const scrp::Localization& loc,const ReportInk& ink,
                  const Visuals& visuals,const scrp::JsonValue& binding) {
    const auto slots=reportCities(game,true);const auto output=game.reportCityOutputs();
    const int rows=page==ReportPage::Cities ? 20 : page==ReportPage::Trade ? 18 : 16;
    const bool trade=page==ReportPage::Trade,mood=page==ReportPage::Attitude;
    reportHeader(game,loc,ink,trade ? "info.trade" : mood ? "info.attitude" : "info.city_status",trade ? 2 : mood ? 9 : 8);
    if (trade && !sheet) ink.text(8,32,loc.text("info.city_trade"));
    int y=trade ? 40 : 32;
    for (size_t i=size_t(sheet*rows);i<std::min(slots.size(),size_t((sheet+1)*rows));++i) {
        const auto& c=game.cities()[slots[i]];const auto& o=output[slots[i]];
        ink.text(mood || trade ? 16 : 8,y,trade ? dosCaption(c.name,62,ink.art,"body") : c.name+(mood ? ":" : ""),15,trade,false,trade ? 62 : 70);
        if (mood) {
            citizens(c,o,game.rules().economy,visuals,ink,80+int(i%2)*4,y-3,124);
            int x=212;ink.gfx.fillRectScreen(x,y-1,90,10,ink.color(11));
            for (const auto& id:binding["mood_buildings"].array) if (c.buildings.count(id.str)) {
                buildingIcon(visuals,ink,id.str,x,y-1);x+=18;
            }
        } else if (trade) {
            ink.text(80,y," "+(o.disorder ? loc.text("info.disorder") :
                std::to_string(o.luxuries)+"\\/"+std::to_string(o.taxes)+"$/"+std::to_string(o.science)+"~"),10);
        } else {
            ink.text(80,y,std::to_string(c.population)+"-"+std::to_string(o.food)+"{ "+std::to_string(o.grossShields)+"| "+std::to_string(o.trade)+"}");
            if (const auto* p=game.rules().product(c.production)) {
                const bool unit=game.rules().unit(p->id)>=0;
                auto name=localized(loc,(unit ? "unit." : "building.")+p->id,p->name);
                if (!unit) name=dosCaption(std::move(name),96,ink.art,"body");
                ink.text(172,y,name);
                ink.text(172+ink.textWidth(name),y," ("+std::to_string(c.shields)+"/"+std::to_string(p->cost)+")",7);
            }
        }
        y+=mood ? 10 : 8;
    }
    if (sheet+1<reportPageCount(page,game)) return;
    if (mood) {
        uint64_t happy=0,unhappy=0,total=0;
        for (auto i:slots) {total+=game.cities()[i].population;happy+=output[i].happy;unhappy+=output[i].unhappy;}
        auto percent=[&](uint64_t n) {
            if (total) for (int p=100;p>0;--p) {
                const auto threshold=total/100*p+(total%100*p+99)/100;
                if (n>=threshold) return std::to_string(p);
            }
            return std::string("0");
        };
        const auto pop=game.population();
        ink.text(16,std::min(192,y+8),loc.text("info.moods",{{"people",pop.inhabitants ? number(*pop.inhabitants) : "..."},{"happy",percent(happy)},
            {"content",percent(total-happy-unhappy)},{"unhappy",percent(unhappy)}}));
    } else if (trade) {
        uint64_t income=0,science=0,costTotal=0;
        for (size_t i:slots) if (!output[i].disorder) {income+=output[i].taxes;science+=output[i].science;}
        if (game.hasWonder(binding["discovery_wonder"].str)) science+=science/2;
        ink.text(8,y+4,loc.text("info.income",{{"value",std::to_string(income)}}),10);
        if (const auto turns=game.discoveryForecast(science);turns && y<180)
            ink.text(8,y+12,loc.text("info.discoveries",{{"value",std::to_string(*turns)}}),10);
        ink.text(160,32,loc.text("info.maintenance"));
        y=40;
        for (const auto& b:game.rules().buildings) {
            const auto cost=buildingMaintenance(b,game.technologyEffect("barracks_maintenance"));
            if (!cost) continue;
            size_t n=0;for (auto i:slots) n+=game.cities()[i].buildings.count(b.id);
            if (!n) continue;
            costTotal+=n*cost;
            if (y<180) {ink.text(160,y,std::to_string(n)+" "+localized(loc,"building."+b.id,b.name)+", "+std::to_string(n*cost)+"$",14);y+=8;}
        }
        ink.text(160,y+4,loc.text("info.cost",{{"value",std::to_string(costTotal)}}),14);
    }
}

void drawMilitary(bool losses,int sheet,const Game& game,const ReplayStyle& style,const scrp::Localization& loc,
                  const ReportInk& ink,const Visuals& v) {
    reportHeader(game,loc,ink,losses ? "info.losses" : "info.military",losses ? 4 : 1);
    const auto& types=game.rules().units;
    const auto active=game.reportedActiveForces();
    std::vector<int> building(types.size());
    for (const auto& c:game.cities()) if (!c.owner) {
        const int type=game.rules().unit(c.production);if (type>=0) ++building[size_t(type)];
    }
    std::vector<const StartingCivilization*> nations;
    for (const auto& p:game.participants()) if (p.owner) nations.push_back(&p);
    std::sort(nations.begin(),nations.end(),[](auto a,auto b){return a->slot<b->slot;});
    const int rows=losses ? 24 : 18;int row=0,y=losses ? 28 : 32;
    for (size_t i=0;i<types.size();++i) {
        const auto& u=types[i];
        if (losses) {
            if (u.ability=="caravan" || (!game.combatLosses(0,int(i)) && !game.combatLosses(game.barbarianOwner(),int(i)) &&
                std::none_of(nations.begin(),nations.end(),[&](auto p){return game.combatLosses(p->owner,int(i));}))) continue;
        } else if (active[i]<=0 && !building[i]) continue;
        if (row++/rows!=sheet) continue;
        ink.gfx.drawLineScreen(36,y-(losses ? 1 : 2),319,y-(losses ? 1 : 2),ink.color(losses ? 8 : 9));
        const auto sprite=v.units.find(u.id);
        if (sprite!=v.units.end()) {
            const int x=2+16*((row-1)&1);
            if (ink.art) {
                if (!ink.art->draw(ink.gfx,sprite->second,x,y-4,16,{255,255,255,255},game.civilization()))
                    throw std::runtime_error(SDL_GetError());
            } else ink.icon(sprite->second,x,y-4,7);
        }
        ink.text(36,y,localized(loc,"unit."+u.id,u.name));
        if (losses) {
            if (const auto n=game.combatLosses(0,int(i))) ink.text(104,y,std::to_string(n),12);
            const auto* human=game.participant(0);
            for (auto p:nations) if (const auto n=game.combatLosses(p->owner,int(i)))
                ink.text(104+28*(p->slot-(human && p->slot>human->slot)),y,std::to_string(n),ownerColor(game,style,p->owner));
        } else {
            ink.text(112,y,"("+std::to_string(u.attack)+"/"+std::to_string(u.defense)+"/"+std::to_string(u.movement/3)+")",11);
            if (active[i]>0) ink.text(168,y,loc.text("info.active",{{"n",std::to_string(active[i])}}));
            if (building[i]) ink.text(232,y,loc.text("info.in_production",{{"n",std::to_string(building[i])}}),11);
        }
        y+=losses ? 7 : 9;
    }
    if (losses) ink.gfx.drawRectScreen(100,25,19,y-24,ink.color(ownerColor(game,style,0)));
}
void drawWorldCities(ReportPage page,int sheet,const Game& game,const ReplayStyle& style,const scrp::Localization& loc,
                     const ReportInk& ink,const Visuals& v) {
    const bool wonders=page==ReportPage::Wonders;
    ink.gfx.fillRectScreen(0,0,320,200,ink.color(3));
    ink.text(wonders ? 100 : 80,12,loc.text(wonders ? "info.wonders" : "info.top_cities"),15,true);
    int y=32;
    if (wonders) {
        int number=0,row=0;
        for (const auto& b:game.rules().buildings) if (b.category=="wonder") {
            ++number;
            const auto city=std::find_if(game.cities().begin(),game.cities().end(),[&](const City& c){return c.buildings.count(b.id);});
            if (city==game.cities().end() && !game.markedWonder(b.id)) continue;
            if (row++/7!=sheet) continue;
            const auto name=localized(loc,"building."+b.id,b.name);int color=style.colors.front();
            std::string title;
            if (city==game.cities().end()) title=loc.text("info.destroyed",{{"wonder",name}});
            else {
                color=ownerColor(game,style,city->owner);
                title=loc.text(number<=7 ? "info.ancient_wonder" : "info.later_wonder",
                     {{"wonder",name},{"city",city->name},{"nation",nationAdjective(game,loc,city->owner)}});
            }
            ink.gfx.drawRectScreen(8,y,304,16,ink.color(color));buildingIcon(v,ink,b.id,16,y+3);ink.text(40,y+5,title,15,false,false,270);y+=24;
        }
    } else {
        const auto outputs=game.reportCityOutputs();int rank=0;
        for (auto i:leadingCities(game,outputs)) {
            const auto& c=game.cities()[i];const int color=ownerColor(game,style,c.owner);
            ink.gfx.drawRectScreen(8,y,303,25,ink.color(color));
            ink.text(160,y+3,std::to_string(++rank)+". "+c.name+" ("+nationAdjective(game,loc,c.owner)+")",color,false,true);
            citizens(c,outputs[i],game.rules().economy,v,ink,48,y+10,160);
            int x=56+8*int(std::min<uint64_t>(c.population,20));
            for (const auto& b:game.rules().buildings) if (b.category=="wonder" && c.buildings.count(b.id) && x<293) {
                buildingIcon(v,ink,b.id,x,y+12);x+=19;
            }
            y+=32;
        }
    }
}

void drawWorldMap(const Game& game,const ReplayStyle& style,const ReportInk& ink,const scrp::JsonValue& binding) {
    ink.gfx.fillRectScreen(0,0,320,200,ink.color(0));
    const auto& rules=game.rules();int minY=rules.height,maxY=-1;
    auto include=[&](const auto& u){if (!u.owner) {minY=std::min(minY,u.y);maxY=std::max(maxY,u.y);}};
    for (const auto& c:game.cities()) include(c);
    for (const auto& u:game.units()) include(u);
    for (int x=0;x<rules.width;++x) if (game.exploredBy(0,x,0) || game.exploredBy(0,x,rules.height-1)) {minY=0;maxY=rules.height-1;break;}
    const int dy=maxY<0 ? 0 : rules.height/2-(maxY+minY)/2;
    int meridian=game.mapMeridian();for (const auto& c:game.cities()) if (c.id==game.capital()) meridian=c.x;
    const int dx=rules.width/2-meridian;
    const auto& art=binding["world_tiles"];std::map<int,int> cells;
    for (size_t i=0;i<art["order"].size();++i) cells.emplace(rules.terrain(art["order"].at(i).str),int(i));
    auto rect=[&](int x,int y){
        const int sx=game.wrap(int64_t(x)+dx),sy=y+dy;
        const int x1=int(int64_t(sx)*320/rules.width),y1=int(int64_t(sy)*200/rules.height);
        return SDL_Rect{x1,y1,int(int64_t(sx+1)*320/rules.width)-x1,int(int64_t(sy+1)*200/rules.height)-y1};
    };
    for (int y=0;y<rules.height;++y) for (int x=0;x<rules.width;++x) {
        const auto& t=*game.tile(x,y);if (!t.explored || y+dy<0 || y+dy>=rules.height) continue;
        const auto& terrain=rules.terrains[size_t(t.terrain)];const auto dst=rect(x,y);if (!dst.w || !dst.h) continue;
        const auto idx=cells.find(t.terrain);
        if (ink.art && idx!=cells.end()) {
            SpriteLayer patch{art["atlas"].str,{art["origin"].at(0).asInt()+4*idx->second,art["origin"].at(1).asInt()+4*((x+y)&1),4,4},{0,0,dst.w,dst.h}};
            if (!ink.art->draw(ink.gfx,patch,dst.x,dst.y,16)) throw std::runtime_error(SDL_GetError());
        } else ink.gfx.fillRectScreen(dst.x,dst.y,dst.w,dst.h,{Uint8(terrain.color[0]),Uint8(terrain.color[1]),Uint8(terrain.color[2]),255});
    }
    std::set<std::pair<int,int>> townSites;
    for (const auto& c:game.cities()) {
        townSites.emplace(c.x,c.y);
        if (!game.exploredBy(0,c.x,c.y) || (c.owner && !c.lastSeenPopulation.value_or(0))) continue;
        const auto r=rect(c.x,c.y);ink.gfx.fillRectScreen(r.x,r.y,r.w,r.h,ink.color(ownerColor(game,style,c.owner)));
    }
    for (const auto& u:game.units()) if (!townSites.count({u.x,u.y}) && game.exploredBy(0,u.x,u.y) && (!u.owner || game.seesUnit(0,u))) {
        const auto r=rect(u.x,u.y);const int w=std::max(1,r.w*3/4),h=std::max(1,r.h*3/4);
        ink.gfx.fillRectScreen(r.x+r.w-w,r.y+r.h-h,w,h,ink.color(0));ink.gfx.fillRectScreen(r.x,r.y,w,h,ink.color(ownerColor(game,style,u.owner)));
    }
}

void drawDemographics(const Game& game,const ReplayStyle& style,const scrp::Localization& loc,const ReportInk& ink,const scrp::JsonValue& binding) {
    const auto rows=demographics(game,game.reportCityOutputs(),binding);
    ink.gfx.fillRectScreen(0,0,320,200,ink.color(1));
    ink.text(160,4,loc.text("info.demographics",{{"nation",nationAdjective(game,loc,0)}}),15,false,true);
    for (size_t i=0;i<rows.size();++i) {
        const auto& row=rows[i];const int y=24+12*int(i);const auto id="info.metric."+std::to_string(i);
        auto value=[&](int64_t n,bool leader){
            if (i==1) return (n>INT64_MAX/10000 ? number(uint64_t(n))+" Р“вЂ” 10000" : number(uint64_t(n)*10000));
            if (i==9 && !leader) return std::to_string(n/10)+"."+std::to_string(std::abs(n%10));
            return std::to_string(n);
        };
        ink.gfx.drawLineScreen(4,y-3,316,y-3,ink.color(9));
        ink.text(8,y,loc.text(id),15,true);
        ink.text(104,y,loc.text(id+".value",{{"v",value(row.value,false)}}));
        ink.text(192,y,loc.text("info.rank."+std::to_string(std::min(4,row.rank)),{{"n",std::to_string(row.rank)}}),15,true);
        if (row.leader && game.embassies().count(row.leader)) {
            const auto other="("+nationAdjective(game,loc,row.leader)+": "+loc.text(id+".short",{{"v",value(row.leaderValue,true)}})+")";
            const int width=ink.art ? ink.art->textWidth(other) : int(other.size())*4;
            ink.text(std::max(213,318-width),y,other,ownerColor(game,style,row.leader));
        }
    }
}

void drawScore(const Game& game,const scrp::Localization& locale,const ReportInk& ink,const Visuals& visuals) {
    const auto& rules=game.rules();
    const auto& p=rules.civilizationScore;
    reportHeader(game,locale,ink,"report.score",3);
    const auto& id=game.civilization();
    const auto nation=localized(locale,"civilization."+id,id);
    const auto year=game.year();
    if (game.continuedAfterYearLimit()) {ink.text(160,100,locale.text("report.completed"),15,false,true);return;}
    ScoreDetails details;
    CivilizationScore score;
    uint64_t total=0,ship=0;
    bool possibleShip=false;
    try {
        score=game.calculateScore(&details);
        if (game.recordedScore()) score=*game.recordedScore();
        total=game.finalScore().value_or(score.total(p));
        if (const auto landing=game.projectedLanding();landing && landing->success && landing->population) {
            auto flight=score;
            flight.shipPopulation=landing->population;flight.shipSuccess=landing->success;
            ship=flight.shipBonus(p);possibleShip=landing->year!=year;
        }
    } catch (const std::runtime_error&) {ink.text(160,100,locale.text("notice.economy_overflow"),15,true,true);return;}
    const auto adjective=localized(locale,"civilization_adjective."+id,nation);
    const auto flight=game.projectedLanding();
    const bool hasShip=flight && flight->population && flight->success;
    const auto layout=scoreLayout(details,hasShip,score.pollution || score.peaceTurns || score.future);
    auto section=[&](int y,const char* key,uint64_t points) {
        ink.text(16,y,locale.text(key,{{"nation",adjective},{"points",std::to_string(points)}}),15,true);
    };
    section(26,"report.citizens",score.citizens);
    for (const auto& c:layout.portraits) {
        const auto& sprite=c.sprite<2 ? visuals.happyCitizens[size_t(c.sprite)] : c.sprite<4 ? visuals.citizens[size_t(c.sprite-2)] :
            c.sprite<6 ? visuals.unhappyCitizens[size_t(c.sprite-4)] : visuals.specialists[size_t(c.sprite-6)];
        ink.icon(sprite,c.x,c.y,7+c.sprite);
    }
    if (layout.moreCitizens) ink.text(298,layout.achievementsY-12,"...");
    section(layout.achievementsY,"report.achievements",score.wonders*p.wonderPoints);
    for (const auto& w:layout.wonders) {
        const auto& building=rules.buildings.at(w.building);
        buildingIcon(visuals,ink,building.id,w.x,w.y);
        ink.text(w.x+20,w.y+2,localized(locale,"building."+building.id,building.name),11,false,false,131);
    }
    if (layout.moreWonders) ink.text(298,layout.totalY-10,"...");
    if (hasShip) ink.text(16,layout.shipY,locale.text(possibleShip ? "report.ship_possible" : "report.ship",{{"points",std::to_string(ship)}}),15,true);
    std::string bonuses;
    auto bonus=[&](const char* key,uint64_t n){return locale.text(key,{{"points",std::to_string(n)}});};
    if (score.pollution) bonuses=bonus("report.pollution",score.pollution*p.pollutionPenalty)+"   ";
    if (score.peaceTurns) bonuses+=bonus("report.peace",score.peaceBonus(p))+" ";
    if (score.future) bonuses+=bonus("report.future",score.future*p.futurePoints);
    if (!bonuses.empty() && layout.bonusesY) ink.text(16,layout.bonusesY,bonuses,15,true);
    ink.text(16,layout.totalY,locale.text("report.total",{{"points",std::to_string(total)}}),15,true);
    ink.gfx.fillRectScreen(35,192,250,7,ink.color(8));
    const int length=int(std::min<uint64_t>(250,total/4));
    if (length) ink.gfx.fillRectScreen(35,192,length,7,ink.color(11));
}
}

int reportPageCount(ReportPage page,const Game& game) {
    size_t count=0;int rows=1;
    if (page==ReportPage::Cities || page==ReportPage::Trade || page==ReportPage::Attitude) {
        count=std::count_if(game.cities().begin(),game.cities().end(),[](const City& c){return !c.owner;});
        rows=page==ReportPage::Cities ? 20 : page==ReportPage::Trade ? 18 : 16;
    } else if (page==ReportPage::Wonders) {
        for (const auto& b:game.rules().buildings) if (b.category=="wonder" && (game.markedWonder(b.id) ||
            std::any_of(game.cities().begin(),game.cities().end(),[&](const City& c){return c.buildings.count(b.id);}))) ++count;
        rows=7;
    } else if (page==ReportPage::Military || page==ReportPage::Losses) {
        std::set<int> types;
        if (page==ReportPage::Military) {
            const auto active=game.reportedActiveForces();
            for (size_t i=0;i<active.size();++i) if (active[i]>0) types.insert(int(i));
            for (const auto& c:game.cities()) if (!c.owner) {const int i=game.rules().unit(c.production);if (i>=0) types.insert(i);}
            rows=18;
        } else {
            for (size_t i=0;i<game.rules().units.size();++i) if (game.rules().units[i].ability!="caravan") {
                if (game.combatLosses(game.barbarianOwner(),int(i))) types.insert(int(i));
                for (const auto& p:game.participants()) if (game.combatLosses(p.owner,int(i))) types.insert(int(i));
            }
            rows=24;
        }
        count=types.size();
    }
    return count ? 1+int((count-1)/size_t(rows)) : 1;
}
void paintCampaignReport(ReportPage page,const Game& game,const ReplayStyle& style,const scrp::Localization& locale,
                         scrp::Gfx& gfx,const MapArt* art,const Visuals& visuals,const std::function<void(int,int,const std::string&)>& face,const scrp::JsonValue& binding,int sheet,int dossierOwner) {
    const ReportInk ink{gfx,art};
    if (page==ReportPage::Intelligence || page==ReportPage::Dossier) drawIntelligence(game,style,locale,ink,page==ReportPage::Dossier ? dossierOwner : -1);
    else if (page==ReportPage::Cities || page==ReportPage::Trade || page==ReportPage::Attitude) {
        drawDomestic(page,sheet,game,locale,ink,visuals,binding);
        if (page==ReportPage::Trade && !sheet) face(278,2,"domestic");
    } else if (page==ReportPage::Military || page==ReportPage::Losses) {
        drawMilitary(page==ReportPage::Losses,sheet,game,style,locale,ink,visuals);
        if (page==ReportPage::Military) face(278,2,"military");
    } else if (page==ReportPage::Wonders || page==ReportPage::TopCities) drawWorldCities(page,sheet,game,style,locale,ink,visuals);
    else if (page==ReportPage::WorldMap) drawWorldMap(game,style,ink,binding);
    else if (page==ReportPage::Demographics) drawDemographics(game,style,locale,ink,binding);
    else if (page==ReportPage::Science) drawScience(game,locale,ink,visuals,[&](int x,int y){face(x,y,"science");});
    else if (page==ReportPage::Power) drawGraph(game,style,locale,ink);
    else if (page==ReportPage::Score) drawScore(game,locale,ink,visuals);
}
}
