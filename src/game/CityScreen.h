#pragma once
#include "Game.h"
#include "data/Visuals.h"
#include <algorithm>
#include <limits>

namespace firstdawn {
// The box and the distance between icons follow the panel. Each native icon
// still occupies eight pixels, with a one-pixel inset from the background.
struct CityStockArea {
    Rect box;
    int nativeWidth, nativeHeight;

    CityStockArea(Rect available,int fullWidth,int fullHeight,int usedWidth,int usedHeight)
        : box{available.x,available.y,available.w*usedWidth/fullWidth,available.h*usedHeight/fullHeight},
          nativeWidth(usedWidth),nativeHeight(usedHeight) {}

    std::pair<int,int> icon(int nativeX,int nativeY) const {
        auto offset=[](int position,int native,int length) {
            return position*(length-9)/std::max(1,native-9);
        };
        return {box.x+1+offset(nativeX,nativeWidth,box.w),box.y+1+offset(nativeY,nativeHeight,box.h)};
    }
};

// Preserve native artwork sizes; extra window space expands the city panels.
struct CityScreen {
    Rect population, resources, supported, mapFrame, map, buildings, food, info, production;
    Rect change, buy, rename, exit;
    explicit CityScreen(int width,int height) {
        width=std::max(320,width);height=std::max(200,height);
        const int mapX=width*127/320,rightX=width*211/320,bottomY=height*106/200;
        const int infoX=width*95/320,productionX=width*230/320;
        population={2,1,rightX-4,21};resources={2,23,mapX-4,43};
        supported={2,67,mapX-4,bottomY-68};mapFrame={mapX,23,rightX-mapX-2,bottomY-24};
        map={mapFrame.x+(mapFrame.w-80)/2,mapFrame.y+(mapFrame.h-80)/2,80,80};
        buildings={rightX,1,width-rightX-2,bottomY-9};food={2,bottomY,infoX-4,height-bottomY-2};
        info={infoX,bottomY,productionX-infoX-2,height-bottomY-2};production={productionX,bottomY-7,width-productionX-1,height-bottomY+7};
        change={productionX+1,bottomY,33,9};buy={width-26,bottomY,18,9};exit={width-36,height-10,33,9};
        rename={productionX+1,height-10,42,9};
    }
    static bool contains(const Rect& r,int x,int y) {return x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h;}
    Rect tab(int index) const {const int left[]={0,34,66,99},right[]={33,65,98,131};const int span=info.w-1;
        return {info.x+left[index]*span/132,info.y,(right[index]-left[index]+1)*span/132,9};}
    unsigned citizenSlots() const {return unsigned(population.w-15);}
    int citizenStep(uint64_t count) const {return int(std::clamp<uint64_t>(citizenSlots()/std::max<uint64_t>(1,count),1,7));}
    Rect citizen(unsigned slot,uint64_t count=1) const {return {population.x+6+int(slot)*citizenStep(count),8,8,13};}
    Rect citizen(unsigned slot,uint64_t count,uint64_t index,uint64_t happy,uint64_t content,uint64_t workers) const {
        auto cell=citizen(slot,count);
        if (index>=happy) cell.x+=2;
        if (content && index>=happy+content) cell.x+=2;
        if (index>=workers) cell.x+=4;
        return cell;
    }
    int unitColumns() const {return std::max(1,(info.w-16)/18);}
    int unitRows() const {return std::max(1,(info.h-42)/16);}
    size_t buildingSlots() const {return size_t(std::max(1,(buildings.h-1)/6));}
    Rect buildingIcon(size_t row) const {return {buildings.x+2+(row%2 ? 0 : 20),buildings.y-1+int(row)*6,18,10};}
    Rect buildingLabel(size_t row) const {return {buildings.x+42,buildings.y+3+int(row)*6,buildings.w-43,6};}
    Rect buildingMore() const {return {buildings.x+buildings.w-31,buildings.y+buildings.h-10,29,9};}
    static size_t pageFirst(size_t first,size_t count,size_t slots) {return std::min(first,count>slots ? count-slots : 0);}
    CityStockArea foodStore(int width,int height) const {
        return {{food.x+1,food.y+9,food.w-2,food.h-10},89,82,width,height};
    }
    CityStockArea shieldStore(int width,int height) const {
        const int top=production.y+17;
        // The last native row sits behind the footer. Give the buttons their own
        // space as soon as the taller window can accommodate all ten rows.
        return {{production.x+1,top,production.w-1,std::max(81,exit.y-top-1)},88,81,width,height};
    }
};
// Original storage geometry, with bounded drawing for extended counters.
struct CityFoodStore {
    int columns, step, rows, rowStep;
    CityFoodStore(uint64_t population,uint64_t capacity)
        : columns(int(std::min<uint64_t>(population,80))+1),
          step(int(std::clamp<uint64_t>(80/std::max<uint64_t>(1,population),1,8))) {
        const uint64_t perRow=population==UINT64_MAX ? UINT64_MAX : population+1;
        const uint64_t wanted=capacity ? (capacity-1)/perRow+1 : 1;
        rowStep=int(std::clamp<uint64_t>(80/wanted,1,8));
        rows=int(std::min<uint64_t>(wanted,1+73/rowStep));
    }
    int width() const {return (columns-1)*step+9;}
    int height() const {return std::min(82,std::max(rows*rowStep+2,(rows-1)*rowStep+9));}
    size_t visible() const {return size_t(columns)*size_t(rows);}
};
struct CityShieldStore {
    int factor,columns,rows;
    CityShieldStore(uint64_t cost,uint64_t stock) {
        const auto largest=std::max(cost,stock);
        factor=int(std::clamp<uint64_t>(largest ? (largest-1)/100+1 : 1,1,8));
        columns=10*factor;
        rows=int(std::min<uint64_t>(10,cost ? (cost-1)/uint64_t(columns)+1 : 1));
    }
    int x(size_t column) const {return int(column)*8/factor;}
    int width() const {return 81+8*(factor-1)/factor;}
    size_t visible() const {return size_t(columns)*size_t(rows);}
};
inline std::optional<uint64_t> cityInhabitants(uint64_t size,uint64_t perStep) {
    const uint64_t a=size%2 ? size : size/2,b=size%2 ? size/2+1 : size+1;
    if ((b && a>UINT64_MAX/b) || (perStep && a*b>UINT64_MAX/perStep)) return {};
    return a*b*perStep;
}
// Rows are bounded by the viewport, never by modded population or stock values.
struct CityIconGrid {
    int columns=1,rows=1,step=8;
    CityIconGrid(int width,int height,uint64_t preferredColumns) {
        columns=int(std::min<uint64_t>(std::max(1,width-6),std::max(uint64_t(1),preferredColumns)));
        step=std::clamp((width-7)/std::max(1,columns-1),1,8);
        rows=std::max(0,height/8);
    }
    size_t capacity() const {return size_t(columns)*size_t(rows);}
};
inline std::vector<std::string> cityBuildingList(const Game& game,const City& city) {
    std::vector<std::string> result;
    // Catalog order, with wonders above ordinary improvements as in the city list.
    for (bool wonders:{true,false}) for (const auto& b:game.rules().buildings)
        if ((b.category=="wonder")==wonders && city.buildings.count(b.id)) result.push_back(b.id);
    return result;
}
} // namespace firstdawn
