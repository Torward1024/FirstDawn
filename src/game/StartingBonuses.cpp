#include "WorldGeneration.h"
#include <algorithm>
#include <cstdlib>
#include <set>
#include <stdexcept>

namespace firstdawn {
StartingBonuses evaluateStartingBonuses(const Rules& rules,const GeneratedWorld& world) {
    StartingBonuses result;result.randomState=world.randomState;
    const auto& config=rules.startingBonuses;
    if (!config.enabled) return result;
    if (world.regions.size()!=world.terrain.size() || world.regionSizes.empty())
        throw std::runtime_error("Missing starting geography");
    const auto index=[&](int x,int y){return size_t(y)*size_t(rules.width)+size_t(x);};
    const int river=rules.terrain("river"),grass=rules.terrain("grassland");
    int maximum=0;
    for (const auto& player:world.civilizations) {
        StartingPackage package;package.owner=player.owner;
        const auto region=world.regions.at(index(player.x,player.y));
        int64_t nearest=INT64_MAX;
        for (const auto& other:world.civilizations) {
            if (player.owner==other.owner || world.regions.at(index(other.x,other.y))!=region) continue;
            int64_t dx=std::abs(int64_t(player.x)-other.x),dy=std::abs(int64_t(player.y)-other.y);
            if (rules.wrapX) dx=std::min(dx,int64_t(rules.width)-dx);
            nearest=std::min(nearest,std::max(dx,dy)+std::min(dx,dy)/2);
        }
        package.score=config.distanceScores[nearest==INT64_MAX ? 3 : nearest<config.distances[0] ? 0 : nearest<config.distances[1] ? 1 : 2];
        int rivers=0,grassland=0;
        for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
            int64_t x=int64_t(player.x)+dx,y=int64_t(player.y)+dy;
            if (rules.wrapX) x=(x+rules.width)%rules.width;
            if (x<0 || x>=rules.width || y<0 || y>=rules.height) continue;
            const int terrain=world.terrain.at(index(int(x),int(y)));
            rivers+=terrain==river;grassland+=terrain==grass;
        }
        if (rivers>=config.riverMinimum) package.score+=config.riverScore;
        else if (grassland>=config.grassMinimum) package.score+=config.grassScore;
        const size_t band=world.regionSizes.at(region)/size_t(config.areaDivisor);
        package.score+=config.areaScores.at(std::min(band,config.areaScores.size()-1));
        maximum=std::max(maximum,package.score);
        result.packages.push_back(std::move(package));
    }
    // Native slot order, strict winner comparison and all eligible RNG draws matter.
    for (size_t i=0;i<world.civilizations.size();++i) {
        auto& package=result.packages[i];const auto& player=world.civilizations[i];
        int deficit=maximum-package.score;
        if (deficit>config.settlerThreshold) {++package.settlers;deficit-=config.settlerCompensation;}
        std::set<std::string> known(rules.research.starting.begin(),rules.research.starting.end());
        const auto& starting=rules.civilizations.at(size_t(rules.civilization(player.civilization))).starting;
        known.insert(starting.begin(),starting.end());
        const int personality=config.personalities.at(player.civilization);
        for (int n=0;n<deficit;++n) {
            int best=-1,winner=-1;
            for (int candidate:rules.research.offerOrder) {
                if (candidate<0) continue;
                const auto& tech=rules.technologies.at(size_t(candidate));
                if (known.count(tech.id) || !std::all_of(tech.required.begin(),tech.required.end(),[&](const auto& id){return known.count(id)!=0;})) continue;
                const auto& weights=config.advanceWeights.at(tech.id);
                const int64_t weight=int64_t(weights[0])+int64_t(weights[1])*personality;
                result.randomState=result.randomState*214013u+2531011u;
                const int score=int(uint64_t((result.randomState>>16)&32767u)*uint64_t(weight*config.randomMultiplier)/32768u);
                if (score>best) {best=score;winner=candidate;}
            }
            if (winner<0) break;
            const auto& id=rules.technologies[size_t(winner)].id;
            package.technologies.push_back(id);known.insert(id);
        }
    }
    return result;
}
}
