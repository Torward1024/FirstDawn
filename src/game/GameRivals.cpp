#include "Game.h"
#include "Settlement.h"
#include "ProductionChoice.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
void Game::chooseRivalProduction(City& c) {
    const auto& p=rules_.rivalSelection;
    if (!c.owner || !p.enabled) return;
    auto numeric=[](uint64_t value) {
        if (value>uint64_t(INT64_MAX)) throw std::runtime_error("Production context exceeds score range");
        return int64_t(value);
    };
    ProductionContext context;const auto out=cityOutput(c.id);
    context.population=numeric(c.population);context.food=numeric(out.food)-numeric(out.consumption);
    context.shields=numeric(out.grossShields);context.trade=numeric(out.trade);context.corruption=numeric(out.corruption);
    context.barracks=c.buildings.count("barracks");context.granary=c.buildings.count("granary");
    context.palace=c.buildings.count("palace");context.disorder=out.disorder;
    context.advancedGovernment=std::find(p.earlyGovernments.begin(),p.earlyGovernments.end(),government(c.owner))==p.earlyGovernments.end();
    const auto* player=participant(c.owner);
    if (player) context.personality=p.personalities.at(player->civilization);
    std::vector<int> terrain;terrain.reserve(tiles_.size());
    for (const auto& tile:tiles_) terrain.push_back(tile.terrain);
    const bool plan=rules_.rivalStrategy.enabled && rules_.generation.start.terrainScores.size()==rules_.terrains.size();
    WorldSites sites;
    if (plan) sites=evaluateWorldSites(rules_,seed_,terrain);
    else sites.region=worldRegions(rules_,terrain);
    const auto& regions=sites.region;
    const auto region=regions[size_t(c.y)*rules_.width+c.x];
    auto sameRegion=[&](int x,int y){return regions[size_t(y)*rules_.width+x]==region;};
    std::map<int,ContinentForce> forces;
    std::set<size_t> defendedRegions;std::map<size_t,size_t> humanCities;
    for (const auto& u:units_) if (rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) {
        const auto& unit=rules_.units[size_t(u.type)];
        if (u.owner==c.owner && unit.defense>0) defendedRegions.insert(regions[size_t(u.y)*rules_.width+u.x]);
        if (!sameRegion(u.x,u.y)) continue;
        auto& force=forces[u.owner];
        force.attack=numeric(uint64_t(force.attack)+uint64_t(unit.attack));
        force.defense=numeric(uint64_t(force.defense)+uint64_t(unit.defense));
    }
    for (const auto& city:cities_) {
        if (sameRegion(city.x,city.y)) ++forces[city.owner].cities;
        if (!city.owner) ++humanCities[regions[size_t(city.y)*rules_.width+city.x]];
    }
    context.continentDefense=forces[c.owner].defense;
    if (plan) {
        ContinentContext assessment;assessment.own=forces[c.owner];
        assessment.area=numeric(std::count(regions.begin(),regions.end(),region));
        assessment.sites=numeric(sites.siteCounts[region]);
        assessment.technology=knows(rules_.rivalStrategy.technology,c.owner);
        // Diplomacy is not integrated yet: relationships are unknown, not inferred
        // from human visibility or from sharing a continent.
        for (auto& player:forces) {player.second.human=player.first==0;assessment.players.push_back(player.second);}
        context.strategy=continentStrategy(rules_.rivalStrategy,assessment);
    }
    for (const auto& u:units_) if (u.owner==c.owner) {
        ++context.army;const auto& id=rules_.units[size_t(u.type)].id;++context.totalUnits[id];
        if (sameRegion(u.x,u.y)) ++context.units[id];
        if (u.x==c.x && u.y==c.y) {
            context.occupied=true;if (p.roles.at(id)==2) ++context.defenders;
        }
    }
    for (const auto& other:cities_) if (other.owner==c.owner && rules_.unit(other.production)>=0) {
        ++context.totalQueues[other.production];
        if (other.id!=c.id && sameRegion(other.x,other.y)) ++context.queues[other.production];
    }
    const auto& extended=rules_.extendedSelection;
    if (extended.enabled) {
        context.peaceWithHuman=peace_.count(c.owner)!=0;
        context.tradeRoutes=numeric(c.tradeRoutes.size());
        context.ownAdvances=numeric(researchAdvanceCount(c.owner));context.humanAdvances=numeric(researchAdvanceCount());
        for (const auto& entry:humanCities) if (entry.second>=size_t(extended.diplomatMinimumCities) && defendedRegions.count(entry.first)) context.diplomatOpportunity=true;
        for (const auto& u:units_) if (!u.owner && rules_.units[size_t(u.type)].id==extended.bomber) ++context.humanBombers;
        for (const auto& group:extended.knowledgeGroups) context.missingKnowledgeGroups.push_back(
            std::any_of(group.begin(),group.end(),[&](const std::string& id){return knows(id) && !knows(id,c.owner);}));
    }
    const auto choice=selectEconomicProduction(rules_,context,productionChoices(c.id),[&](int max){return random(max);});
    // Their native completion/mission phases are pending. A known civilian winner
    // defers reselection; it must not be silently removed to favor a military unit.
    if (choice && extended.enabled && (*choice==extended.diplomat || *choice==extended.caravan)) return;
    if (choice) {c.production=*choice;c.inheritedProduction=false;}
}

