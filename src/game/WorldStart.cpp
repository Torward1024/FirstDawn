#include "WorldGeneration.h"
#include <algorithm>
#include <cstdlib>
#include <limits>
#include <set>
#include <stdexcept>

namespace firstdawn {
namespace {
int random(uint32_t& state,int bound) {
    state=state*214013u+2531011u;
    return int(uint64_t((state>>16)&32767u)*uint32_t(bound)/32768u);
}
void validateMap(const Rules& rules,const std::vector<int>& terrain) {
    if (rules.width<8 || rules.height<8 ||
        size_t(rules.width)>std::numeric_limits<size_t>::max()/size_t(rules.height) ||
        terrain.size()!=size_t(rules.width)*size_t(rules.height))
        throw std::runtime_error("Invalid world for starting-site evaluation");
    for (int t:terrain) if (t<0 || size_t(t)>=rules.terrains.size())
        throw std::runtime_error("Invalid terrain for starting-site evaluation");
}

std::vector<size_t> scanLabels(const Rules& rules,const WorldSites& sites,const std::vector<bool>& selected) {
    // A tie uses the scanline label left by the last merge, including recycled
    // labels. A flood fill alone cannot resolve equal-sized islands at the cutoff.
    std::vector<size_t> label(selected.size()),above(rules.width),row(rules.width);
    std::set<size_t> used;
    for (int y=0;y<rules.height;++y) {
        size_t current=0;
        for (int x=0;x<rules.width;++x) {
            const size_t i=size_t(y)*rules.width+x;
            if (!selected[sites.region[i]]) {row[x]=current=0;continue;}
            for (int nx=std::max(0,x-1);nx<=std::min(x+1,rules.width-1);++nx) {
                const auto neighbor=above[nx];
                if (!neighbor || current==neighbor) continue;
                if (current) {
                    std::replace(above.begin(),above.end(),current,neighbor);
                    std::replace(row.begin(),row.begin()+x,current,neighbor);
                    used.erase(current);
                }
                current=neighbor;
            }
            if (!current) {
                current=1;while (used.count(current)) ++current;
                used.insert(current);
            }
            row[x]=label[sites.region[i]]=current;
        }
        row.swap(above);
    }
    return label;
}
// Extra islands share one site count and an area of one in the DOS startup tables.
std::vector<size_t> startingGeography(const Rules& rules,const WorldSites& sites,GeneratedWorld& world) {
    world.regions=sites.region;
    world.regionSizes=sites.regionAreas;
    auto counts=sites.siteCounts;
    const auto& g=rules.generation;
    if (rules.width!=g.referenceWidth || rules.height!=g.referenceHeight || !g.start.rankedLandRegions) return counts;
    std::vector<size_t> islands;
    std::vector<bool> land(counts.size());
    for (size_t i=0;i<world.terrain.size();++i) {
        const size_t r=sites.region[i];
        if (!land[r] && rules.terrains[size_t(world.terrain[i])].land) {land[r]=true;islands.push_back(r);}
    }
    const auto limit=size_t(g.start.rankedLandRegions);
    if (islands.size()<=limit) return counts;
    const auto label=scanLabels(rules,sites,land);
    std::sort(islands.begin(),islands.end(),[&](size_t a,size_t b) {
        return sites.regionAreas[a]!=sites.regionAreas[b] ? sites.regionAreas[a]>sites.regionAreas[b] : label[a]<label[b];
    });
    const size_t remainder=counts.size();
    counts.push_back(0);world.regionSizes.push_back(1);
    std::vector<bool> small(remainder);
    for (size_t i=limit;i<islands.size();++i) {
        small[islands[i]]=true;counts.back()+=counts[islands[i]];
    }
    for (auto& region:world.regions) if (small[region]) region=remainder;
    return counts;
}
}

void WorldSites::indexNorthRow(const Rules& rules) {
    if (rules.width!=rules.generation.referenceWidth || rules.height!=rules.generation.referenceHeight) return;
    if (!dosRanks.empty()) {
        northRankOne.resize(size_t(rules.width));
        for (size_t x=0;x<northRankOne.size();++x) northRankOne[x]=dosRanks.at(region.at(x))==1;
        return;
    }
    // Adjacent cells have different region IDs precisely when one is water.
    // This recovers the pre-polar classes even after loading a terraformed map.
    std::vector<bool> group(regionAreas.size());
    for (size_t i=1;i<region.size();++i) {
        const auto neighbor=region[i%rules.width ? i-1 : i-rules.width];
        group[region[i]]=region[i]==neighbor ? group[neighbor] : !group[neighbor];
    }
    northRankOne.assign(size_t(rules.width),false);
    for (bool value:{false,true}) {
        std::vector<size_t> largest;
        for (size_t r=0;r<regionAreas.size();++r) if (group[r]==value) {
            if (!largest.empty() && regionAreas[r]<regionAreas[largest.front()]) continue;
            if (!largest.empty() && regionAreas[r]>regionAreas[largest.front()]) largest.clear();
            largest.push_back(r);
        }
        if (largest.empty()) continue;
        size_t first=largest.front();
        if (largest.size()>1) {
            auto selected=group;if (!value) selected.flip();
            const auto labels=scanLabels(rules,*this,selected);
            first=*std::min_element(largest.begin(),largest.end(),[&](size_t a,size_t b){return labels[a]<labels[b];});
        }
        for (size_t x=0;x<northRankOne.size();++x) if (region[x]==first) northRankOne[x]=true;
    }
}

bool worldHut(uint32_t seed,int x,int y,int height) {
    if (x<0 || y<=1 || y>=height-2) return false;
    const uint64_t value=uint64_t(x/4)*13+uint64_t(y/4)*11+(seed&32767u)+8;
    return unsigned((x&3)*4+(y&3))==(value & 31u);
}
bool worldSpecial(const Rules& rules,uint32_t seed,int x,int y) {
    const auto& p=rules.resourcePattern;
    if (x<0 || x>=rules.width || y<p.polarRows || y>=rules.height-p.polarRows) return false;
    const uint64_t phase=uint64_t(x/p.block)*p.columnStep+uint64_t(y/p.block)*p.rowStep+(seed&32767u);
    return uint64_t(x%p.block)*p.block+y%p.block==phase%(uint64_t(p.block)*p.block);
}

std::vector<size_t> worldRegions(const Rules& rules,const std::vector<int>& terrain) {
    validateMap(rules,terrain);
    const int w=rules.width,h=rules.height;
    const auto index=[&](int x,int y){return size_t(y)*w+x;};
    const auto unassigned=std::numeric_limits<size_t>::max();
    std::vector<size_t> regions(terrain.size(),unassigned);
    size_t count=0;
    std::vector<size_t> pending;
    // Eight-connected regions before the polar pass, as in overlay 07. Keep every
    // component instead of DOS's four-bit ranking and shared "remaining regions" bucket.
    for (size_t origin=0;origin<terrain.size();++origin) {
        if (regions[origin]!=unassigned) continue;
        const size_t region=count;
        const bool land=rules.terrains[size_t(terrain[origin])].land;
        ++count;regions[origin]=region;
        pending.clear();pending.push_back(origin);
        for (size_t head=0;head<pending.size();++head) {
            const int x=int(pending[head]%size_t(w)),y=int(pending[head]/size_t(w));
            for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
                const int nx=x+dx,ny=y+dy;
                // The native region pass does not connect across the world seam.
                if (nx<0 || nx>=w || ny<0 || ny>=h) continue;
                const size_t p=index(nx,ny);
                if (regions[p]!=unassigned || rules.terrains[size_t(terrain[p])].land!=land) continue;
                regions[p]=region;pending.push_back(p);
            }
        }
    }
    return regions;
}

