#include "CityDisplay.h"
#include "CityPanorama.h"
#include <stdexcept>

namespace firstdawn {
void drawCityOverview(scrp::Gfx& gfx,const Game& game,const City& city,const Rect& pane,const MapArt* art,bool reveal) {
    const auto& rules=game.rules();
    const int left=pane.x+(pane.w-121)/2,top=pane.y+11+(pane.h-92)/2;
    const SDL_Color fallback[]={{0,0,0,255},{0,0,170,255},{0,170,0,255},{170,170,170,255},
                                {85,85,255,255},{85,255,85,255},{255,255,255,255}};
    auto color=[&](int index) {return art ? art->paletteColor(index) : fallback[index<3 ? index : index==7 ? 3 : index==9 ? 4 : index==10 ? 5 : 6];};
    const int capital=game.mapMeridian();
    auto wrap=[&](int64_t x){return int((x%rules.width+rules.width)%rules.width);};
    gfx.fillRectScreen(left,top,120,75,color(0));
    constexpr int offsetX[]={0,2,0,1},offsetY[]={-1,0,1,2};
    for (int row=0;row<50;++row) for (int col=0;col<80;++col) {
        const int x=wrap(capital+int64_t(col)*rules.width/80-rules.width/2),y=int(int64_t(row)*rules.height/50);
        const auto* tile=game.tile(x,y);
        if (!tile || (!reveal && !game.exploredBy(0,x,y))) continue;
        const int part=(row%2)*2+col%2;
        gfx.fillRectScreen(left+(col/2)*3+offsetX[part],top+1+(row/2)*3+offsetY[part],2,2,color(rules.terrains[tile->terrain].land ? 2 : 1));
    }
    gfx.drawRectScreen(left-1,top,122,76,color(9));
    auto mark=[&](int x,int y,int index) {
        const int col=int(int64_t(wrap(int64_t(x)-capital+rules.width/2))*80/rules.width),row=int(int64_t(y)*50/rules.height);
        gfx.fillRectScreen(left+3*col/2,top+1+3*row/2,2,2,color(index));
    };
    for (const auto& unit:game.units()) if (unit.owner==city.owner && unit.home==city.id) mark(unit.x,unit.y,7);
    for (const auto id:city.tradeRoutes) for (const auto& other:game.cities()) if (other.id==id) mark(other.x,other.y,10);
    mark(city.x,city.y,15);
}

int panoramaConstructionMode(const PanoramaVisual& style,const std::string& id) {
    auto building=std::find(style.buildings.begin(),style.buildings.end(),id);
    if (building!=style.buildings.end()) return int(building-style.buildings.begin())+1;
    auto wonder=std::find(style.wonders.begin(),style.wonders.end(),id);
    return wonder==style.wonders.end() ? 0 : 25+int(wonder-style.wonders.begin());
}
void drawCityPanorama(scrp::Gfx& gfx,const Game& game,const City& city,const PanoramaVisual& style,
                      const MapArt* art,const std::string& date,bool residents,int construction) {
    PanoramaTown town;
    town.name=city.name;town.slot=city.planningSlot;town.discoveries=game.researchAdvanceCount(city.owner);town.population=city.population;
    for (size_t i=0;i<style.buildings.size();++i) town.improvements[i]=city.buildings.count(style.buildings[i])!=0;
    for (size_t i=0;i<style.wonders.size();++i) town.wonders[i+1]=city.buildings.count(style.wonders[i])!=0;
    auto sprite=[&](const std::string& sheet,Rect source,int x,int y) {
        auto found=style.atlases.find(sheet);
        if (art && found!=style.atlases.end()) {
            if (!art->drawNative(gfx,{found->second,source,{}},x,y)) throw std::runtime_error(SDL_GetError());
        } else if (sheet!="hill") gfx.fillRectScreen(x+source.w/3,y+source.h/2,std::max(2,source.w/3),std::max(2,source.h/2),{124,100,75,255});
    };
    gfx.fillRectScreen(0,0,320,200,art ? SDL_Color{0,0,0,255} : SDL_Color{125,154,90,255});
    sprite("hill",{0,0,320,200},0,0);
    const auto buildings=game.knows(style.buildingTechnology,city.owner) ? "modern" : "ancient";
    auto structure=[&](int index,int x,int y) {sprite(buildings,{(index/4)*50+1,(index%4)*50+1,49,49},x,y);};
    for (int i:{1,15,3,7}) if (town.wonders[i] && construction!=24+i) {
        auto r=style.wonderSources[size_t(i-1)];
        sprite("horizon",r,r.x+(r.x<10 ? -1 : 2)+(i==3 ? 80 : 0),i<=7 ? 0 : r.y-6);
    }
    if (town.improvements[18] && construction!=19) for (int x=town.wonders[7] ? 45 : 0;x<310;x+=45) structure(17,x,2);
    const int roadY=game.knows(style.roadTechnology,city.owner) ? 81 : 65;
    for (const auto& tile:arrangePanorama(town)) {
        const int x=tile.x*16+(tile.y%2)*8,y=tile.y*8,k=tile.style;
        if (tile.layer==PanoramaLayer::House)
            sprite("houses",{tile.era*64+1+(k%2)*32,1+(k/2)*32,31,31},x,y+26);
        else if (tile.layer==PanoramaLayer::Road)
            sprite("houses",{(k%8)*24,roadY+(k/8)*8,24,8},x-5,y+50);
        else if (construction>0 && (k==construction-2 || k==construction+24)) continue;
        else if (k<48) structure(k,std::max(0,x-9),y+16);
        else {
            const auto r=style.wonderSources.at(size_t(k-49));
            sprite("wonders",r,std::max(0,x-9),y+66-r.h);
        }
    }
    if (town.improvements[7] && construction!=8) {
        for (int x:{0,43,86,129,191,234,277}) structure(22,x,108);
        structure(6,142,108);
    }
    if (town.improvements[12] && construction!=13) {for (int x=0;x<310;x+=46) structure(21,x,115);structure(11,0,115);}
    auto title=[&](const std::string& text,int y) {
        if (!art) return;
        const int x=160-art->textWidth(text,"discovery")/2;
        art->drawText(gfx,x+1,y+1,text,{0,0,0,255},320,"discovery");
        art->drawText(gfx,x,y,text,{255,255,255,255},320,"discovery");
    };
    if (residents || construction==-3) {title(city.name,2);title(date,15);}
    if (!residents) return;
    const auto output=game.cityOutput(city.id);
    const int peopleY=game.knows(style.peopleTechnology) ? 1 : 52;
    const int pitch=int(std::min<uint64_t>(12,256/std::max<uint64_t>(1,city.population)));
    int x=24;
    auto people=[&](uint64_t n,int figure,bool alternate) {
        if (!n) return;
        const auto visible=pitch ? std::min<uint64_t>(n,320) : std::min<uint64_t>(n,2);
        for (uint64_t i=0;i<visible;++i) {
            const int variant=alternate ? int((pitch || n<2 ? i : n-visible+i)&1) : 0;
            sprite("citizens",{(figure+variant)*35+1,peopleY,34,50},x,140);x+=pitch;
        }
    };
    const auto experts=city.population-output.worked.size();
    people(output.happy,0,true);if (output.happy) x+=8;
    const auto content=city.population-experts-output.happy-output.unhappy;
    people(content,2,true);if (content) x+=8;
    people(output.unhappy,4,true);x+=12;
    for (uint64_t i=0;i<std::min<uint64_t>(experts,pitch ? 320 : 1);++i) {
        const auto role=city.specialistRoles.find(pitch ? i : experts-1);
        const int figure=role==city.specialistRoles.end() ? 8 : role->second==Specialist::Scientist ? 7 : 6;
        people(1,figure,false);
    }
}
void drawCityFounders(scrp::Gfx& gfx,const PanoramaVisual& style,const MapArt* art,const std::string& caption,int frame) {
    if (!art) {gfx.fillRectScreen(0,0,320,200,{125,154,90,255});return;}
    auto sprite=[&](const char* sheet,Rect source,int x,int y) {
        if (!art->drawNative(gfx,{style.atlases.at(sheet),source,{}},x,y)) throw std::runtime_error(SDL_GetError());
    };
    sprite("hill",{0,0,320,200},0,0);
    art->drawText(gfx,160-art->textWidth(caption,"discovery")/2,4,caption,{0,0,0,255},320,"discovery");
    for (int j=0;j<4;++j) {
        const int cell=(j+frame)%4;
        sprite("settlers",{1,1+16*cell,47,15},80+frame+13*j,120+(10*j)%16);
    }
}
void drawInvasion(scrp::Gfx& gfx,const PanoramaVisual& style,const MapArt* art,bool gunpowder,bool motor,int frame) {
    const auto sheet=style.atlases.find(gunpowder ? (motor ? "motor_invaders" : "gunpowder_invaders") : "early_invaders");
    const int cell=frame%10,height=gunpowder ? 60 : 65;
    const Rect source{(cell%4)*79+(gunpowder ? 0 : 1),(cell/4)*(height+1)+(gunpowder ? 2 : 1),78,height};
    for (int i=7;i>=0;--i) {
        const int x=frame*3-48*i;
        if (x<=-48 || x>=320) continue;
        if (art && sheet!=style.atlases.end()) {
            if (!art->drawNative(gfx,{sheet->second,source,{}},x,132)) throw std::runtime_error(SDL_GetError());
        } else gfx.fillRectScreen(x,132,24,height,{115,90,64,255});
    }
}

void drawCityProcession(scrp::Gfx& gfx,const PanoramaVisual& style,const MapArt* art,bool celebration,bool modern,int frame) {
    const char* sheet=celebration ? (modern ? "modern_love" : "love") : (modern ? "riot" : "early_riot");
    const int sw=modern || celebration ? 78 : 74,sh=modern && !celebration ? 63 : 65;
    constexpr int offsets[]={-96,-36,0,-56};
    for (int i=0;i<4;++i) {
        const int x=celebration ? 420-frame*3+offsets[i]*3/2 : -48+frame*3+offsets[i];
        if (x<=-48 || x>=320) continue;
        const int cell=(i*3+frame)%10,y=126+2*i;
        if (art) {
            const Rect region{(cell%4)*(sw+1)+1,(cell/4)*(sh+1)+1,sw,sh};
            if (!art->drawNative(gfx,{style.atlases.at(sheet),region,{}},x,y)) throw std::runtime_error(SDL_GetError());
        } else gfx.fillRectScreen(x,y,sw/3,sh,{135,88,52,255});
    }
}

}
