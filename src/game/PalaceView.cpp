#include "PalaceView.h"
#include "EndgameView.h"

namespace firstdawn {
namespace {
SDL_Rect castleTile(const scrp::JsonValue& art,int style,int tile) {
    const auto& r=art["cuts"].at(style==1 && tile>=3 ? tile+2 : tile);
    SDL_Rect src{r.at(0).asInt(),r.at(1).asInt(),r.at(2).asInt(),99};
    if (style!=1 || tile<3) {src.x+=(style&1)*160;src.y+=(style&2)*50;}
    return src;
}
}
void drawPalace(const PalaceSections& levels,const PalaceSections& styles,const scrp::JsonValue& art,const EndgameInk& ink) {
    if (levels[10]>0) ink.picture(art["gardens"].at(levels[10]-1).str,{0,0,320,65},{0,135,320,65},false);
    auto section=[&](int i,int tile,int x,int y,int rowFloor=-1) {
        const int floor=levels[i],style=styles[i];
        if (floor<0 || size_t(floor)>=art["floors"].size()) return;
        const auto src=castleTile(art,style,tile);
        if (rowFloor<0) rowFloor=floor;
        y+=rowFloor+art["rows"].at(rowFloor).at(style*5+tile).asInt();
        ink.picture(art["floors"].at(floor).str,src,{x,y,src.w,src.h},true);
    };
    int x=16-(levels[2]<0 ? 24 : 0)+(styles[4]==1),left=0,right=7;
    while (right>0 && levels[right]<0) --right;
    for (int i=1;i<=7;++i) {
        if (levels[i]<0) {x+=48;continue;}
        if (i==4) {
            if (styles[i]==1) --x;
            section(i,0,x-2,36);x+=48-(styles[i]==1);
        } else if (i<4 && (i==1 || levels[i-1]<0)) {
            if (i==3) section(i,levels[i] ? 1 : 2,x+25,36);
            if (styles[i]!=1 || i==3) section(i,3,x,36);
            x+=25+(i==3 ? 24 : 0);left=i;
        } else if (i>4 && (i==7 || levels[i+1]<0)) {
            if (i==5) {section(i,1,x,36);x+=24;}
            const int lift=styles[i]==1 && levels[i-1]>levels[i] ? levels[i-1]-levels[i]+1 : 0;
            section(i,4,x-(styles[i]==1 ? 3 : 2),36+lift);x+=25;
        } else {
            if (left && left+1==i && styles[i]==styles[left]) section(left,3,x+7,34,levels[i]);
            if (right-1==i && styles[i]==styles[right]) section(right,4,x+7,34,levels[i]);
            section(i,levels[i-1]>levels[i] || i==5 || levels[i-2]<0 ? 1 : 2,x,36);
            section(i,2,x+24,36);x+=48;
        }
    }
    if (left && styles[left]==1 && left!=3)
        section(left,3,48*left-36,36+levels[left+1]-levels[left]);
    for (int side=0;side<2;++side) {
        const int level=levels[9+2*side];
        if (level>0) {
            const int width=side ? 136 : 182;
            ink.picture(art["brush"].at(2*(level-1)+side).str,{0,0,width,95},{side ? 184 : 0,level>1 ? 94 : 105,width,95},true);
        }
    }
}

void drawPalaceStyles(const Game& game,int section,const std::string& heading,const scrp::JsonValue& art,const EndgameInk& ink) {
    const auto& heights=game.palaceHeights();
    const int floor=std::clamp(heights[section]+1,1,4);
    ink.fill({16,2,288,102},9);
    ink.text(160,3,heading,15,true,"body");
    for (int style=0;style<3;++style) {
        int x=36+100*style;
        ink.fill({x-16,10,80,92},1);
        auto piece=[&](int tile,int left,int row) {
            const auto src=castleTile(art,style,tile);
            const int y=1+art["rows"].at(floor).at(style*5+row).asInt();
            ink.picture(art["floors"].at(floor).str,src,{left,y,src.w,src.h},true);
        };
        if (section==4) piece(0,x,0);
        else if (section<4 && (section==1 || heights[section-1]<0)) {
            if (section!=1) piece(heights[section]==0 ? 2 : 1,x+25,1);
            piece(3,x,3);
        } else if (section>4 && (section==7 || heights[section+1]<0)) {
            if (section!=7) {piece(heights[section-1]>heights[section] || section==5 ? 1 : 2,x,1);x+=24;}
            piece(4,x-(style==1 ? 3 : 2),4);
        } else {
            piece(heights[section-1]>heights[section] || section==5 || heights[section-2]<0 ? 1 : 2,x,1);
            piece(2,x+24,2);
        }
        const auto digit=std::to_string(style+1);
        ink.text(56+100*style,13,digit,0,false,"body");
        ink.text(56+100*style,12,digit,15,false,"body");
    }
}
}
