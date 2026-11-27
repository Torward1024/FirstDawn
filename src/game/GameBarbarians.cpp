#include "Game.h"
#include "scrp/WeightedPath.h"
#include <algorithm>
#include <unordered_set>

namespace firstdawn {
const City* Game::nearestCityBySlot(int x,int y) const {
    const City* nearest=nullptr;
    int best=INT32_MAX;
    for (const auto& city:cities_) {
        const int distance=mapDistance(x,y,city.x,city.y);
        if (!nearest || distance<best || (distance==best && city.planningSlot<nearest->planningSlot)) {
            nearest=&city;best=distance;
        }
    }
    return nearest;
}

uint64_t Game::cityTreasuryShare(const City& city,uint64_t census) const {
    if (census==UINT64_MAX || !city.population) return 0;
    const auto gold=money(city.owner),denominator=census+1;
    // The original switches the order of division and multiplication before a signed word overflows.
    if (gold<rules_.capture.goldMultiplyThreshold/city.population) return gold*city.population/denominator;
    const auto perCitizen=gold/denominator;
    if (perCitizen && city.population>UINT64_MAX/perCitizen) return UINT64_MAX;
    return perCitizen*city.population;
}

uint64_t Game::raidChance(const City& city) const {
    uint64_t census=0;
    for (const auto& town:cities_) if (town.owner==city.owner) {
        if (town.population>UINT64_MAX-census) return 0;
        census+=town.population;
    }
    return cityTreasuryShare(city,census);
}

bool Game::canSpawnRaid(size_t members) const {
    return members<=UINT64_MAX-nextId_ && members<=UINT64_MAX-units_.size() &&
        Limits::allows(limits_.units,units_.size()+members);
}

uint64_t Game::raidDraw(uint64_t range) {
    if (range<=32768) return random(int(range));
    // The DOS stream supplies 15 bits per draw. Compose draws so every slot on expanded maps is reachable.
    int bits=0;
    for (auto top=range-1;top;top>>=1) ++bits;
    uint64_t choice;
    do {
        choice=0;
        for (int remaining=bits;remaining>0;remaining-=15) {
            const int take=std::min(remaining,15);
            choice=(choice<<take)|uint64_t(random(1<<take));
        }
    } while (choice>=range);
    return choice;
}

void Game::markRaidObservers(Unit& u,int x,int y) const {
    const auto cell=size_t(y)*rules_.width+x;
    if (tiles_[cell].explored) u.seenBy.insert(0);
    for (const auto& viewer:rivalExploration_)
        if (viewer.first!=u.owner && viewer.second.count(cell)) u.seenBy.insert(viewer.first);
}

void Game::recordRaid(size_t first,int x,int y) {
    WorldAction action;
    action.kind=WorldActionKind::Raid;action.x=x;action.y=y;action.actor=units_[first].id;
    action.visible=seesUnit(0,units_[first]);
    action.after.assign(units_.begin()+first,units_.end());
    worldActions_.push_back(std::move(action));
}

void Game::disperseRaid(const Unit& u) {
    WorldAction action;
    action.kind=WorldActionKind::Disperse;action.actor=u.id;action.x=u.x;action.y=u.y;action.visible=seesUnit(0,u);
    for (const auto& member:units_) if (member.owner==u.owner && member.x==u.x && member.y==u.y)
        action.before.push_back(member);
    removeUnits({u.id});
    for (const auto& member:action.before) if (const auto* survivor=unit(member.id)) action.after.push_back(*survivor);
    worldActions_.push_back(std::move(action));
}

void Game::spawnBarbarianRaids(std::optional<WorldSites>& cache) {
    const auto& r=rules_.raids;
    if (!r.enabled || turn_<uint64_t(r.firstTurn[difficulty_])) return;
    const auto land=[&](int x,int y){return rules_.terrains[size_t(tile(x,y)->terrain)].land;};
    const auto cell=[&](int x,int y){return size_t(y)*rules_.width+x;};
    auto geography=[&]() -> const WorldSites& {
        return replacementSites_.regionAreas.empty() ? turnSites(cache) : replacementSites_;
    };
    const int owner=barbarianOwner();
    const int seaRows=rules_.height-2*r.polarMargin;
    if (turn_%r.period==uint64_t(r.period-1) && !discoveryOrigins_.count(r.stopPirates) && seaRows>0) {
        const auto& sites=geography();
        std::unordered_set<size_t> occupied;
        for (const auto& u:units_) occupied.insert(cell(u.x,u.y));
        auto eligible=[&](int x,int y) {
            const auto i=cell(x,y);
            return !land(x,y) && !occupied.count(i) && sites.regionAreas[sites.region[i]]>=size_t(r.minimumSea);
        };
        // A custom map can have no qualifying sea, or a sea unreachable by the finite DOS sampler.
        size_t fallback=tiles_.size();
        for (int y=r.polarMargin;y<rules_.height-r.polarMargin && fallback==tiles_.size();++y)
            for (int x=0;x<rules_.width;++x) if (eligible(x,y)) {fallback=cell(x,y);break;}
        if (fallback!=tiles_.size()) {
            int x=int(fallback%rules_.width),y=int(fallback/rules_.width);
            for (size_t attempt=0;attempt<std::max<size_t>(256,tiles_.size()*4);++attempt) {
                const int sx=int(raidDraw(rules_.width)),sy=r.polarMargin+int(raidDraw(seaRows));
                if (eligible(sx,sy)) {x=sx;y=sy;break;}
            }
            const int crew=1+int(std::min<uint64_t>(2,turn_/r.crewInterval));
            if (canSpawnRaid(size_t(crew)+2)) {
                const auto first=units_.size();
                const auto ship=createTribalUnit(owner,r.ship[crew==3],x,y);
                for (int i=0;i<=crew;++i) {
                    createTribalUnit(owner,i==crew ? r.leader : r.marine[discoveryOrigins_.count(r.knights)!=0],x,y);
                    auto& passenger=units_.back();
                    passenger.transport=ship;passenger.activity=Activity::Sentry;
                }
                recordRaid(first,x,y);
            }
        }
    }

    // Empty physical city slots are real misses. Expanded games extend this draw to the highest live slot.
    uint64_t slots=r.citySlots;
    for (const auto& c:cities_) slots=std::max(slots,c.planningSlot+1);
    const uint64_t draw=raidDraw(slots);
    const auto selected=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.planningSlot==draw;});
    if (selected==cities_.end() || selected->owner || uint64_t(random(100))>=raidChance(*selected)) return;
    const City* center=&*selected;
    const auto& sites=geography();
    for (int trial=1;trial<=r.attempts;++trial) {
        const int x=wrap(int64_t(center->x)+random(2*r.radius+1)-r.radius);
        const int64_t rawY=int64_t(center->y)+random(2*r.radius+1)-r.radius;
        if (trial==r.attempts) return;
        if (x<0 || x>=rules_.width || rawY<0 || rawY>=rules_.height) continue;
        const int y=int(rawY);
        center=nearestCityBySlot(x,y);
        if (mapDistance(x,y,center->x,center->y)<r.minimumDistance || !land(x,y) || stackHeadAt(x,y) ||
            sites.region[cell(x,y)]!=sites.region[cell(center->x,center->y)]) continue;
        bool blocked=false;
        for (const auto& d:rules_.rivalOpening.directions) {
            const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
            if (!tile(nx,ny) || !land(nx,ny)) continue;
            const auto* neighbor=stackHeadAt(nx,ny);
            if (neighbor && neighbor->owner!=owner) {blocked=true;break;}
        }
        if (blocked) continue;
        const auto roll=raidDraw(std::max<uint64_t>(1,center->population/2));
        const int fighters=int(std::clamp<uint64_t>(roll,r.minimumFighters,r.maximumFighters));
        if (!canSpawnRaid(size_t(fighters)+1)) return;
        const bool late=discoveryOrigins_.count(r.guerrillas)!=0;
        if (!center->owner && tile(x,y)->explored) {
            const auto key=late ? "world.guerrillas" : discoveryOrigins_.count(r.nativeUnrest) ? "world.native_unrest" : "world.uprising";
            turnEvents_.push_back({key,{{"city",center->name}},std::make_pair(center->x,center->y)});
        }
        const size_t first=units_.size();
        const auto& types=late ? r.late : r.early;
        for (int i=0;i<=fighters;++i) {
            createTribalUnit(owner,i==fighters ? r.leader : types[(i&4)!=0],x,y);
            markRaidObservers(units_.back(),x,y);
        }
        recordRaid(first,x,y);
        return;
    }
}