int openingSettlementDecision(const RivalOpeningRules& rules,const std::vector<int>& qualities,
                              int64_t nearestCityDistance,bool blocked) {
    if (qualities.size()!=rules.directions.size()+1) throw std::invalid_argument("Invalid settlement neighborhood");
    if (!qualities.front() || blocked) return -1;
    size_t best=0;
    for (size_t i=1;i<qualities.size();++i) if (qualities[i]>qualities[best]) best=i;
    if (qualities[best]<rules.minimumQuality || int64_t(qualities[best])+nearestCityDistance<rules.distanceThreshold) return -1;
    return int(best);
}

void Game::advanceRivalOpenings() {
    const auto& config=rules_.rivalOpening;
    if (!config.enabled || !rules_.generation.native) return;
    auto needsCity=[&](int owner) {
        return std::none_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==owner;}) &&
            std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner==owner &&
                !u.transport && u.activity==Activity::Active && rules_.units[size_t(u.type)].foundCity;});
    };
    std::vector<StartingCivilization> players=participants_;
    std::sort(players.begin(),players.end(),[](const auto& a,const auto& b){return a.slot<b.slot;});
    if (std::none_of(players.begin(),players.end(),[&](const auto& p){return p.owner && needsCity(p.owner);})) return;
    std::vector<int> terrain;terrain.reserve(tiles_.size());
    for (const auto& t:tiles_) terrain.push_back(t.terrain);
    auto quality=evaluateWorldSites(rules_,seed_,terrain).quality;
    auto markCity=[&](const City& c) {
        // Native city influence replaces eligible center/radius scores with owner
        // slots and caps the surrounding ring. Low values are never founding sites.
        const auto* player=participant(c.owner);
        const int slot=player ? player->slot : 1;
        auto mark=[&](const auto& offsets,bool excluded) {
            for (const auto& d:offsets) {
                const int x=wrap(int64_t(c.x)+d.first);const int64_t y=int64_t(c.y)+d.second;
                if (y<0 || y>=rules_.height || !tile(x,int(y))) continue;
                auto& value=quality[size_t(y)*rules_.width+x];
                if (excluded) value=slot;
                else if (value>=config.nearbyQuality) value=config.nearbyQuality;
            }
        };
        mark(config.nearbyOffsets,false);mark(config.excludedOffsets,true);
    };
    for (const auto& c:cities_) markCity(c);
    auto distance=[&](int x,int y,int otherX,int otherY) {
        int64_t dx=std::abs(int64_t(x)-otherX),dy=std::abs(int64_t(y)-otherY);
        if (rules_.wrapX) dx=std::min(dx,int64_t(rules_.width)-dx);
        return std::max(dx,dy)+std::min(dx,dy)/2;
    };
    for (const auto& p:players) {
        if (!p.owner || !needsCity(p.owner)) continue;
        std::vector<EntityId> settlers;
        for (const auto& u:units_) if (u.owner==p.owner && !u.transport &&
            u.activity==Activity::Active && rules_.units[size_t(u.type)].foundCity) settlers.push_back(u.id);
        std::sort(settlers.begin(),settlers.end());
        for (const auto id:settlers) {
            if (!needsCity(p.owner)) break;
            auto current=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
            current->moves=unitMovement(*current);
            // Every move climbs to a strictly higher quality, even on free roads.
            while (current->moves>0) {
                const int x=current->x,y=current->y;
                int64_t nearest=INT64_MAX/2;
                for (const auto& c:cities_) nearest=std::min(nearest,distance(x,y,c.x,c.y));
                bool blocked=false;
                for (const auto& other:units_) if (other.owner!=p.owner &&
                    rules_.terrains[size_t(tile(other.x,other.y)->terrain)].land &&
                    distance(x,y,other.x,other.y)<=1) {blocked=true;break;}
                std::vector<int> values{quality[size_t(y)*rules_.width+x]};
                for (const auto& d:config.directions) {
                    const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
                    values.push_back(tile(nx,ny) ? quality[size_t(ny)*rules_.width+nx] : 0);
                }
                const int decision=openingSettlementDecision(config,values,nearest,blocked);
                if (decision<0) break;
                std::string message;
                if (!decision) {
                    if (foundCity(id,suggestedCityName(p.owner),message)) markCity(cities_.back());
                    break;
                }
                const auto d=config.directions[size_t(decision-1)];
                const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
                if (cityAt(nx,ny) || !rules_.terrains[size_t(tile(nx,ny)->terrain)].land ||
                    std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner!=p.owner && u.x==nx && u.y==ny;})) break;
                if (!moveUnit({Order::Move,id,d.first,d.second},message,true) || (current->x==x && current->y==y)) break;
            }
        }
    }
    noticeArguments_.clear();
}
} // namespace firstdawn
