#include "LandNavigation.h"
#include <algorithm>
#include <array>
#include <limits>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace firstdawn {
LandRouteResult localLandRoute(const LandRouteGrid& grid,RoutePoint start,RoutePoint target,
                               bool singleMove,LandRouteField& field,int budget) {
    const auto& p=grid.rules;
    const auto& directions=grid.directions;
    const int width=grid.width,height=grid.height;
    const int x=start.first,y=start.second,targetX=target.first,targetY=target.second;
    if(budget<1 || width<1 || height<1 || x<0 || x>=width || y<0 || y>=height || targetX<0 || targetX>=width || targetY<0 || targetY>=height ||
       p.radius<1 || p.radius>31 || p.queueBudget<1 || p.queueBudget>255 || p.costLimit<1 || p.costLimit>127 ||
       p.roadCost<1 || p.stepCost<1 || p.roadCost>127 || p.stepCost>127 || p.stackWeight<0 || directions.size()!=8)
        throw std::invalid_argument("Invalid local land navigation input");
    for(const auto& d:directions) if(d.first<-1 || d.first>1 || d.second<-1 || d.second>1 || (!d.first && !d.second) ||
        std::count(directions.begin(),directions.end(),d)!=1) throw std::invalid_argument("Invalid navigation directions");
    auto wrapped=[&](int64_t a){if(!grid.wrapX) return a;return (a%width+width)%width;};
    auto delta=[&](int a,int b){int d=std::abs(a-b);return grid.wrapX ? std::min(d,width-d) : d;};
    // Use one unwrapped copy of the source inside the destination's window.
    int64_t sourceX=x;
    if(grid.wrapX && std::abs(sourceX-targetX)>width/2) sourceX+=sourceX<targetX ? width : -width;
    if(std::abs(sourceX-targetX)>p.radius || std::abs(y-targetY)>p.radius) return {};
    const int side=p.radius*2+1;
    auto index=[&](int64_t a,int64_t b){return size_t(a-targetX+p.radius)*side+size_t(b-targetY+p.radius);};
    auto inside=[&](int64_t a,int64_t b){return std::abs(a-targetX)<=p.radius && std::abs(b-targetY)<=p.radius;};
    auto probe=[&](int64_t a,int64_t b){const auto wx=wrapped(a);return wx<0 || wx>=width || b<0 || b>=height ? LandRouteCell{} : grid.cell(int(wx),int(b));};
    auto& costs=field.costs;
    int sourceCost=0,lastCost=0;
    // The DOS field belongs to the target. A second unit can reuse a value
    // left by another movement class, even after a change to a road.
    if (field.x!=targetX || field.y!=targetY || costs.size()!=size_t(side)*side ||
        !inside(x,y) || !costs[index(x,y)]) {
        field.x=targetX;field.y=targetY;costs.assign(size_t(side)*side,0);
        sourceCost=budget;
        std::array<std::pair<int64_t,int64_t>,256> queue;
        unsigned head=0,tail=1;queue[0]={targetX,targetY};costs[index(targetX,targetY)]=1;
        // Preserve the native FIFO relaxation order and queue boundary. This is
        // intentionally not Dijkstra: replacing it changes native tie decisions.
        while(head!=tail && head<unsigned(p.queueBudget)) {
            const auto at=queue[head];head=(head+1)&255;
            const int cost=costs[index(at.first,at.second)];
            lastCost=cost;
            if(cost>sourceCost) continue;
            if(wrapped(at.first)==x && at.second==y) {sourceCost=cost;continue;}
            const auto from=probe(at.first,at.second);
            for(const auto& d:directions) {
                const auto nx=at.first+d.first,ny=at.second+d.second;
                if(!inside(nx,ny)) continue;
                const auto to=probe(nx,ny);if(!to.valid || (!to.land && !to.city)) continue;
                if(to.movement<1 || to.movement>127/p.stepCost) throw std::invalid_argument("Invalid route terrain movement");
                const int next=cost+(from.road && to.road ? p.roadCost : singleMove ? p.stepCost : p.stepCost*to.movement);
                // Original costs are signed bytes. Keep that representation in
                // this compatibility solver, including unreachable long detours.
                const int stored=next<128 ? next : next%256<128 ? next%256 : next%256-256;
                auto& old=costs[index(nx,ny)];
                if(old && old<=next) continue;
                old=int8_t(stored);queue[tail]={nx,ny};tail=(tail+1)&255;
            }
        }
    }
    if(sourceCost>=budget) return {};
    int direction=-1,best=p.costLimit;int64_t bestTie=lastCost;
    for(size_t i=0;i<directions.size();++i) {
        const auto nx=sourceX+directions[i].first,ny=int64_t(y)+directions[i].second;
        if(!inside(nx,ny)) continue;
        const auto to=probe(nx,ny);if(!to.valid || (!to.land && !to.city)) continue;
        const int cost=costs[index(nx,ny)];if(!cost || cost>best) continue;
        if(to.stackCount<0 || (p.stackWeight && to.stackCount>(INT64_MAX-width-height)/p.stackWeight))
            throw std::overflow_error("Local route stack count overflow");
        const auto dx=int64_t(delta(int(wrapped(nx)),targetX)),dy=std::abs(ny-targetY);
        const int64_t tie=int64_t(p.stackWeight)*to.stackCount+std::max(dx,dy)+std::min(dx,dy)/2;
        if(cost<best || tie<bestTie) {direction=int(i);best=cost;bestTie=tie;}
    }
    return {direction,direction<0 ? -1 : sourceCost};
}