WorldSites evaluateWorldSites(const Rules& rules,uint32_t seed,const std::vector<int>& terrain) {
    validateMap(rules,terrain);
    const auto& config=rules.generation.start;
    const int w=rules.width,h=rules.height,grassland=rules.terrain("grassland"),river=rules.terrain("river");
    const auto index=[&](int x,int y){return size_t(y)*size_t(w)+size_t(x);};
    WorldSites sites;sites.quality.assign(terrain.size(),0);sites.region=worldRegions(rules,terrain);
    sites.siteCounts.assign(*std::max_element(sites.region.begin(),sites.region.end())+1,0);
    sites.regionAreas.resize(sites.siteCounts.size());
    for (auto region:sites.region) ++sites.regionAreas[region];
    sites.indexNorthRow(rules);
    const int border=std::min({config.scoreBorder,w/2,h/2});
    for (int y=border;y<h-border;++y) for (int x=border;x<w-border;++x) {
        const size_t p=index(x,y);const int center=terrain[p];
        if (std::find(config.eligibleTerrain.begin(),config.eligibleTerrain.end(),center)==config.eligibleTerrain.end()) continue;
        int64_t score=0;
        for (const auto& offset:config.neighborhood) {
            const int64_t nx=int64_t(x)+offset[0],ny=int64_t(y)+offset[1];
            if (nx<0 || nx>=w || ny<0 || ny>=h) continue;
            const int t=terrain[index(int(nx),int(ny))];
            int value=config.terrainScores[size_t(t)][worldSpecial(rules,seed,int(nx),int(ny)) ? 1 : 0];
            if ((t==grassland || t==river) && rules.terrains[size_t(t)].shieldAt(int(nx),int(ny))) value+=config.shieldBonus;
            score+=int64_t(value)*offset[2];
        }
        if ((center==grassland || center==river) && !rules.terrains[size_t(center)].shieldAt(x,y)) score-=config.centerPenalty;
        const auto bounded=std::clamp((score-config.scoreOffset)/config.scoreDivisor,
            int64_t(config.scoreMinimum),int64_t(config.scoreMaximum));
        sites.quality[p]=int(bounded/config.qualityDivisor)+config.qualityBase;
        ++sites.siteCounts[sites.region[p]];
    }
    return sites;
}

