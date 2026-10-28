#pragma once
#include "Game.h"
#include "data/Visuals.h"
#include <algorithm>
#include <limits>

namespace firstdawn {
// Native 320x200 coordinates. Larger windows center this canvas without stretching.
struct CityScreen {
    Rect population, resources, supported, map, buildings, food, info, production;
    Rect change, buy, exit;
    explicit CityScreen(int,int) {
        population={2,1,207,21};resources={2,23,123,43};
        supported={2,67,123,38};map={128,24,80,80};
        buildings={211,1,107,97};food={2,106,91,92};
        info={95,106,133,92};production={230,99,89,101};
        change={231,106,33,9};buy={294,106,18,9};exit={284,190,33,9};
    }
    static bool contains(const Rect& r,int x,int y) {return x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h;}
    Rect tab(int index) const {const int left[]={95,129,161,194},right[]={128,160,193,226};return {left[index],106,right[index]-left[index]+1,9};}
    unsigned citizenSlots() const {return 192;}
    int citizenStep(uint64_t population) const {return int(std::clamp<uint64_t>(192/std::max<uint64_t>(1,population),1,7));}
    Rect citizen(unsigned slot,uint64_t population=1) const {return {8+int(slot)*citizenStep(population),8,8,13};}
    static size_t pageFirst(size_t first,size_t count,size_t slots) {return std::min(first,count>slots ? count-slots : 0);}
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
