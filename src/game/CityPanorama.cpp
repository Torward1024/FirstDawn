#include "CityPanorama.h"
#include <algorithm>
#include <cstdlib>
#include <utility>

namespace firstdawn {
bool horizonWonder(int index) {return index==1 || index==3 || index==7 || index==15;}

std::vector<PanoramaTile> arrangePanorama(const PanoramaTown& town) {
    constexpr int columns=19,rows=12,empty=-1,street=-2,reserved=15;
    std::array<int,columns*rows> grid;
    grid.fill(empty);
    auto sample=[&](int x,int y) {
        const int offset=x*rows+y;
        return offset>=0 && offset<int(grid.size()) ? grid[size_t(offset)] : empty;
    };
    auto place=[&](int x,int y,int tile) {
        const int offset=x*rows+y;
        if (offset>=0 && offset<int(grid.size())) grid[size_t(offset)]=tile;
    };
    uint32_t state=0;
    for (unsigned char ch:town.name) state+=ch;
    auto draw=[&](int bound) {
        state=state*214013u+2531011u;
        return int(((state>>16)&32767u)*unsigned(bound)/32768);
    };
    constexpr int dx[8]={0,1,1,1,0,-1,-1,-1},dy[8]={-1,-1,0,1,1,1,0,-1};
    const int size=int(std::min<uint64_t>(town.population,127));
    const int level=int(std::min<uint64_t>(town.discoveries,120))/2;
    int x=9,y=11,collisions=0;
    for (int n=0;n<size*8;++n) {
        if (sample(x,y)==empty) {
            const int a=std::abs(x-9),b=std::abs(y-10),radius=std::max(a,b)+std::min(a,b)/2;
            const int grade=std::max(level/6,(level-radius)/3-draw(2));
            place(x,y,std::min({grade,size/4+6,9}));
            if (radius*radius>size*8) {x=9;y=11;}
        } else if (++collisions<999) --n;
        const int direction=draw(8);
        x=std::clamp(x+dx[direction],0,columns-1);
        y=std::clamp(y+dy[direction],0,rows-1);
    }
    int lowerRoad=0;
    for (const int start:{4,8}) {
        lowerRoad=start+draw(2);
        for (int col=2;col<17;++col) place(col,lowerRoad,street);
        place(0,lowerRoad,empty);place(18,lowerRoad,empty);
    }
    for (const int start:{9,14}) {
        const int road=start+draw(4);
        for (int row=1;row<rows;++row) place(road-(row+1)/2,row,street);
    }
    if (town.wonders[7])
        for (int col=0;col<3;++col) for (int row=0;row<3-col;++row) place(col,row,reserved);

    auto landmark=[&](int code,bool wonder) {
        const std::pair<int,int> footprint[]={{0,0},{1,0},{-1,1},{0,1},{1,1},{2,0},{2,1}};
        for (int trial=0;trial<500;++trial) {
            const int col=1+draw(wonder ? 15 : 16),row=1+draw(10);
            bool occupied=false,developed=trial>(wonder ? 400 : 350);
            for (int i=0;i<(wonder ? 7 : 5);++i) {
                const int tile=sample(col+footprint[i].first,row+footprint[i].second);
                if (i!=6 && tile>=0) developed=true;
                if (tile>=reserved || (i<5 && tile==street)) occupied=true;
            }
            if (!developed || occupied) continue;
            for (int i=1;i<(wonder ? 7 : 5);++i) place(col+footprint[i].first,row+footprint[i].second,reserved);
            if (wonder) for (int i=1;i<=3;++i) place(col+i,row-1,reserved);
            place(col,row,code);
            if (row<7 && (sample(col+1,row+2)&7)==0) place(col+1,row+2,empty);
            break;
        }
    };
    for (int i=1;i<=21;++i) if (town.wonders[size_t(i)] && !horizonWonder(i)) landmark(64+i,true);
    for (int i=23;i>0;--i) if (town.improvements[size_t(i)] && i!=7 && i!=8 && i!=12 && i!=18 && i!=19)
        landmark(15+i,false);
    if (town.improvements[19]) {place(18,8,reserved);place(18,7,reserved);place(17,8,reserved);place(17,7,34);}
    if (town.improvements[8]) {
        for (int col=0;col<3;++col) {place(col,lowerRoad-1,reserved);place(col,lowerRoad,reserved);}
        place(0,lowerRoad-1,23);
    }
    auto neighbor=[&](int col,int row,int d) {
        const int stagger=(row&1) ? int(dy[d]<0) : -int(dy[d]>0);
        return sample(col+dx[d]+stagger,row+dy[d]);
    };
    for (int row=0;row<rows;++row) for (int col=0;col<columns;++col) if (sample(col,row)==street) {
        bool inhabited=false;
        for (int d=0;d<8;++d) if (neighbor(col,row,d)>=0) inhabited=true;
        if (!inhabited) place(col,row,empty);
    }
    std::vector<PanoramaTile> tiles;
    for (int row=0;row<rows;++row) for (int col=0;col<columns;++col) {
        const int tile=sample(col,row);
        if (tile==street) {
            int mask=0;
            for (int d=0;d<8;d+=2) if (neighbor(col,row,d)==street) mask|=1<<(d/2);
            tiles.push_back({PanoramaLayer::Road,col,row,mask});
        } else if (tile==empty) {
            if (col>2 && ((row+col)&1) && sample(col-1,row)!=empty) tiles.push_back({PanoramaLayer::Road,col,row,0});
        } else if (tile<reserved) {
            const int variation=tile<2 ? int(town.slot&1) : ((row+col)&1);
            tiles.push_back({PanoramaLayer::House,col,row,2*(tile&1)+variation,tile/2});
        } else if (tile>reserved) tiles.push_back({PanoramaLayer::Building,col,row,tile-16});
    }
    return tiles;
}
}