static int drawTribe(GeneratedWorld& world,const CampaignDifficultyRules& rules,int count,bool custom) {
    world.firstHistorianTurn=uint64_t(rules.historianStart)+random(world.randomState,rules.historianStartRange);
    return custom ? random(world.randomState,std::max(1,count-1)) : 0;
}
std::string customTribeIdentity(const Rules& rules,uint32_t seed,const WorldSettings& settings,int count) {
    auto world=generateWorld(rules,seed,settings);
    const uint64_t patches=uint64_t(rules.generation.start.polarPatches)*rules.width/rules.generation.referenceWidth;
    for (uint64_t n=0;n<4*patches;++n) random(world.randomState,rules.width);
    return rules.competition.slots.at(size_t(drawTribe(world,rules.campaignDifficulty,count,true)))[0];
}
GeneratedWorld prepareCivilizations(const Rules& rules,uint32_t seed,GeneratedWorld world,
                                   const std::string& civilization,int count,bool menu,bool customTribe) {
    const auto& competition=rules.competition;
    const int humanSlot=competition.slot(civilization);
    if (count<1 || (count>1 && (size_t(count)>competition.slots.size() || humanSlot>count)) ||
        rules.civilization(civilization)<0) throw std::runtime_error("Invalid starting competition");
    world.civilizations.clear();
    auto sites=evaluateWorldSites(rules,seed,world.terrain);
    const auto startCounts=startingGeography(rules,sites,world);
    const auto& config=rules.generation.start;
    const int w=rules.width,h=rules.height;
    const auto index=[&](int x,int y){return size_t(y)*size_t(w)+size_t(x);};
    const int arctic=rules.terrain("arctic"),tundra=rules.terrain("tundra");
    for (int x=0;x<w;++x) {world.terrain[index(x,0)]=arctic;world.terrain[index(x,h-1)]=arctic;}
    const uint64_t patches=uint64_t(config.polarPatches)*uint64_t(w)/uint64_t(rules.generation.referenceWidth);
    for (uint64_t n=0;n<patches;++n) for (int y:{0,1,h-2,h-1})
        world.terrain[index(random(world.randomState,w),y)]=tundra;
    if (menu) drawTribe(world,rules.campaignDifficulty,count,customTribe);
    const int mx=std::min(config.marginX,(w-1)/2),my=std::min(config.marginY,(h-1)/2);
    auto land=[&](int x,int y) {return rules.terrains[size_t(world.terrain[index(x,y)])].land;};
    auto occupied=[&](int x,int y) {
        return std::any_of(world.civilizations.begin(),world.civilizations.end(),
            [&](const auto& c){return c.x==x && c.y==y;});
    };
    auto place=[&](int slot,const std::string& id,bool human) {
        auto accept=[&](int x,int y) {
            if (!world.historicalStarts.empty()) {
                const auto& fixed=world.historicalStarts.at(id);
                x=fixed[0];y=fixed[1];
            }
            world.civilizations.push_back({human ? 0 : slot,slot,x,y,id});
            if (human) {world.startX=x;world.startY=y;}
        };
        const int64_t budget=human ? config.searchAttempts : int64_t(competition.rivalAttempts)+1;
        for (int64_t attempt=1;attempt<=budget;++attempt) {
            const int x=random(world.randomState,w-2*mx)+mx,y=random(world.randomState,h-2*my)+my;
            // DOS consumes one final candidate before abandoning an unplaceable rival.
            if (!human && attempt>competition.rivalAttempts) {
                if (!world.historicalStarts.empty()) accept(x,y);
                return;
            }
            const size_t p=index(x,y);
            int64_t distance=30;
            for (const auto& other:world.civilizations) {
                int64_t dx=std::abs(int64_t(x)-other.x),dy=std::abs(int64_t(y)-other.y);
                if (rules.wrapX) dx=std::min(dx,int64_t(w)-dx);
                distance=std::min(distance,std::max(dx,dy)+std::min(dx,dy)/2);
            }
            const int64_t neededSites=int64_t(config.minimumSites)-attempt/config.sitesRelaxation;
            if (land(x,y) && sites.quality[p]>=config.minimumQuality-attempt/config.qualityRelaxation &&
                distance>=int64_t(competition.minimumDistance)-attempt/competition.distanceRelaxation &&
                (neededSites<=0 || startCounts[world.regions[p]]>=uint64_t(neededSites)) &&
                !worldHut(seed,x,y,h) && !occupied(x,y)) {
                if (human || attempt<competition.rivalAttempts || !world.historicalStarts.empty()) accept(x,y);
                return;
            }
        }
        if (!world.historicalStarts.empty()) {accept(0,0);return;}
        // Only the human gets a bounded fallback on tiny/modded worlds. Failed rivals
        // are omitted, as in DOS; never manufacture terrain or share a starting cell.
        size_t best=world.terrain.size();
        for (int y=1;y<h-1;++y) for (int x=0;x<w;++x) {
            const size_t p=index(x,y);
            if (land(x,y) && !worldHut(seed,x,y,h) && !occupied(x,y) &&
                (best==world.terrain.size() || sites.quality[p]>sites.quality[best])) best=p;
        }
        if (best==world.terrain.size()) throw std::runtime_error("Generated world has no usable starting land");
        accept(int(best%size_t(w)),int(best/size_t(w)));
    };
    if (count==1) place(humanSlot,civilization,true);
    else for (int slot=1;slot<=count;++slot) {
        if (slot==humanSlot) place(slot,civilization,true);
        else {
            // Preserve native rejection draws, not just an equivalent two-way coin flip.
            const int stride=int(competition.slots.size())+1;
            int identity;
            do {identity=random(world.randomState,stride*2);} while (identity%stride!=slot);
            place(slot,competition.slots[size_t(slot-1)][size_t(identity/stride)],false);
        }
    }
    world.sites=std::move(sites);
    return world;
}
ReplacementSite findReplacementSite(const Rules& rules,uint32_t seed,const std::vector<int>& terrain,
    const WorldSites& sites,const std::vector<std::array<int,2>>& cities,uint64_t turn,int64_t year,uint32_t& state) {
    validateMap(rules,terrain);
    if(sites.quality.size()!=terrain.size() || sites.region.size()!=terrain.size() || sites.siteCounts.empty())
        throw std::runtime_error("Invalid replacement site cache");
    for(size_t r:sites.region) if(r>=sites.siteCounts.size()) throw std::runtime_error("Invalid replacement region");
    const int w=rules.width,h=rules.height;
    const auto& p=rules.generation.start;const auto& c=rules.competition;
    const int mx=std::min(p.marginX,(w-1)/2),my=std::min(p.marginY,(h-1)/2);
    std::set<size_t> occupied;
    for(const auto& city:cities) {
        if(city[0]<0 || city[0]>=w || city[1]<0 || city[1]>=h) throw std::runtime_error("Invalid replacement city");
        occupied.insert(sites.region[size_t(city[1])*w+city[0]]);
    }
    ReplacementSite result;
    for(int64_t attempt=1;attempt<=int64_t(c.rivalAttempts)+1;++attempt) {
        result={random(state,w-2*mx)+mx,random(state,h-2*my)+my,uint64_t(attempt),false};
        // Even failed and late searches consume the final coordinate pair.
        if(attempt>c.rivalAttempts) return result;
        const size_t cell=size_t(result.y)*w+result.x,region=sites.region[cell];
        if(!rules.terrains[size_t(terrain[cell])].land) continue;
        int64_t distance=30;
        for(const auto& city:cities) {
            int64_t dx=std::abs(int64_t(result.x)-city[0]),dy=std::abs(int64_t(result.y)-city[1]);
            if(rules.wrapX) dx=std::min(dx,int64_t(w)-dx);
            distance=std::min(distance,std::max(dx,dy)+std::min(dx,dy)/2);
        }
        // Saturate only after the threshold is nonpositive; large turns must not wrap.
        const auto age=std::min<uint64_t>(turn/uint64_t(rules.replacementSearch.turnRelaxation),uint64_t(p.minimumSites));
        const int64_t needed=int64_t(p.minimumSites)-attempt/p.sitesRelaxation-int64_t(age);
        if(sites.quality[cell]<p.minimumQuality-attempt/p.qualityRelaxation ||
           distance<int64_t(c.minimumDistance)-attempt/c.distanceRelaxation ||
           (needed>0 && sites.siteCounts[region]<uint64_t(needed)) ||
           (year>rules.replacementSearch.emptyContinentAfterYear && occupied.count(region)) ||
           worldHut(seed,result.x,result.y,h)) continue;
        result.found=attempt<c.rivalAttempts;return result;
    }
    return result;
}
GeneratedWorld prepareWorldStart(const Rules& rules,uint32_t seed,GeneratedWorld world) {
    return prepareCivilizations(rules,seed,std::move(world),rules.defaultCivilization,1);
}
}