namespace {
int sectorCount(int extent,int size) {
    if (extent<1 || size<2 || size>64) throw std::invalid_argument("Invalid route sector dimensions");
    return 1+(extent-1)/size;
}
bool neighborSector(RoutePoint& at,RoutePoint d,int columns,int rows,bool wrapX) {
    at.first+=d.first;at.second+=d.second;
    if (wrapX && at.first<0) at.first=columns-1;
    if (wrapX && at.first>=columns) at.first=0;
    return at.first>=0 && at.first<columns && at.second>=0 && at.second<rows;
}
RoutePoint center(const LandRouteGrid& grid,RoutePoint sector) {
    const int size=grid.rules.sectorSize, offset=(size-1)/2;
    return {int(std::min<int64_t>(grid.width-1,int64_t(sector.first)*size+offset)),
            int(std::min<int64_t>(grid.height-1,int64_t(sector.second)*size+offset))};
}
int64_t distance(RoutePoint a,RoutePoint b,const LandRouteGrid& grid) {
    int64_t dx=std::abs(int64_t(a.first)-b.first),dy=std::abs(int64_t(a.second)-b.second);
    if (grid.wrapX) dx=std::min(dx,grid.width-dx);
    return std::max(dx,dy)+std::min(dx,dy)/2;
}
constexpr std::array<RoutePoint,4> linkProbes={{{0,0},{1,0},{0,1},{1,1}}};
constexpr std::array<RoutePoint,4> entryProbes={{{0,0},{1,0},{1,1},{0,1}}};
std::optional<RoutePoint> landSample(const LandRouteGrid& grid,RoutePoint anchor,const std::array<RoutePoint,4>& offsets) {
    for (auto [dx,dy]:offsets) {
        int x=anchor.first+dx,y=anchor.second+dy;
        if (grid.wrapX && x==grid.width) x=0;
        if (x<grid.width && y<grid.height && grid.cell(x,y).land) return RoutePoint{x,y};
    }
    return {};
}
}

