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
    void text(int x,int y,const std::string& value,int ink=15,bool shadow=false,bool center=false,int width=320,
              const char* font="body") const {
        if (center) x=std::max(0,x-(art ? art->textWidth(value,font) : int(value.size())*4)/2);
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
            const auto report=game.embassyReport(owner);
            if (!report) {ink.text(96,y,locale.text("intelligence.unrepresented"),color);continue;}
            ink.text(8,y,nation(owner)+": "+report->leader,15,true,false,150);
            auto facts=localized(locale,"government."+report->government,report->government)+", "+std::to_string(report->treasury)+"$";
            if (report->troops) facts+=locale.text("intelligence.unit_count",{{"count",std::to_string(*report->troops)}});
            ink.text(160,y,facts,color);
            int number=0;
            for (const auto& [other,peace]:report->relations) {
                ink.text(16+96*(number%3),y+8+(number/3)*8,nation(other)+": "+locale.text(game.allied(owner,other) ? "intelligence.allied" : peace ? "intelligence.peace_short" : "intelligence.war_short"),7,false,false,95);
                ++number;
            }
            if (owner) {
                const int top=row*24+20;
                ink.gfx.fillRectScreen(281,top,38,10,ink.color(color));
                ink.gfx.drawRectScreen(281,top,38,10,ink.color(0));
                ink.text(300,top+1,locale.text("intelligence.info",{{"row",std::to_string(row)}}),0,false,true);
            }
        }
        return;
    }
    const auto report=game.embassyReport(subject);
    if (!report) return;
    ink.text(16,32,locale.text("intelligence.subject",{{"nation",nation(subject)}}),15,true);
    int y=44;
    auto line=[&](int x,const std::string& s,int color){ink.text(x,y,s,color);y+=8;};
    line(16,locale.text("intelligence.leader",{{"title",locale.text("intelligence.title."+report->government)},{"leader",report->leader}}),9);
    constexpr const char* traits[][2]={{"friendly","aggressive"},{"perfectionist","expansionistic"},{"militaristic","civilized"}};
    for (size_t i=0;i<report->traits.size();++i) if (report->traits[i])
        line(24,locale.text(std::string("intelligence.")+traits[i][report->traits[i]>0]),7);
    y+=4;
    line(16,locale.text("intelligence.capital",{{"city",report->capital.empty() ? locale.text("intelligence.no_capital") : report->capital}}),9);
    line(16,locale.text("diplomacy.government",{{"government",localized(locale,"government."+report->government,report->government)}}),9);
    line(16,locale.text("intelligence.treasury",{{"gold",std::to_string(report->treasury)}}),9);
    if (report->troops) {line(16,locale.text("intelligence.military",{{"count",std::to_string(*report->troops)}}),9);y+=4;}
    line(16,locale.text("intelligence.affairs"),9);
    for (const auto& [other,peace]:report->relations)
        line(24,locale.text(peace ? "intelligence.treaty" : "intelligence.hostile",{{"nation",nation(other)}}),7);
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
        if (const auto& landing=game.spaceshipLanding();landing && landing->success && landing->population) {
            auto flight=score;
            flight.shipPopulation=landing->population;flight.shipSuccess=landing->success;
            ship=flight.shipBonus(p);possibleShip=landing->year!=year;
        }
    } catch (const std::runtime_error&) {ink.text(160,100,locale.text("notice.economy_overflow"),15,true,true);return;}
    const auto adjective=localized(locale,"civilization_adjective."+id,nation);
    const bool hasShip=game.spaceshipLanding() && game.spaceshipLanding()->population && game.spaceshipLanding()->success;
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
        if (const auto i=visuals.buildingIcons.find(building.id);i!=visuals.buildingIcons.end()) ink.icon(i->second,w.x,w.y,14);
        ink.text(w.x+20,w.y+2,localized(locale,"building."+building.id,building.name),11,false,false,131);
    }
    if (layout.moreWonders) ink.text(298,layout.totalY-10,"...");
    if (hasShip) ink.text(16,layout.shipY,locale.text(possibleShip ? "report.ship_possible" : "report.ship",{{"points",std::to_string(ship)}}),15,true);
    std::string bonuses;
    auto bonus=[&](const char* key,uint64_t n){return locale.text(key,{{"points",std::to_string(n)}});};
    if (score.pollution) bonuses=bonus("report.pollution",score.pollution*p.pollutionPenalty)+"   ";
    if (score.peaceTurns) bonuses+=bonus("report.peace",score.peaceBonus(p))+" ";
    if (score.future) bonuses+=bonus("report.future",score.future*p.futurePoints);
    if (!bonuses.empty()) ink.text(16,layout.bonusesY,bonuses,15,true);
    ink.text(16,layout.totalY,locale.text("report.total",{{"points",std::to_string(total)}}),15,true);
    ink.gfx.fillRectScreen(35,192,250,7,ink.color(8));
    const int length=int(std::min<uint64_t>(250,total/4));
    if (length) ink.gfx.fillRectScreen(35,192,length,7,ink.color(11));
}
}

void paintCampaignReport(ReportPage page,const Game& game,const ReplayStyle& style,const scrp::Localization& locale,
                         scrp::Gfx& gfx,const MapArt* art,const Visuals& visuals,const std::function<void(int,int)>& scienceFace,int dossierOwner) {
    const ReportInk ink{gfx,art};
    if (page==ReportPage::Intelligence || page==ReportPage::Dossier) drawIntelligence(game,style,locale,ink,page==ReportPage::Dossier ? dossierOwner : -1);
    else if (page==ReportPage::Science) drawScience(game,locale,ink,visuals,scienceFace);
    else if (page==ReportPage::Power) drawGraph(game,style,locale,ink);
    else if (page==ReportPage::Score) drawScore(game,locale,ink,visuals);
}
}