void Game::movePirateShip(EntityId id,const WorldSites& sites,std::set<EntityId>& disembarked) {
    const auto cell=[&](int x,int y){return size_t(y)*rules_.width+x;};
    const auto& directions=rules_.rivalOpening.directions;
    std::vector<size_t> route;
    size_t step=0;
    for (size_t budget=0;budget<tiles_.size();++budget) {
        auto* ship=editableUnit(id);
        if (!ship || !ship->moves) return;
        const auto* city=nearestCityBySlot(ship->x,ship->y);
        if (!city || ship->y<2 || ship->y>=rules_.height-2 ||
            std::none_of(units_.begin(),units_.end(),[&](const Unit& u){return u.transport==id;})) {
            disperseRaid(*ship);return;
        }
        const int distance=mapDistance(ship->x,ship->y,city->x,city->y);
        int direction=-1;
        for (size_t i=0;i<directions.size();++i) {
            const auto d=directions[i];
            const int x=wrap(int64_t(ship->x)+d.first),y=ship->y+d.second;
            const auto* ground=tile(x,y);
            if (!ground) continue;
            const auto* occupant=stackHeadAt(x,y);
            if (distance<=rules_.raids.landingDistance && y>=2 && y<rules_.height-2 && !occupant &&
                rules_.terrains[size_t(ground->terrain)].land && !cityAt(x,y)) {
                WorldAction unload;
                unload.kind=WorldActionKind::Unload;unload.actor=id;unload.x=x;unload.y=y;
                unload.before.push_back(*ship);
                markRaidObservers(*ship,x,y);
                if (ground->explored && !city->owner && sites.region[cell(x,y)]==sites.region[cell(city->x,city->y)]) {
                    const auto* beachCity=nearestCityBySlot(x,y);
                    turnEvents_.push_back({"world.pirates_land",{{"city",beachCity->name}},std::make_pair(x,y)});
                }
                ship->moves=0;
                unload.after.push_back(*ship);unload.visible=ship->seenBy.count(0)!=0;
                // Unload starts with the next passenger in circular roster order, including reused lower slots.
                std::vector<std::pair<std::pair<bool,uint64_t>,EntityId>> crew;
                for (auto& u:units_) if (u.transport==id) {
                    unload.before.push_back(u);
                    u.activity=Activity::Active;
                    unload.after.push_back(u);
                    crew.push_back({{u.rosterSlot<ship->rosterSlot,u.rosterSlot},u.id});
                }
                worldActions_.push_back(std::move(unload));
                std::sort(crew.begin(),crew.end());
                for (const auto& member:crew) {
                    disembarked.insert(member.second);
                    moveBarbarianLand(member.second,sites);
                }
                return;
            }
            if (occupant && occupant->owner!=ship->owner) {direction=int(i);break;}
        }
        if (direction<0) {
            if (!ship->goTo) {
                const City* target=nullptr;uint64_t best=0;
                std::vector<uint64_t> census(size_t(barbarianOwner())+1,0);
                for (const auto& town:cities_) {
                    auto& total=census[size_t(town.owner)];
                    total+=std::min(UINT64_MAX-total,town.population);
                }
                for (const auto& town:cities_) {
                    const auto chance=cityTreasuryShare(town,census[size_t(town.owner)]);
                    const int range=std::max(1,mapDistance(ship->x,ship->y,town.x,town.y));
                    const auto base=uint64_t(rules_.raids.targetBase);
                    const auto score=(std::min(chance,UINT64_MAX-base)+base)/uint64_t(range);
                    if (score>best || (score && score==best && town.planningSlot<target->planningSlot)) {
                        best=score;target=&town;
                    }
                }
                if (!target) {disperseRaid(*ship);return;}
                ship->goTo=std::make_pair(target->x,target->y);
            }
            if (route.empty()) {
                const auto start=cell(ship->x,ship->y),sink=tiles_.size();
                const auto target=*ship->goTo;
                std::unordered_set<size_t> blocked;
                for (const auto& u:units_) if (u.owner!=ship->owner) blocked.insert(cell(u.x,u.y));
                // A target may be inland. Prefer the closest reachable water, then the shortest voyage to it.
                auto neighbors=[&](size_t at,const auto& emit) {
                    const int x=int(at%rules_.width),y=int(at/rules_.width);
                    emit(sink,uint64_t(mapDistance(x,y,target.first,target.second))*(sink+1));
                    auto water=[&](const std::pair<int,int>& d) {
                        const int nx=wrap(int64_t(x)+d.first),ny=y+d.second;
                        const auto* t=tile(nx,ny);
                        if (t && ny>=2 && ny<rules_.height-2 && !rules_.terrains[size_t(t->terrain)].land &&
                            !blocked.count(cell(nx,ny))) emit(cell(nx,ny),1);
                    };
                    int dx=target.first-x;
                    if (rules_.wrapX && std::abs(dx)>rules_.width/2) dx+=dx>0 ? -rules_.width : rules_.width;
                    const std::pair<int,int> heading{(dx>0)-(dx<0),(target.second>y)-(target.second<y)};
                    // Among equally short crossings an unimpeded ship holds a straight course.
                    if (heading.first || heading.second) water(heading);
                    for (const auto& d:directions) if (d!=heading) water(d);
                };
                if (!scrp::PathFinder::findWeighted(start,sink,neighbors,[](size_t){return uint64_t{};},route)) return;
                route.pop_back();step=0;
            }
            if (step>=route.size()) return;
            direction=pathDirection(*ship,route[step++]);
            if (direction<0) return;
        } else {route.clear();step=0;}
        const auto d=directions[size_t(direction)];
        std::string message;
        if (!moveWithReplay(id,d.first,d.second,message)) return;
    }
}

