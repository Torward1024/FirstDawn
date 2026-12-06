#include "CityLabor.h"
#include <algorithm>
#include <limits>

namespace firstdawn {
std::vector<LaborTile> allocateCityLabor(std::vector<LaborTile> tiles,std::array<uint64_t,3> total,
    uint64_t population,uint64_t foodNeed,uint64_t support,const std::array<int,3>& weights,std::vector<LaborTile> result,
    uint64_t specialists,bool civilDisorder) {
    auto saturate=[](uint64_t a,uint64_t b) {return a>UINT64_MAX-b ? UINT64_MAX : a+b;};
    auto scarcity=[](uint64_t produced,uint64_t spent) {return std::clamp<uint64_t>(produced>spent ? produced-spent : 0,1,99);};
    for (const auto& tile:result) for (size_t i=0;i<3;++i) total[i]=saturate(total[i],tile.yield[i]);
    bool seekFood=true;
    while (result.size()<population && !tiles.empty()) {
        const auto free=population-result.size();
        if (free<=specialists) break;
        seekFood=seekFood && (population<3 || foodNeed>saturate(total[0],free/2));
        if (!seekFood && civilDisorder && free-specialists==1) break;
        size_t best=tiles.size();uint64_t bestFood=0;long double bestScore=0;
        for (size_t i=0;i<tiles.size();++i) {
            const auto& q=tiles[i].yield;
            if (seekFood) {
                if (free==1 && !total[1] && !q[1]) continue;
                const long double score=2.L*q[1]+q[2];
                if (q[0]>bestFood || (q[0]==bestFood && score>bestScore)) {best=i;bestFood=q[0];bestScore=score;}
            } else {
                const auto multiplier=[&](int weight,uint64_t denominator) {
                    const long double scaled=static_cast<long double>(population)*weight;
                    return scaled<=UINT64_MAX ? static_cast<long double>(uint64_t(scaled)/denominator) : scaled/denominator;
                };
                const long double score=(uint64_t(weights[0])/scarcity(total[0],foodNeed))*static_cast<long double>(q[0])
                    +multiplier(weights[1],scarcity(total[1],support))*q[1]+multiplier(weights[2],scarcity(total[2],0))*q[2];
                if (score>bestScore) {best=i;bestScore=score;}
            }
        }
        if (best==tiles.size()) {if (seekFood) {seekFood=false;continue;} break;}
        for (size_t k=0;k<3;++k) total[k]=saturate(total[k],tiles[best].yield[k]);
        result.push_back(tiles[best]);tiles.erase(tiles.begin()+best);
    }
    return result;
}
}
