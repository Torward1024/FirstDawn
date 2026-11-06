#include "LandNavigation.h"
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace firstdawn {
int localLandRoute(const LandNavigationRules& p,const std::vector<std::pair<int,int>>& directions,
                   int width,int height,bool wrapX,int x,int y,int targetX,int targetY,
                   bool singleMove,const std::function<LandRouteCell(int,int)>& cell) {
    if(width<1 || height<1 || x<0 || x>=width || y<0 || y>=height || targetX<0 || targetX>=width || targetY<0 || targetY>=height ||
       p.radius<1 || p.radius>31 || p.queueBudget<1 || p.queueBudget>255 || p.costLimit<1 || p.costLimit>127 ||
       p.roadCost<1 || p.stepCost<1 || p.roadCost>127 || p.stepCost>127 || p.stackWeight<0 || directions.size()!=8)
        throw std::invalid_argument("Invalid local land navigation input");
    for(const auto& d:directions) if(d.first<-1 || d.first>1 || d.second<-1 || d.second>1 || (!d.first && !d.second) ||
        std::count(directions.begin(),directions.end(),d)!=1) throw std::invalid_argument("Invalid navigation directions");
    auto wrapped=[&](int64_t a){if(!wrapX) return a;return (a%width+width)%width;};
    auto delta=[&](int a,int b){int d=std::abs(a-b);return wrapX ? std::min(d,width-d) : d;};
    // Use one unwrapped copy of the source inside the destination's window.
    int64_t sourceX=x;
    if(wrapX && std::abs(sourceX-targetX)>width/2) sourceX+=sourceX<targetX ? width : -width;
    if(std::abs(sourceX-targetX)>p.radius || std::abs(y-targetY)>p.radius || (x==targetX && y==targetY)) return -1;
    const int side=p.radius*2+1;
    std::vector<int> costs(size_t(side)*side,0);
    auto index=[&](int64_t a,int64_t b){return size_t(a-targetX+p.radius)*side+size_t(b-targetY+p.radius);};
    auto inside=[&](int64_t a,int64_t b){return std::abs(a-targetX)<=p.radius && std::abs(b-targetY)<=p.radius;};
    auto probe=[&](int64_t a,int64_t b){const auto wx=wrapped(a);return wx<0 || wx>=width || b<0 || b>=height ? LandRouteCell{} : cell(int(wx),int(b));};
    std::vector<std::pair<int64_t,int64_t>> queue(256);
    unsigned head=0,tail=1;queue[0]={targetX,targetY};costs[index(targetX,targetY)]=1;
    int sourceCost=999,lastCost=0;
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
            old=stored;queue[tail]={nx,ny};tail=(tail+1)&255;
        }
    }
    if(sourceCost>=999) return -1;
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
    return direction;
}
}