void Game::moveBarbarianLand(EntityId id,const WorldSites& sites) {
    const auto cell=[&](int x,int y){return size_t(y)*rules_.width+x;};
    const auto sign=[](int n){return (n>0)-(n<0);};
    const auto& directions=rules_.rivalOpening.directions;
    for (size_t step=0;step<tiles_.size();++step) {
        auto* u=editableUnit(id);
        if (!u || !u->moves || u->activity!=Activity::Active) return;
        const auto* city=nearestCityBySlot(u->x,u->y);
        if (u->y<2 || u->y>=rules_.height-2) {disperseRaid(*u);return;}
        if (!city) return;
        const int distance=mapDistance(u->x,u->y,city->x,city->y);
        const bool land=rules_.terrains[size_t(tile(u->x,u->y)->terrain)].land;
        const bool sameRegion=sites.region[cell(u->x,u->y)]==sites.region[cell(city->x,city->y)];
        const bool leader=u->type==rules_.raids.leader;
        const auto role=rules_.rivalSelection.roles.find(rules_.units[size_t(u->type)].id);
        const auto stacked=[&](const Unit& other){return other.id!=id && other.owner==u->owner && other.x==u->x && other.y==u->y;};
        if (!distance && ((role!=rules_.rivalSelection.roles.end() && role->second==2) ||
            std::none_of(units_.begin(),units_.end(),stacked))) {
            u->activity=Activity::Fortified;u->moves=0;return;
        }
        if ((u->rosterSlot+turn_)%4==0 && (!sameRegion || distance>rules_.raids.landingDistance)) {
            disperseRaid(*u);return;
        }
        int aimX=-2,aimY=-2,direction=-1;
        if (!city->owner && sameRegion && (money(0)>=100 ||
            std::count_if(cities_.begin(),cities_.end(),[](const City& c){return !c.owner;})>=2)) {
            aimX=sign(city->x-u->x);aimY=sign(city->y-u->y);
            const auto path=travelPath(*u,city->x,city->y,0);
            if (!path.empty()) u->landHeading=pathDirection(*u,path.front());
        }
        if (leader && land) {
            const Unit* escort=nullptr;int gap=4;
            for (const auto& other:units_) if (other.owner==u->owner && other.id!=id && !other.transport &&
                other.type!=rules_.raids.leader && rules_.units[size_t(other.type)].domain==Domain::Land) {
                const int d=mapDistance(u->x,u->y,other.x,other.y);
                if (d<gap || (escort && d==gap && other.rosterSlot<escort->rosterSlot)) {gap=d;escort=&other;}
            }
            if (escort) {
                if (!gap) return;
                const auto path=travelPath(*u,escort->x,escort->y,0);
                if (path.empty()) return;
                direction=pathDirection(*u,path.front());
            } else if (distance>=int(turn_%8)+4) {disperseRaid(*u);return;}
        } else if (leader && distance<3) {disperseRaid(*u);return;}
        if (direction<0) {
            int64_t best=INT64_MIN;
            for (size_t i=0;i<directions.size();++i) {
                const auto d=directions[i];
                const int x=wrap(int64_t(u->x)+d.first),y=u->y+d.second;
                const auto* ground=tile(x,y);
                if (!ground || !rules_.terrains[size_t(ground->terrain)].land) continue;
                const auto* occupant=stackHeadAt(x,y);
                const auto* town=cityAt(x,y);
                int64_t score=0;
                if (leader) {
                    const auto* nearest=nearestCityBySlot(x,y);
                    score=int64_t(mapDistance(x,y,nearest->x,nearest->y))*4+rules_.terrains[size_t(ground->terrain)].movement+random(4);
                    if (occupant) score+=occupant->owner==u->owner ? 99 : -99;
                } else {
                    if (town && town->owner!=u->owner) {
                        if (!land) continue;
                        direction=int(i);break;
                    }
                    score=random(6)+(ground->mine || ground->irrigation ? 6 : 0);
                    if ((occupant && occupant->owner!=u->owner) || (town && town->owner!=u->owner)) score+=4;
                    if (occupant) {
                        if (occupant->owner==u->owner) {if (land) continue;score-=20;}
                        else {if (!land) continue;if (occupant->type!=rules_.raids.leader) score+=99;}
                    }
                    if (controlBlocks(*u,x,y)) continue;
                    if (u->landHeading==int(i)) score+=6;
                    if (d.first==aimX) score+=2;
                    if (d.second==aimY) score+=2;
                }
                if (score>best) {best=score;direction=int(i);}
            }
        }
        if (direction<0) return;
        const auto d=directions[size_t(direction)];
        u->landHeading=direction;
        const int x=u->x,y=u->y,remaining=u->moves;
        std::string message;
        if (!moveWithReplay(id,d.first,d.second,message)) return;
        const auto* after=unit(id);
        if (!after || (after->x==x && after->y==y && after->moves==remaining)) return;
    }
}
} // namespace firstdawn
