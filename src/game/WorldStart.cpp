#include "WorldGeneration.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace firstdawn {
namespace {
int random(uint32_t& state,int bound) {
    state=state*214013u+2531011u;
    return int(uint64_t((state>>16)&32767u)*uint32_t(bound)/32768u);
}
bool pattern(uint32_t seed,int x,int y,int height,bool hut) {
    // Native root 1B05:1828 / 1886; the coordinate lattice is shared by specials and huts.
    if (y<=1 || y>=height-2) return false;
    const uint64_t value=uint64_t(x/4)*13+uint64_t(y/4)*11+(seed&32767u)+(hut ? 8 : 0);
    return unsigned((x&3)*4+(y&3))==(value & (hut ? 31u : 15u));
}
bool shieldPattern(int x,int y) {return ((uint64_t(x)*7+uint64_t(y)*11)&2)!=0;}
void validateMap(const Rules& rules,const std::vector<int>& terrain) {
    if (!rules.generation.native || rules.width<8 || rules.height<8 ||
        size_t(rules.width)>std::numeric_limits<size_t>::max()/size_t(rules.height) ||
        terrain.size()!=size_t(rules.width)*size_t(rules.height))
        throw std::runtime_error("Invalid world for starting-site evaluation");
    for (int t:terrain) if (t<0 || size_t(t)>=rules.terrains.size())
        throw std::runtime_error("Invalid terrain for starting-site evaluation");
}
}

WorldSites evaluateWorldSites(const Rules& rules,uint32_t seed,const std::vector<int>& terrain) {
    validateMap(rules,terrain);
    const auto& config=rules.generation.start;
    const int w=rules.width,h=rules.height,grassland=rules.terrain("grassland"),river=rules.terrain("river");
    const auto index=[&](int x,int y){return size_t(y)*size_t(w)+size_t(x);};
    const auto unassigned=std::numeric_limits<size_t>::max();
    WorldSites sites;
    sites.quality.assign(terrain.size(),0);sites.region.assign(terrain.size(),unassigned);
    std::vector<size_t> pending;
    // Eight-connected regions before the polar pass, as in overlay 07. Keep every
    // component instead of DOS's four-bit ranking and shared "remaining regions" bucket.
    for (size_t origin=0;origin<terrain.size();++origin) {
        if (sites.region[origin]!=unassigned) continue;
        const size_t region=sites.siteCounts.size();
        const bool land=rules.terrains[size_t(terrain[origin])].land;
        sites.siteCounts.push_back(0);sites.region[origin]=region;
        pending.clear();pending.push_back(origin);
        for (size_t head=0;head<pending.size();++head) {
            const int x=int(pending[head]%size_t(w)),y=int(pending[head]/size_t(w));
            for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
                const int nx=x+dx,ny=y+dy;
                // The native region pass does not connect across the world seam.
                if (nx<0 || nx>=w || ny<0 || ny>=h) continue;
                const size_t p=index(nx,ny);
                if (sites.region[p]!=unassigned || rules.terrains[size_t(terrain[p])].land!=land) continue;
                sites.region[p]=region;pending.push_back(p);
            }
        }
    }
    const int border=std::min({config.scoreBorder,w/2,h/2});
    for (int y=border;y<h-border;++y) for (int x=border;x<w-border;++x) {
        const size_t p=index(x,y);const int center=terrain[p];
        if (std::find(config.eligibleTerrain.begin(),config.eligibleTerrain.end(),center)==config.eligibleTerrain.end()) continue;
        int64_t score=0;
        for (const auto& offset:config.neighborhood) {
            const int64_t nx=int64_t(x)+offset[0],ny=int64_t(y)+offset[1];
            if (nx<0 || nx>=w || ny<0 || ny>=h) continue;
            const int t=terrain[index(int(nx),int(ny))];
            int value=config.terrainScores[size_t(t)][pattern(seed,int(nx),int(ny),h,false) ? 1 : 0];
            if ((t==grassland || t==river) && !shieldPattern(int(nx),int(ny))) value+=config.shieldBonus;
            score+=int64_t(value)*offset[2];
        }
        if ((center==grassland || center==river) && shieldPattern(x,y)) score-=config.centerPenalty;
        const auto bounded=std::clamp((score-config.scoreOffset)/config.scoreDivisor,
            int64_t(config.scoreMinimum),int64_t(config.scoreMaximum));
        sites.quality[p]=int(bounded/config.qualityDivisor)+config.qualityBase;
        ++sites.siteCounts[sites.region[p]];
    }
    return sites;
}

GeneratedWorld prepareWorldStart(const Rules& rules,uint32_t seed,GeneratedWorld world) {
    const auto sites=evaluateWorldSites(rules,seed,world.terrain);
    const auto& config=rules.generation.start;
    const int w=rules.width,h=rules.height;
    const auto index=[&](int x,int y){return size_t(y)*size_t(w)+size_t(x);};
    const int arctic=rules.terrain("arctic"),tundra=rules.terrain("tundra");
    for (int x=0;x<w;++x) {world.terrain[index(x,0)]=arctic;world.terrain[index(x,h-1)]=arctic;}
    const uint64_t patches=uint64_t(config.polarPatches)*uint64_t(w)/uint64_t(rules.generation.referenceWidth);
    for (uint64_t n=0;n<patches;++n) for (int y:{0,1,h-2,h-1})
        world.terrain[index(random(world.randomState,w),y)]=tundra;
    const int mx=std::min(config.marginX,(w-1)/2),my=std::min(config.marginY,(h-1)/2);
    auto land=[&](int x,int y) {return rules.terrains[size_t(world.terrain[index(x,y)])].land;};
    // This is the native first-civilization sampler. Rival distance/occupation and
    // geographic compensation belong to the later multi-civilization setup stage.
    for (int64_t attempt=1;attempt<=config.searchAttempts;++attempt) {
        const int x=random(world.randomState,w-2*mx)+mx,y=random(world.randomState,h-2*my)+my;
        const size_t p=index(x,y);
        const int64_t neededSites=int64_t(config.minimumSites)-attempt/config.sitesRelaxation;
        if (land(x,y) && sites.quality[p]>=config.minimumQuality-attempt/config.qualityRelaxation &&
            (neededSites<=0 || sites.siteCounts[sites.region[p]]>=uint64_t(neededSites)) &&
            !pattern(seed,x,y,h,true)) {
            world.startX=x;world.startY=y;return world;
        }
    }
    // Modded or tiny worlds may have no acceptable cell inside the sampling box.
    // Terminate deterministically without inventing terrain or hanging like DOS.
    size_t best=world.terrain.size();
    for (int y=1;y<h-1;++y) for (int x=0;x<w;++x) {
        const size_t p=index(x,y);
        if (land(x,y) && !pattern(seed,x,y,h,true) &&
            (best==world.terrain.size() || sites.quality[p]>sites.quality[best])) best=p;
    }
    if (best==world.terrain.size()) throw std::runtime_error("Generated world has no usable starting land");
    world.startX=int(best%size_t(w));world.startY=int(best/size_t(w));
    return world;
}
}