LandSectors::LandSectors(const LandRouteGrid& grid)
    :columns_(sectorCount(grid.width,grid.rules.sectorSize)),
     rows_(sectorCount(grid.height,grid.rules.sectorSize)),links_(size_t(columns_)*rows_,0) {
    if (grid.directions.size()!=8) throw std::invalid_argument("Invalid sector directions");
    std::array<int,8> opposite{};
    for (size_t i=0;i<opposite.size();++i) {
        auto [dx,dy]=grid.directions[i];
        const auto reverse=std::find(grid.directions.begin(),grid.directions.end(),RoutePoint{-dx,-dy});
        if (reverse==grid.directions.end()) throw std::invalid_argument("Missing reverse sector direction");
        opposite[i]=int(reverse-grid.directions.begin());
    }
    std::vector<std::optional<RoutePoint>> anchors(links_.size());
    for (int x=0;x<columns_;++x) for (int y=0;y<rows_;++y)
        anchors[size_t(x)*rows_+y]=landSample(grid,center(grid,{x,y}),linkProbes);
    LandRouteField scratch;
    for (int x=0;x<columns_;++x) for (int y=0;y<rows_;++y) {
        const auto index=size_t(x)*rows_+y;
        if (!anchors[index]) continue;
        for (int i=0;i<8;++i) {
            RoutePoint next{x,y};
            if (i>=opposite[i] || !neighborSector(next,grid.directions[i],columns_,rows_,grid.wrapX)) continue;
            const auto other=size_t(next.first)*rows_+next.second;
            if (other==index || !anchors[other]) continue;
            const auto route=localLandRoute(grid,*anchors[index],*anchors[other],true,scratch,grid.rules.sectorLinkBudget);
            if (route.direction<0) continue;
            links_[index]|=uint8_t(1u<<i);links_[other]|=uint8_t(1u<<opposite[i]);
        }
    }
}

std::optional<RoutePoint> LandSectors::waypoint(const LandRouteGrid& grid,RoutePoint start,RoutePoint target,LandRouteField& field) const {
    auto project=[&](RoutePoint tile)->std::optional<RoutePoint> {
        const RoutePoint own={tile.first/grid.rules.sectorSize,tile.second/grid.rules.sectorSize};
        if (links(own.first,own.second)) return own;
        std::optional<RoutePoint> closest;int64_t best=std::numeric_limits<int64_t>::max();
        for (const auto& d:grid.directions) {
            auto next=own;
            if (!neighborSector(next,d,columns_,rows_,grid.wrapX) || !links(next.first,next.second)) continue;
            const auto anchor=center(grid,next);
            const auto dist=distance(tile,anchor,grid);
            if (dist>=best) continue;
            const auto sample=landSample(grid,anchor,entryProbes);
            if (sample && localLandRoute(grid,*sample,tile,true,field,grid.rules.sectorEntryBudget).direction>=0) {
                best=dist;closest=next;
            }
        }
        return closest;
    };
    const auto source=project(start);
    if (!source) return {};
    const auto goal=project(target);
    if (!goal) return {};
    if (*goal==*source) return target;
    auto index=[&](RoutePoint p){return size_t(p.first)*rows_+p.second;};
    std::vector<size_t> depth(links_.size(),0);
    std::vector<RoutePoint> queue{*goal};depth[index(*goal)]=1;
    for (size_t head=0;head<queue.size();++head) {
        const auto at=queue[head];
        if (at==*source) break;
        const auto edges=links(at.first,at.second);
        for (size_t i=0;i<grid.directions.size();++i) {
            auto next=at;
            if (!(edges&(1u<<i)) || !neighborSector(next,grid.directions[i],columns_,rows_,grid.wrapX)) continue;
            if (!depth[index(next)]) {depth[index(next)]=depth[index(at)]+1;queue.push_back(next);}
        }
    }
    if (!depth[index(*source)]) return {};
    std::optional<RoutePoint> chosen;size_t fewest=std::numeric_limits<size_t>::max();
    int64_t bestTie=std::numeric_limits<int64_t>::max();
    const auto edges=links(source->first,source->second);
    for (size_t i=0;i<grid.directions.size();++i) {
        auto next=*source;
        if (!(edges&(1u<<i)) || !neighborSector(next,grid.directions[i],columns_,rows_,grid.wrapX)) continue;
        const auto hops=depth[index(next)];
        if (!hops || hops>fewest) continue;
        const auto anchor=center(grid,next);
        const auto tie=distance(target,anchor,grid);
        if (hops<fewest || tie<bestTie) {chosen=anchor;fewest=hops;bestTie=tie;}
    }
    if (!chosen) return {};
    // The waypoint routine tests center and east, then takes the southeast tile.
    if (grid.cell(chosen->first,chosen->second).land) return chosen;
    if (chosen->first+1<grid.width) ++chosen->first;
    else if (grid.wrapX) chosen->first=0;
    if (!grid.cell(chosen->first,chosen->second).land && chosen->second+1<grid.height) ++chosen->second;
    return chosen;
}
}
