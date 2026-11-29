#include "WorldGeneration.h"
#include "core/civ1/PicDecoder.h"
#include "scrp/Config.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace firstdawn {
namespace {
constexpr int dx[]={0,0,1,1,1,0,-1,-1,-1,0,1,2,2,2,1,0,-1,-2,-2,-2,-1,2};
constexpr int dy[]={0,-1,-1,0,1,1,1,0,-1,-2,-2,-1,0,1,2,2,2,1,0,-1,-2,2};

class Generator {
    const Rules& rules;
    const WorldGenerationRules& config;
    const WorldSettings settings;
    const int w,h;
    uint32_t state;
    std::vector<int> map;
    std::vector<bool> alternateRivers;
    const int ocean, hills, mountains, forest, plains, grassland, tundra, arctic, desert, swamp, jungle, river;
    size_t index(int x,int y) const {return size_t(y)*size_t(w)+size_t(x);}
    bool inside(int x,int y) const {return x>=0 && x<w && y>=0 && y<h;}
    int get(int x,int y) const {return inside(x,y) ? map[index(x,y)] : -1;}
    void put(int x,int y,int terrain) {if (inside(x,y)) map[index(x,y)]=terrain;}
    int random(int bound) {
        state=state*214013u+2531011u;
        return int(uint64_t((state>>16)&32767u)*uint32_t(bound)/32768u);
    }
    uint64_t scaled(int count) const {
        return std::max<uint64_t>(1,uint64_t(count)*uint64_t(w)*uint64_t(h)/
            (uint64_t(config.referenceWidth)*uint64_t(config.referenceHeight)));
    }
    int latitude(int y) const {return int(int64_t(y)*config.referenceHeight/h);}
    void land() {
        // Each cloud counts all of its unique pixels, including overlaps with earlier clouds.
        std::vector<uint8_t> cloud(map.size());
        uint64_t deposited=0;
        const int mx=std::min(config.seedMarginX,(w-1)/2),my=std::min(config.seedMarginY,(h-1)/2);
        const int border=std::min({config.walkBorder,(w-1)/2,(h-1)/2});
        do {
            std::fill(cloud.begin(),cloud.end(),0);
            int x=random(w-2*mx)+mx,y=random(h-2*my)+my;
            int steps=random(config.walkLength)+1;
            do {
                for (const auto& p : {std::pair<int,int>{x,y},{x+1,y},{x,y+1}})
                    if (inside(p.first,p.second)) cloud[index(p.first,p.second)]=1;
                const int direction=random(4)*2+1;
                x+=dx[direction];y+=dy[direction];
            } while (--steps>0 && x>border && x<w-border-1 && y>border && y<h-border-2);
            for (size_t i=0;i<map.size();++i) if (cloud[i]) {
                map[i]=(map[i]+1)&15; // Native scratch image uses four-bit pixels.
                ++deposited;
            }
        } while (deposited<scaled(config.landBudget[size_t(settings.landMass)]));
        const int coast=std::min({config.coastBorder,(w-1)/2,(h-1)/2});
        for (int y=0;y<h;++y) for (int x=0;x<w;++x)
            if (x<coast || y<coast || x>=w-coast || y>=h-coast) put(x,y,0);
        // Repair diagonal-only connections in native column order, revisiting the changed corner.
        for (int x=1;x<w-1;++x) for (int y=1;y<h-1;++y) {
            const int mask=(get(x,y)!=0) | ((get(x+1,y)!=0)<<1) |
                ((get(x,y+1)!=0)<<2) | ((get(x+1,y+1)!=0)<<3);
            if (mask==6 || mask==9) {
                put(x+1,y,1);put(x,y+1,1);put(x+1,y+1,1);
                if (x>0) --x;
                if (y>0) --y;
            }
        }
    }
    void temperature() {
        for (int x=0;x<w;++x) for (int y=0;y<h;++y) {
            const int height=get(x,y);
            if (!height) put(x,y,ocean);
            else if (height==2) put(x,y,hills);
            else if (height>2) put(x,y,mountains);
            else {
                const int band=(std::abs(random(config.latitudeJitter)+latitude(y)-config.latitudeOrigin)+
                    config.temperatureAdjustment[size_t(settings.temperature)])/config.latitudeBand+1;
                put(x,y,config.latitudeTerrain[size_t(std::clamp(band,0,7))]);
            }
        }
    }
    void climate() {
        for (int y=0;y<h;++y) {
            const int lat=std::abs(config.rainEquator-latitude(y));
            int rain=0;
            for (int x=0;x<w;++x) {
                const int t=get(x,y);
                if (t==ocean) {
                    if (rain<std::abs(config.westRainLatitude-lat)+config.westRainClimate*settings.climate) ++rain;
                } else if (rain>0) {
                    rain-=random(config.rainfallDecay[size_t(settings.climate)]);
                    if (t==plains) put(x,y,grassland);
                    else if (t==hills) put(x,y,forest);
                    else if (t==tundra) put(x,y,arctic);
                    else if (t==mountains) rain-=config.mountainRainLoss;
                    else if (t==desert) put(x,y,plains);
                }
            }
            rain=0;
            for (int x=w-1;x>=0;--x) {
                const int t=get(x,y);
                if (t==ocean) {
                    if (rain<lat/config.eastRainDivisor+settings.climate) ++rain;
                } else if (rain>0) {
                    rain-=random(config.rainfallDecay[size_t(settings.climate)]);
                    if (t==plains) put(x,y,grassland);
                    else if (t==grassland) {
                        put(x,y,lat<config.wetLatitude ? jungle : swamp);rain=config.wetRainReset;
                    } else if (t==hills || t==swamp || t==mountains) {
                        if (t==mountains) rain-=config.mountainRainLoss;
                        put(x,y,forest);
                    } else if (t==desert) put(x,y,plains);
                }
            }
        }
    }
    void erosion() {
        int x=0,y=0;
        for (uint64_t n=0;n<scaled(config.erosionSteps[size_t(settings.age)]);++n) {
            if (!(n&1)) {x=random(w);y=random(h);}
            else {const int direction=random(8)+1;x+=dx[direction];y+=dy[direction];}
            const int t=get(x,y);
            if (t==mountains) {
                if (get(x-1,y-1)!=ocean && get(x-1,y+1)!=ocean &&
                    get(x+1,y-1)!=ocean && get(x+1,y+1)!=ocean) put(x,y,ocean);
            } else {
                const auto change=config.erosion.find(t);
                if (change!=config.erosion.end()) put(x,y,change->second);
            }
        }
    }
    void rivers() {
        int created=0;
        const auto target=scaled(config.riverBase+config.riverSettingMultiplier*(settings.landMass+settings.climate));
        for (int attempt=0;attempt<config.riverAttempts && uint64_t(created)<target;++attempt) {
            // Unlike DOS, a modded map without hills must terminate.
            if (std::find(map.begin(),map.end(),hills)==map.end()) break;
            int x,y;
            do {x=random(w);y=random(h);} while (get(x,y)!=hills);
            const auto backup=map;
            std::vector<size_t> bends;
            const int startX=x,startY=y;
            int direction=random(4)*2, length=0, next;
            bool coast=false;
            do {
                put(x,y,river);coast=false;
                for (int d=1;d<=8;d+=2) if (get(x+dx[d],y+dy[d])==ocean) coast=true;
                const int incoming=direction^4;
                direction=(direction+2*(random(2)-(length&1)))&7;
                if (incoming>direction) bends.push_back(index(x,y));
                x+=dx[direction+1];y+=dy[direction+1];next=get(x,y);++length;
            } while (!coast && next!=mountains && next!=ocean && next!=river && inside(x,y));
            if ((coast || next==river) && length>=config.riverMinimumLength) {
                ++created;
                for (const auto cell:bends) alternateRivers[cell]=true;
                for (int d=1;d<=21;++d)
                    if (get(startX+dx[d],startY+dy[d])==forest) put(startX+dx[d],startY+dy[d],jungle);
            } else map=backup;
        }
    }
public:
    Generator(const Rules& r,uint32_t seed,WorldSettings s):
        rules(r),config(r.generation),settings(s),w(r.width),h(r.height),state(seed),
        map(size_t(w)*size_t(h),0),alternateRivers(map.size()),ocean(r.terrain("ocean")),hills(r.terrain("hills")),
        mountains(r.terrain("mountains")),forest(r.terrain("forest")),plains(r.terrain("plains")),
        grassland(r.terrain("grassland")),tundra(r.terrain("tundra")),arctic(r.terrain("arctic")),
        desert(r.terrain("desert")),swamp(r.terrain("swamp")),jungle(r.terrain("jungle")),river(r.terrain("river")) {}
    GeneratedWorld run() {
        land();temperature();climate();erosion();rivers();
        GeneratedWorld result;
        result.terrain=std::move(map);result.randomState=state;result.alternateRivers=std::move(alternateRivers);
        return result;
    }
};

GeneratedWorld loadEarth(const Rules& rules,uint32_t seed) {
    scrp::JsonValue binding;
    std::string error;
    if (!scrp::loadConfig("data/earth.json",binding,&error)) throw std::runtime_error(error);
    const auto file=binding["picture"].asString();
    std::vector<uint8_t> bytes;
    civ1::PicImage pic;
    if (!scrp::Vfs::read(file,bytes)) throw std::runtime_error("Missing Earth map: "+file);
    if (!civ1::decodePic(bytes,scrp::diagnosticPalette(),pic,error)) throw std::runtime_error(file+": "+error);
    if (rules.width!=rules.generation.referenceWidth || rules.height!=rules.generation.referenceHeight ||
        pic.image.width<rules.width || pic.image.height<rules.height) throw std::runtime_error("Invalid Earth map dimensions");
    GeneratedWorld result;
    result.randomState=seed;
    const auto& colors=binding["terrain_by_color"];
    if (!colors.isArray() || colors.size()!=16) throw std::runtime_error("Invalid Earth terrain palette");
    std::array<int,16> terrain;
    for (size_t i=0;i<terrain.size();++i) terrain[i]=rules.terrain(colors.at(i).asString());
    for (int y=0;y<rules.height;++y) for (int x=0;x<rules.width;++x) {
        const auto color=pic.image.pixels[size_t(y)*pic.image.width+x];
        if (color>=terrain.size() || terrain[color]<0) throw std::runtime_error("Unknown Earth terrain color in "+file);
        result.terrain.push_back(terrain[color]);
        const int flagY=y+3*rules.height;
        result.alternateRivers.push_back(flagY<pic.image.height && (pic.image.pixels[size_t(flagY)*pic.image.width+x]&8));
    }
    for (const auto& slot:rules.competition.slots) for (const auto& civ:slot) {
        const auto& start=binding["starts"][civ.c_str()];
        const int x=start.at(0).asInt(-1),y=start.at(1).asInt(-1);
        if (!start.isArray() || start.size()!=2 || x<0 || x>=rules.width || y<0 || y>=rules.height ||
            x!=start.at(0).asNumber(-1) || y!=start.at(1).asNumber(-1) ||
            !rules.terrains[size_t(result.terrain[size_t(y)*rules.width+x])].land)
            throw std::runtime_error("Invalid Earth start for "+civ);
        result.historicalStarts.emplace(civ,std::array<int,2>{x,y});
    }
    return result;
}
}
GeneratedWorld generateWorld(const Rules& rules,uint32_t seed,const WorldSettings& settings) {
    if (!settings.valid() || !rules.generation.native) throw std::runtime_error("Invalid native world generation settings");
    if (settings.earth) return loadEarth(rules,seed);
    return Generator(rules,seed,settings).run();
}
}
