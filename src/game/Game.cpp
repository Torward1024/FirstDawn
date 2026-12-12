#include "Game.h"
#include "UnitStack.h"
#include "CityLabor.h"
#include "HallOfFame.h"
#include "WorldGeneration.h"
#include "Startup.h"
#include "Research.h"
#include "scrp/Rng.h"
#include "scrp/Utf8.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <unordered_set>
#include <array>
#include <tuple>

namespace firstdawn {
namespace {
using J = scrp::JsonValue;
J num(double n) { J value; value.type = J::Type::Number; value.number = n; return value; }
J text(const std::string& s) { J value; value.type = J::Type::String; value.str = s; return value; }
J array() { J value; value.type = J::Type::Array; return value; }
J object() { J value; value.type = J::Type::Object; return value; }
J boolean(bool b) { J value; value.type=J::Type::Bool; value.boolean=b; return value; }
void put(J& value, const char* key, J field) { value.object.emplace_back(key, std::move(field)); }
int integer(const J& value, const char* key, int lo, int hi) {
    const auto& v = value[key];
    if (v.type != J::Type::Number || !std::isfinite(v.number) || std::floor(v.number) != v.number || v.number < lo || v.number > hi)
        throw std::runtime_error(std::string("Invalid save field: ") + key);
    return v.asInt();
}
J encodeEvent(const TurnEvent& event) {
    auto row=object(),arguments=array();put(row,"key",text(event.key));
    for (const auto& argument:event.arguments) {
        auto pair=array();pair.array={text(argument.first),text(argument.second)};arguments.array.push_back(std::move(pair));
    }
    if (event.focus) {
        auto point=object();put(point,"x",num(event.focus->first));put(point,"y",num(event.focus->second));
        put(row,"focus",std::move(point));
    }
    put(row,"arguments",std::move(arguments));return row;
}
TurnEvent decodeEvent(const J& row,const Rules& rules) {
    if(!row.isObject() || row.object.size()!=2u+row.contains("focus") || !row["arguments"].isArray() || !row.contains("key")) throw std::runtime_error("Invalid saved turn event");
    if(row["key"].type!=J::Type::String || row["key"].str.empty()) throw std::runtime_error("Invalid saved event key");
    TurnEvent event;event.key=row["key"].str;
    if (row.contains("focus")) {
        const auto& point=row["focus"];
        if (!point.isObject() || point.size()!=2) throw std::runtime_error("Invalid saved event location");
        event.focus=std::make_pair(integer(point,"x",0,rules.width-1),integer(point,"y",0,rules.height-1));
    }
    for(const auto& argument:row["arguments"].array) {
        if(!argument.isArray() || argument.size()!=2 || argument.at(0).type!=J::Type::String || argument.at(1).type!=J::Type::String) throw std::runtime_error("Invalid saved event argument");
        event.arguments.emplace_back(argument.at(0).str,argument.at(1).str);
    }
    return event;
}
std::array<int,3> savedTradeRates(const J& rates) {
    if (!rates.isArray() || rates.size()!=3) throw std::runtime_error("Invalid saved trade rates");
    std::array<int,3> result{};
    for (size_t i=0;i<result.size();++i) {
        const auto& rate=rates.at(i);
        if (rate.type!=J::Type::Number || !std::isfinite(rate.number) || std::floor(rate.number)!=rate.number || rate.number<0 || rate.number>10)
            throw std::runtime_error("Invalid saved trade rate");
        result[i]=rate.asInt();
    }
    if (result[0]+result[1]+result[2]!=10) throw std::runtime_error("Saved trade rates do not sum to ten");
    return result;
}
// Saved rules identify the active campaign. JSON object members have no ordering;
// the order of technology slots, directions and other arrays remains significant.
bool sameRules(const J& lhs,const J& rhs) {
    if (lhs.type!=rhs.type) return false;
    switch (lhs.type) {
    case J::Type::Null: return true;
    case J::Type::Bool: return lhs.boolean==rhs.boolean;
    case J::Type::Number: return lhs.number==rhs.number;
    case J::Type::String: return lhs.str==rhs.str;
    case J::Type::Array:
        return lhs.array.size()==rhs.array.size() && std::equal(lhs.array.begin(),lhs.array.end(),rhs.array.begin(),sameRules);
    case J::Type::Object:
        if (lhs.object.size()!=rhs.object.size()) return false;
        for (const auto& field:lhs.object) {
            const auto* name=field.first.c_str();
            if (!rhs.contains(name) || !sameRules(field.second,rhs[name])) return false;
        }
        return true;
    }
    return false;
}
J beforeWorldGeneration(J rules) {
    for (auto& field:rules.object) if (field.first=="generator") {
        auto& fields=field.second.object;
        fields.erase(std::remove_if(fields.begin(),fields.end(),[](const auto& p) {
            return p.first=="algorithm" || p.first=="civ1" || p.first=="sizes";
        }),fields.end());
    }
    return rules;
}
void worldDimensions(Rules& rules,WorldSettings& world,const Limits& limits) {
    const auto& source=rules.source["world"];
    if (world.earth) {
        if (!rules.generation.native || (world.width && (world.width!=rules.generation.referenceWidth ||
            world.height!=rules.generation.referenceHeight))) throw std::runtime_error("Earth requires its original dimensions");
        world.width=rules.generation.referenceWidth;world.height=rules.generation.referenceHeight;
    }
    if (!world.width) {world.width=source["width"].asInt();world.height=source["height"].asInt();}
    if (world.width<8 || world.height<8 ||
        !Limits::allows(limits.mapWidth,world.width) || !Limits::allows(limits.mapHeight,world.height) ||
        !Limits::allows(limits.mapTiles,uint64_t(world.width)*uint64_t(world.height)))
        throw std::runtime_error("World dimensions exceed supported settings or limits.json");
    rules.width=world.width;rules.height=world.height;
    rules.startX=int(int64_t(source["start_x"].asInt())*rules.width/source["width"].asInt());
    rules.startY=std::clamp(int(int64_t(source["start_y"].asInt())*rules.height/source["height"].asInt()),1,rules.height-2);
}
uint64_t add(uint64_t a, uint64_t b) {
    if (b > UINT64_MAX - a) throw std::runtime_error("City counter overflow");
    return a+b;
}
uint64_t multiply(uint64_t a, uint64_t b) {
    if (b && a > UINT64_MAX/b) throw std::runtime_error("City counter overflow");
    return a*b;
}
uint64_t fraction(uint64_t value,uint64_t numerator,uint64_t denominator) {
    // Split before multiplying to retain exact counters at the storage boundary.
    return add(multiply(value/denominator,numerator),multiply(value%denominator,numerator)/denominator);
}
void eraseField(J& value,const char* name) {
    value.object.erase(std::remove_if(value.object.begin(),value.object.end(),[&](const auto& field){return field.first==name;}),value.object.end());
}
J beforeImprovements(J rules) {
    eraseField(rules,"improvements");
    for (auto& field:rules.object) {
        if (field.first=="terrains") for (auto& node:field.second.array) eraseField(node,"work");
        if (field.first=="units") for (auto& node:field.second.array) eraseField(node,"work_per_turn");
    }
    return rules;
}
J beforeWorkers(J rules) {
    for (auto& field:rules.object) if (field.first=="improvements") {
        eraseField(field.second,"pollution_cleanup_turns");eraseField(field.second,"pollution_yield_divisor");
    }
    for (auto& field:rules.object) if (field.first=="cities")
        for (auto& cityField:field.second.object) if (cityField.first=="economy")
            for (const auto* key:{"specialists","specialist_cycle","population_per_step","productive_specialist_slots"}) eraseField(cityField.second,key);
    return rules;
}
J beforeWorkRetarget(J rules) {
    for (auto& f:rules.object) {
        if (f.first=="improvements") eraseField(f.second,"terrain_change_work");
        if (f.first=="research") eraseField(f.second,"offer_selection");
    }
    return rules;
}
J beforeRoadContinuation(J rules) {
    rules=beforeWorkRetarget(std::move(rules));
    for (auto& f:rules.object) if (f.first=="improvements") eraseField(f.second,"road_auto_railroad");
    return rules;
}
J beforeWorkSpeed(J rules) {
    rules=beforeRoadContinuation(std::move(rules));
    for (auto& f:rules.object) if (f.first=="technologies") for (auto& tech:f.second.array)
        if (tech["id"].asString()=="explosives") for (auto& property:tech.object)
            if (property.first=="effects" && !property.second.contains("worker_multiplier"))
                put(property.second,"worker_multiplier",num(2));
    return rules;
}
J beforePillage(J rules) {
    rules=beforeWorkSpeed(std::move(rules));
    for (auto& f:rules.object) {
        if (f.first=="improvements") eraseField(f.second,"pillage_priority");
        if (f.first=="units") for (auto& unit:f.second.array) eraseField(unit,"can_pillage");
    }
    return rules;
}
J beforeEngineering(J rules) {
    rules=beforePillage(std::move(rules));
    for (auto& f:rules.object) {
        if (f.first=="improvements") {
            eraseField(f.second,"bridge_terrains");
            for (auto& p:f.second.object) {
                if (p.first=="railroad_turns") p.second=num(2);
                if (p.first=="fortress_turns") p.second=num(3);
            }
        }
        if (f.first=="terrains") for (auto& t:f.second.array) if (t["id"].asString()=="river")
            for (auto& w:t.object) if (w.first=="work") for (auto& job:w.second.object) if (job.first=="road")
                for (auto& value:job.second.object) if (value.first=="turns") value.second=num(0);
    }
    return rules;
}
J beforeCapture(J rules) { rules=beforeEngineering(std::move(rules));eraseField(rules,"capture");return rules; }
J beforeCombat(J rules) {
    rules=beforeCapture(std::move(rules));
    eraseField(rules,"combat");
    for (auto& field:rules.object) if (field.first=="units") for (auto& unit:field.second.array) {
        eraseField(unit,"intercepts_air");eraseField(unit,"attack_exhausts_movement");
    }
    return rules;
}
J beforeResearch(J rules) {
    rules=beforeCombat(std::move(rules));
    eraseField(rules,"technologies");eraseField(rules,"research");eraseField(rules,"buildings");
    eraseField(rules,"civilizations");eraseField(rules,"default_civilization");
    for (const auto* key:{"governments","default_government","policies","calendar"}) eraseField(rules,key);
    for (auto& field:rules.object) {
        if (field.first=="terrains") for (auto& node:field.second.array) {eraseField(node,"defense_percent");eraseField(node,"shield_pattern");if (node["id"].asString()=="grassland" || node["id"].asString()=="river") for (auto& f:node.object) if (f.first=="yield") for (auto& y:f.second.object) if (y.first=="shields") y.second=num(0);}
        if (field.first=="improvements") for (const auto* key:{"railroad_turns","fortress_turns","bridge_technology","railroad_technology","fortress_technology"}) eraseField(field.second,key);
        if (field.first=="units") {
            auto& units=field.second.array;
            units.erase(std::remove_if(units.begin(),units.end(),[](const J& u){return u["id"].asString()!="settlers" && u["id"].asString()!="militia";}),units.end());
            for (auto& unit:units) for (const auto* key:{"requires","obsolete_by","domain","attack","defense","fuel_turns","transport_capacity","ability","requires_wonders","military_support","ignores_walls","submarine","carrier","trireme"}) eraseField(unit,key);
        }
        if (field.first=="cities") for (auto& city:field.second.object) if (city.first=="economy") eraseField(city.second,"trade_rates");
    }
    return rules;
}
std::vector<std::pair<int,int>> rankedCityTiles(const Game& game,const City& city,const std::unordered_set<size_t>& claimed,
        const std::unordered_map<size_t,int>& occupied,bool assignments,uint64_t specialists=0,bool civilDisorder=false) {
    const auto& rules=game.rules();
    const bool classic=game.campaignTurns() && !rules.economy.workerScan.empty();
    const auto& scan=classic ? rules.economy.workerScan : rules.economy.radius;
    std::vector<LaborTile> candidates,retained;
    std::unordered_set<size_t> seen;
    for (const auto& offset:scan) {
        const int x=game.wrap(int64_t(city.x)+offset.first);const int64_t y=int64_t(city.y)+offset.second;
        if (y<0 || y>=rules.height) continue;
        const auto* tile=game.tile(x,int(y));
        if (!tile || (classic ? !game.exploredBy(city.owner,x,int(y)) : !city.owner && !tile->explored) || game.cityAt(x,int(y))) continue;
        const size_t index=size_t(y)*rules.width+x;
        const auto army=occupied.find(index);
        const bool keep=classic && assignments && retained.size()<city.population &&
            std::find(city.workers.begin(),city.workers.end(),std::make_pair(x,int(y)))!=city.workers.end();
        if ((army!=occupied.end() && army->second!=city.owner) || (!keep && claimed.count(index)) || !seen.insert(index).second) continue;
        (keep ? retained : candidates).push_back({x,int(y),game.tileYield(x,int(y),false,city.id)});
    }
    if (classic && assignments) {
        const auto& gov=rules.governments[size_t(rules.government(game.government(city.owner)))].effects;
        uint64_t food=multiply(city.population,rules.economy.foodPerCitizen),paid=0;
        for (const auto& u:game.units()) if (u.owner==city.owner && u.home==city.id) {
            const auto& type=rules.units[size_t(u.type)];
            food=add(food,multiply(type.foodSupport,uint64_t(effect(gov,"settler_food"))));
            if (type.militarySupport) ++paid;
        }
        const auto free=effect(gov,"free_support_population") ? city.population : uint64_t(effect(gov,"free_support"));
        candidates=allocateCityLabor(std::move(candidates),game.tileYield(city.x,city.y,true,city.id),city.population,food,
            paid>free ? paid-free : 0,rules.economy.scarcityWeights,std::move(retained),specialists,civilDisorder);
    } else if (!classic) {
        auto priority=[&](const LaborTile& p) {
            long double score=0;
            for (size_t i=0;i<3;++i) score+=static_cast<long double>(p.yield[i])*rules.economy.priority[i];
            return score;
        };
        std::stable_sort(candidates.begin(),candidates.end(),[&](const auto& a,const auto& b){return priority(a)>priority(b);});
    }
    std::vector<std::pair<int,int>> result;
    for (const auto& tile:candidates) result.emplace_back(tile.x,tile.y);
    return result;
}

void arrangeRivalWorkers(const Game& game,City& city,uint64_t specialists) {
    const auto width=game.rules().width;
    std::unordered_map<size_t,int> occupied;
    for (const auto& u:game.units()) occupied.emplace(size_t(u.y)*width+u.x,u.owner);
    const auto& radius=game.rules().economy.workerScan;
    const bool contested=std::any_of(radius.begin(),radius.end(),[&](const auto& offset) {
        const int x=game.wrap(int64_t(city.x)+offset.first);
        const int64_t y=int64_t(city.y)+offset.second;
        if (x<0 || x>=width || y<0 || y>=game.rules().height) return false;
        const auto army=occupied.find(size_t(y)*width+x);
        return army!=occupied.end() && !army->second;
    });
    if (city.disorderTurns || (!contested && (city.planningSlot+game.turn())%4==0)) city.workers.clear();
    std::unordered_set<size_t> claimed;
    for (const auto& neighbor:game.cities()) if (neighbor.id!=city.id) {
        for (const auto& p:neighbor.workers) claimed.insert(size_t(p.second)*width+p.first);
    }
    city.workers=rankedCityTiles(game,city,claimed,occupied,true,city.disorderTurns ? specialists : 0,city.disorderTurns!=0);
    if (city.workers.size()>city.population) city.workers.resize(size_t(city.population));
    const auto idle=city.population-city.workers.size();
    city.manualWorkers=idle>0;
    city.specialistRoles.erase(city.specialistRoles.lower_bound(idle),city.specialistRoles.end());
}
}
int Game::wrap(int64_t x) const {
    if (!rules_.wrapX) return x < std::numeric_limits<int>::min() || x > std::numeric_limits<int>::max() ? -1 : int(x);
    return int((int64_t(x) % rules_.width + rules_.width) % rules_.width);
}
const Tile* Game::tile(int x, int y) const {
    x = wrap(x);
    if (x < 0 || x >= rules_.width || y < 0 || y >= rules_.height || tiles_.empty()) return nullptr;
    return &tiles_[size_t(y) * rules_.width + x];
}
const Unit* Game::unit(EntityId id) const {
    for (const auto& u : units_) if (u.id == id) return &u;
    return nullptr;
}
bool Game::hasReadyUnit() const {
    return !turnPending() && !gameOver() && !awaitingYearLimitChoice() && std::any_of(units_.begin(),units_.end(),[](const Unit& unit) {
        return unit.owner==0 && unit.activity==Activity::Active && unit.moves>0;
    });
}
bool Game::irrigationWater(int x,int y) const {
    const auto* current=tile(x,y);if (!current) return false;
    const auto& water=rules_.improvements;
    auto includes=[](const auto& list,int id){return std::find(list.begin(),list.end(),id)!=list.end();};
    if (includes(water.selfWaterTerrains,current->terrain)) return true;
    for (const auto& offset:water.waterOffsets) {
        const int nx=wrap(int64_t(x)+offset.first);const int64_t ny=int64_t(y)+offset.second;
        if (ny<0 || ny>=rules_.height) continue;
        const auto* n=tile(nx,int(ny));if (!n) continue;
        if (!water.citiesSupplyWater && cityAt(nx,int(ny))) continue;
        if (n->irrigation || includes(water.waterTerrains,n->terrain)) return true;
    }
    return false;
}
const TerrainResource* Game::tileResource(int x,int y) const {
    const auto* cell=tile(x,y);
    if (!cell || !worldSpecial(rules_,seed_,wrap(x),y)) return nullptr;
    const auto& resource=rules_.terrains[size_t(cell->terrain)].resource;
    return resource ? &*resource : nullptr;
}
std::array<uint64_t,3> Game::tileYield(int x,int y,bool center,EntityId workedCity,GovernmentSurvey* survey) const {
    std::array<uint64_t,3> out{};
    const auto* cell=tile(x,y);if (!cell) return out;
    const auto& terrain=rules_.terrains[size_t(cell->terrain)];
    const auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==workedCity;});
    const auto& regime=government(city==cities_.end() ? 0 : city->owner);
    const auto& gov=rules_.governments[size_t(rules_.government(regime))].effects;
    const auto festival=rules_.celebration.tradeBonus.find(regime);
    const bool celebrating=city!=cities_.end() && city->celebrating && festival!=rules_.celebration.tradeBonus.end();
    const auto* resource=tileResource(x,y);
    for (size_t i=0;i<3;++i) {
        out[i]=resource ? resource->yield[i] : terrain.yield[i];
        if (i==0 && cell->irrigation) out[i]=add(out[i],terrain.work[1].bonus);
        if (i==1) {
            const bool masked=!terrain.shieldAt(wrap(x),y);
            if (masked) out[i]=0;
            // Older mod patterns mask the base yield only. DOS masks the mine as well.
            if (cell->mine && !(masked && terrain.shieldMaskExcludes)) out[i]=add(out[i],terrain.work[2].bonus);
        }
        if (i==2 && cell->road) out[i]=add(out[i],terrain.work[0].bonus);
        if (center) out[i]=std::max(out[i],rules_.economy.centerMinimum[i]);
        if (i==2 && out[i] && city!=cities_.end()) out[i]=add(out[i],uint64_t(cityEffect(*city,"trade_bonus")));
        if (cell->railroad) out[i]=add(out[i],fraction(out[i],uint64_t(effect(rules_.policies,"railroad_yield_percent")),100));
        if (survey) {
            if (!celebrating && out[i]>=rules_.economy.despotismThreshold) survey->support-=2;
            if (i==2 && out[i]) ++survey->trade;
        }
        if (!celebrating && effect(gov,"despotism_penalty") && out[i]>=rules_.economy.despotismThreshold) --out[i];
        if (i==2 && out[i]) out[i]=add(out[i],uint64_t(celebrating ? festival->second : effect(gov,"trade_tile_bonus")));
        if (cell->pollution) {
            const auto divisor=rules_.improvements.pollutionYieldDivisor;
            out[i]=out[i]/divisor+(out[i]%divisor ? 1 : 0);
        }
    }
    return out;
}
const City* Game::cityAt(int x, int y) const {
    x = wrap(x); for (const auto& city : cities_) if (city.x == x && city.y == y) return &city;
    return nullptr;
}
bool Game::hasGarrison(const City& city) const {
    return std::any_of(units_.begin(), units_.end(), [&](const Unit& u) {
        return u.owner==city.owner && u.x==city.x && u.y==city.y && (u.activity==Activity::Sentry || u.activity==Activity::Fortified);
    });
}
int Game::mapDistance(int x1,int y1,int x2,int y2) const {
    int dx=std::abs(x1-x2);
    if (rules_.wrapX) dx=std::min(dx,rules_.width-dx);
    const int dy=std::abs(y1-y2);
    return int(std::min<int64_t>(INT32_MAX,int64_t(std::max(dx,dy))+std::min(dx,dy)/2));
}

uint64_t Game::tradeCorruption(const City& c,uint64_t gross,bool local) const {
    const auto& gov=rules_.governments[size_t(rules_.government(government(c.owner)))].effects;
    int distance=32;
    for (const auto& palace:cities_) if (palace.owner==c.owner && cityEffect(palace,"capital")) {
        distance=std::min(32,mapDistance(c.x,c.y,palace.x,palace.y));break;
    }
    if (effect(gov,"corruption_distance")) distance=effect(gov,"corruption_distance");
    const int denominator=effect(gov,"corruption_denominator");
    uint64_t loss=denominator ? fraction(gross,uint64_t(distance)*effect(gov,"corruption_numerator"),uint64_t(denominator)) : 0;
    const int divisor=cityEffect(c,"corruption_divisor");
    if (divisor) loss/=uint64_t(divisor);
    else if (local && cityEffect(c,"capital")) loss/=2;
    return std::min(gross,loss);
}

std::map<EntityId,uint64_t> Game::localCityTrade() const {
    std::map<EntityId,uint64_t> result;
    const auto labor=cityOutputs(false);
    for (size_t i=0;i<cities_.size();++i) {
        const auto& c=cities_[i];
        auto gross=tileYield(c.x,c.y,true,c.id)[2];
        for (const auto& p:labor[i].worked) gross=add(gross,tileYield(p.first,p.second,false,c.id)[2]);
        result.emplace(c.id,gross-tradeCorruption(c,gross,true));
    }
    return result;
}

std::map<EntityId,uint64_t> Game::cachedCityTrade() const {
    std::map<EntityId,uint64_t> bases;
    if (std::any_of(cities_.begin(),cities_.end(),[](const City& c){return !c.lastLocalTrade;}))
        bases=localCityTrade();
    for (const auto& c:cities_) if (c.lastLocalTrade) bases[c.id]=*c.lastLocalTrade;
    return bases;
}

int cityPollutionChance(uint64_t shields,int divisor,uint64_t population,int smogAdvances,int threshold) {
    const auto total=add(shields/uint64_t(divisor),fraction(population,uint64_t(smogAdvances),4));
    return total>uint64_t(threshold) ? int(std::min<uint64_t>(INT32_MAX/2,total-uint64_t(threshold))) : 0;
}

std::vector<CityOutput> Game::cityOutputs(bool economy,const std::array<int,3>* humanRates,EntityId only,bool rankVacancies) const {
    std::vector<CityOutput> result(only ? 1 : cities_.size());
    std::vector<size_t> slots;
    for (size_t i=0;i<cities_.size();++i) slots.push_back(i);
    std::stable_sort(slots.begin(),slots.end(),[&](size_t a,size_t b){return cities_[a].planningSlot<cities_[b].planningSlot;});
    std::map<EntityId,uint64_t> routeBases;
    if (economy && std::any_of(cities_.begin(),cities_.end(),[&](const City& c){
        return (!only || c.id==only) && !c.tradeRoutes.empty();
    })) {
        routeBases=cachedCityTrade();
    }
    std::unordered_set<size_t> claimed;
    for (const auto& c : cities_) claimed.insert(size_t(c.y)*rules_.width+c.x);
    std::unordered_map<size_t,int> occupied;
    if (campaignTurns_) for (const auto& u:units_) occupied.emplace(size_t(u.y)*rules_.width+u.x,u.owner);
    auto available=[&](const City& city,const std::pair<int,int>& p) {
        const auto index=size_t(p.second)*rules_.width+p.first;
        auto army=occupied.find(index);
        return !campaignTurns_ || (exploredBy(city.owner,p.first,p.second) && (army==occupied.end() || army->second==city.owner));
    };
    // Existing claims take priority when two city radii overlap.
    for (const auto& c:cities_) if (c.manualWorkers || campaignTurns_)
        for (const auto& p:c.workers) if (available(c,p)) claimed.insert(size_t(p.second)*rules_.width+p.first);
    for (const auto slot:slots) {
        const auto& c=cities_[slot];CityOutput out;
        auto* survey=campaignTurns_ && c.owner && !rules_.campaignDifficulty.wonderDraws.empty() ? &out.governmentSurvey : nullptr;
        const bool selected=!only || only==c.id;
        if (economy && selected) {
            const auto center = tileYield(c.x,c.y,true,c.id,survey);
            out.food=center[0]; out.shields=center[1]; out.trade=center[2];
        }
        if (c.manualWorkers) {for (const auto& point:c.workers) if (available(c,point)) out.worked.push_back(point);}
        else {
            out.worked=rankedCityTiles(*this,c,claimed,occupied,true);
            out.worked.resize(size_t(std::min<uint64_t>(c.population,out.worked.size())));
        }
        for (const auto& p:out.worked) {
            claimed.insert(size_t(p.second)*rules_.width+p.first);
            if (economy && selected) {
                const auto values=tileYield(p.first,p.second,false,c.id,survey);
                out.food=add(out.food,values[0]);out.shields=add(out.shields,values[1]);out.trade=add(out.trade,values[2]);
            }
        }
        // Other cities still claim their shared tiles when querying one city.
        if (!selected) continue;
        const uint64_t count=c.population-out.worked.size(),limit=rules_.economy.productiveSpecialistSlots;
        const uint64_t productive=limit ? std::min(count,limit) : count;
        out.specialists[0]=productive;
        for (const auto& [index,role]:c.specialistRoles) {
            if (index>=productive) break;
            --out.specialists[0];++out.specialists[size_t(role)];
        }
        const auto idle=count-productive;
        out.specialists[size_t(Specialist::Taxman)]+=idle;
        if (!economy) { result[only ? 0 : slot]=std::move(out);continue; }
        const auto& gov=rules_.governments[size_t(rules_.government(government(c.owner)))].effects;
        out.localTrade=out.trade-tradeCorruption(c,out.trade,true);
        for (const auto id:c.tradeRoutes) {
            const auto dest=std::find_if(cities_.begin(),cities_.end(),[&](const City& other){return other.id==id;});
            const auto& p=rules_.specialMissions;
            const int divisor=dest->owner==c.owner ? p.domesticDivisor : p.foreignDivisor;
            const auto bonus=add(add(out.trade,routeBases.at(id)),uint64_t(p.routeRounding))/uint64_t(divisor);
            out.routeIncome.push_back(bonus);
            out.displayRouteIncome.push_back(add(add(out.localTrade,routeBases.at(id)),uint64_t(p.routeRounding))/uint64_t(divisor));
            out.trade=add(out.trade,bonus);
        }
        out.corruption=tradeCorruption(c,out.trade);
        const auto& rates=(!c.owner && humanRates) ? *humanRates : tradeRates(c.owner);
        const auto allocation=allocateTrade(out.trade,out.corruption,rates);
        out.luxuries=allocation[0];out.taxes=allocation[1];out.science=allocation[2];
        uint64_t* specialistOutputs[]={&out.luxuries,&out.taxes,&out.science};
        for (size_t role=0;role<3;++role) for (size_t i=0;i<3;++i)
            *specialistOutputs[i]=add(*specialistOutputs[i],multiply(out.specialists[role]-(role==size_t(Specialist::Taxman) ? idle : 0),
                                                                       rules_.economy.specialists[role].yield[i]));
        // Tax/luxury buildings compound; science buildings use the same base.
        for (const auto& id:c.buildings) {
            const auto& b=rules_.buildings[size_t(rules_.building(id))];
            out.taxes=add(out.taxes,fraction(out.taxes,uint64_t(effect(b.effects,"tax_bonus_percent")),100));
            out.luxuries=add(out.luxuries,fraction(out.luxuries,uint64_t(effect(b.effects,"luxury_bonus_percent")),100));
        }
        const auto baseScience=out.science;
        for (const auto& id:c.buildings) {
            const auto& b=rules_.buildings[size_t(rules_.building(id))];
            out.science=add(out.science,fraction(baseScience,uint64_t(b.scienceBonus),100));
            const int divisor=id=="library" ? cityEffect(c,"library_bonus_divisor") : id=="university" ? cityEffect(c,"university_bonus_divisor") : 0;
            if (divisor) out.science=add(out.science,baseScience/uint64_t(divisor));
        }
        out.science=multiply(out.science,uint64_t(std::max(1,cityEffect(c,"science_multiplier"))));
        out.shields=industrialShields(c,out.shields);
        const int pollutionDivisor=std::max(1,cityEffect(c,"pollution_divisor"));
        const int smog=cityEffect(c,"no_population_pollution") ? 0 : technologyEffect("population_pollution",c.owner);
        out.pollutionChance=cityPollutionChance(out.shields,pollutionDivisor,c.population,smog,effect(rules_.policies,"pollution_shield_threshold"));
        out.consumption=multiply(c.population,rules_.economy.foodPerCitizen);
        uint64_t supported=0,abroad=0;
        for (const auto& u : units_) if (u.home==c.id) {
            const auto& spec=rules_.units[size_t(u.type)];
            if (spec.militarySupport) {
                ++supported;
                if (!spec.foundCity && (spec.domain==Domain::Air || u.x!=c.x || u.y!=c.y)) ++abroad;
            }
            out.consumption=add(out.consumption,multiply(spec.foodSupport,uint64_t(effect(gov,"settler_food"))));
        }
        const uint64_t free=effect(gov,"free_support_population") ? c.population : uint64_t(effect(gov,"free_support"));
        if (survey) {
            const auto& p=rules_.campaignDifficulty;
            const auto* who=participant(c.owner);
            const auto personality=who && rules_.rivalSelection.personalities.count(who->civilization) ?
                rules_.rivalSelection.personalities.at(who->civilization) : 0;
            const auto shortfall=supported>out.shields ? supported-out.shields : 0;
            survey->support+=int64_t(std::min(supported,c.population))+int64_t(shortfall)*p.shortfallWeight;
            survey->trade-=int64_t(abroad)*(p.abroadPenalties[c.buildings.count(p.marketplace) ? 1 : 0]-personality);
        }
        out.grossShields=out.shields;
        out.support=supported>free ? supported-free : 0;
        out.shields=out.support<out.shields ? out.shields-out.support : 0;
        const uint64_t content=uint64_t(effect(rules_.policies,"initial_content"));
        const uint64_t difficulty=uint64_t(difficulty_);
        const uint64_t initiallyContent=c.owner ? uint64_t(effect(rules_.policies,"rival_initial_content")) : content>difficulty ? content-difficulty : 0;
        out.unhappy=c.population>initiallyContent ? c.population-initiallyContent : 0;
        const uint64_t specialists=add(add(out.specialists[0],out.specialists[1]),out.specialists[2]);
        auto normalize=[&]() {
            const auto mood=normalizeMood({out.happy,out.unhappy},c.population,specialists);
            out.happy=mood.happy;out.unhappy=mood.unhappy;
        };
        auto stage=[&](HappinessStage kind,bool visible) {out.happiness[size_t(kind)]={{out.happy,out.unhappy},visible};};
        normalize();stage(HappinessStage::Base,true);
        out.happy=out.luxuries/uint64_t(std::max(1,effect(rules_.policies,"luxuries_per_happy")));normalize();
        stage(HappinessStage::Luxury,out.happy!=0);
        uint64_t relieved=uint64_t(cityEffect(c,"content"));
        if (c.buildings.count("temple")) {
            const auto& temple=rules_.buildings[size_t(rules_.building("temple"))];
            const auto base=uint64_t(effect(temple.effects,"content"));
            const auto bonus=uint64_t(technologyEffect("temple_bonus",c.owner));
            const bool available=buildingContentAvailable(c,temple);
            const int multiplier=std::max(1,cityEffect(c,"temple_multiplier"));
            // Mysticism supplies its content tier even without the construction knowledge.
            const auto value=available || bonus ? add(base,bonus) : 0;
            auto extra=bonus;if (!available && bonus) extra=add(extra,base);
            // Oracle still adds the base amount when neither technology is known.
            extra=add(extra,multiply(std::max(base,value),uint64_t(multiplier-1)));
            relieved=add(relieved,extra);
        }
        if (c.buildings.count("cathedral") && buildingContentAvailable(c,rules_.buildings[size_t(rules_.building("cathedral"))]))
            relieved=add(relieved,uint64_t(cityEffect(c,"cathedral_bonus")));
        out.unhappy=out.unhappy>relieved ? out.unhappy-relieved : 0;normalize();
        for (const char* id:{"colosseum","cathedral","temple"}) if (c.buildings.count(id) &&
            (std::string(id)!="cathedral" || buildingContentAvailable(c,rules_.buildings[size_t(rules_.building(id))]))) out.happinessBuildings.emplace_back(id);
        stage(HappinessStage::Buildings,c.buildings.count("temple") || c.buildings.count("cathedral") || c.buildings.count("colosseum"));
        if (effect(gov,"martial_law")) {
            std::vector<const Unit*> stack;
            for (const auto& unit:units_) if (unit.owner==c.owner && unit.x==c.x && unit.y==c.y) stack.push_back(&unit);
            orderUnitStack(stack);
            for (const auto* unit:stack) if (rules_.units[size_t(unit->type)].attack>0) {
                out.happinessGarrison.push_back(unit->id);
                if (out.unhappy) --out.unhappy;
            }
        }
        const int penalty=std::max(0,effect(gov,"war_unhappiness")-cityEffect(c,"war_unhappiness_reduction"));
        out.militaryUnhappiness=multiply(abroad,uint64_t(penalty));
        out.unhappy=add(out.unhappy,out.militaryUnhappiness);
        normalize();stage(HappinessStage::Military,true);
        const auto beforeWonders=CityMood{out.happy,out.unhappy}.balance();
        out.happy=add(out.happy,uint64_t(cityEffect(c,"happy")));
        if (cityEffect(c,"all_content")) out.unhappy=0;
        const auto lateContent=uint64_t(cityEffect(c,"content_after_military"));
        out.unhappy=out.unhappy>lateContent ? out.unhappy-lateContent : 0;
        normalize();stage(HappinessStage::Wonders,CityMood{out.happy,out.unhappy}.balance()!=beforeWonders);
        out.disorder=out.unhappy>out.happy;
        out.foodBox=cityFoodBox(c);
        result[only ? 0 : slot]=std::move(out);
    }
    size_t i=0;
    for (const auto& city:cities_) {
        if (only && city.id!=only) continue;
        auto blocked=claimed;
        for (const auto& p:result[i].worked) blocked.erase(size_t(p.second)*rules_.width+p.first);
        result[i].available=rankedCityTiles(*this,city,blocked,occupied,rankVacancies);
        ++i;
    }
    return result;
}
bool Game::workable(const City& c,int x,int y) const {
    const auto* target=tile(x,y);
    if (!target || (campaignTurns_ ? !exploredBy(c.owner,x,y) : !c.owner && !target->explored) || cityAt(x,y)) return false;
    if (campaignTurns_ && std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner!=c.owner && u.x==x && u.y==y;})) return false;
    for (const auto& p:rules_.economy.radius) if (wrap(int64_t(c.x)+p.first)==x && int64_t(c.y)+p.second==y) return true;
    return false;
}
void Game::normalizeWorkers() {
    std::unordered_set<size_t> claimed;
    for (auto& c:cities_) if (c.manualWorkers || !c.workers.empty()) {
        std::vector<std::pair<int,int>> retained;
        for (const auto& p:c.workers) {
            if (!workable(c,p.first,p.second) || retained.size()>=c.population) continue;
            if (claimed.insert(size_t(p.second)*rules_.width+p.first).second) retained.push_back(p);
        }
        c.workers=std::move(retained);
        const uint64_t spare=c.population-c.workers.size();
        for (auto it=c.specialistRoles.begin();it!=c.specialistRoles.end();) {
            if (it->first>=spare || c.population<rules_.economy.specialists[size_t(it->second)].minimumPopulation) it=c.specialistRoles.erase(it);
            else ++it;
        }
    }
}
std::optional<uint64_t> Game::populationWithCity(uint64_t total,uint64_t size,uint64_t step) {
    // Divide the even factor of n*(n+1) before multiplying.
    const uint64_t a=size%2 ? size : size/2,b=size%2 ? size/2+1 : size+1;
    try {return add(total,multiply(multiply(a,b),step));}
    catch (const std::runtime_error&) {return std::nullopt;}
}
PopulationSummary Game::population() const {
    PopulationSummary result;const auto outputs=cityOutputs(false);
    for (size_t i=0;i<cities_.size();++i) {
        if (cities_[i].owner!=0) continue;
        const auto size=cities_[i].population;result.citizens=add(result.citizens,size);
        result.workers=add(result.workers,outputs[i].worked.size());
        for (size_t role=0;role<3;++role) result.specialists[role]=add(result.specialists[role],outputs[i].specialists[role]);
        if (result.inhabitants) result.inhabitants=populationWithCity(*result.inhabitants,size,rules_.economy.populationPerStep);
    }
    return result;
}
uint64_t CivilizationScore::peaceBonus(const CivilizationScoreRules& p) const {
    return std::min<uint64_t>(p.peaceCap,multiply(std::min<uint64_t>(peaceTurns,p.peaceCap),p.peacePoints));
}
uint64_t CivilizationScore::shipBonus(const CivilizationScoreRules& p) const {
    return fraction(shipPopulation,shipSuccess,p.shipDivisor);
}
uint64_t CivilizationScore::total(const CivilizationScoreRules& p) const {
    uint64_t remaining=multiply(pollution,p.pollutionPenalty), points=0;
    for (const auto credit:{citizens,multiply(wonders,p.wonderPoints),multiply(future,p.futurePoints),peaceBonus(p),shipBonus(p)}) {
        const auto deduction=std::min(credit,remaining);
        remaining-=deduction;
        points=add(points,credit-deduction);
    }
    return points;
}
uint64_t civilizationRating(uint64_t points,int difficulty,const CivilizationScoreRules& p) {
    return fraction(points,uint64_t(difficulty+1),p.ratingDivisor);
}
CivilizationScore Game::calculateScore(ScoreDetails* details) const {
    const auto& p=rules_.civilizationScore;
    if (details) *details={};
    // DOS sets tax to 6 minus science, giving exactly four luxury tenths. When
    // tax is negative, the original allocation clamps the tax yield to zero.
    const int science=std::min(10-p.luxuryRate,tradeRates_[2]);
    const std::array<int,3> rates{p.luxuryRate,10-p.luxuryRate-science,science};
    const auto outputs=cityOutputs(true,&rates);
    CivilizationScore result;
    for (size_t i=0;i<cities_.size();++i) {
        const auto& city=cities_[i];
        if (city.owner) continue;
        const auto& out=outputs[i];
        result.citizens=add(result.citizens,add(city.population-out.unhappy,out.happy));
        if (details) {
            const auto workers=uint64_t(out.worked.size());
            details->cities.push_back({city.planningSlot,{out.happy,workers-out.happy-out.unhappy,out.unhappy,city.population-workers},city.specialistRoles});
        }
        for (const auto& id:city.buildings) {
            const auto index=size_t(rules_.building(id));
            if (rules_.buildings[index].category!="wonder") continue;
            ++result.wonders;
            if (details) details->wonders.push_back(index);
        }
    }
    if (details) {
        std::stable_sort(details->cities.begin(),details->cities.end(),[](const ScoreCity& a,const ScoreCity& b){return a.slot<b.slot;});
        std::sort(details->wonders.begin(),details->wonders.end());
    }
    result.pollution=uint64_t(std::count_if(tiles_.begin(),tiles_.end(),[](const Tile& t){return t.pollution;}));
    result.future=futureTechnologies_;
    if (year_>0) result.peaceTurns=peaceTurns_;
    if (const auto flight=projectedLanding();flight && flight->year==year_) {
        result.shipPopulation=flight->population;
        result.shipSuccess=flight->success;
    }
    (void)civilizationRating(result.total(p),difficulty_,p);
    return result;
}
void Game::recordCivilizationScore() {
    if (rules_.civilizationScore.enabled && !continuedAfterLimit_ && !recordedScore_) recordedScore_=calculateScore();
}
uint64_t Game::industrialShields(const City& city,uint64_t raw) const {
    const int industry=cityEffect(city,"shield_bonus_percent");
    const int power=std::min(industry,cityEffect(city,"power_bonus_percent"));
    return add(raw,add(fraction(raw,uint64_t(industry),100),fraction(raw,uint64_t(power),100)));
}
CityOutput Game::cityOutput(EntityId id,bool economy) const {
    if (!id) return {};
    auto outputs=cityOutputs(economy,nullptr,id);
    return outputs.empty() ? CityOutput{} : std::move(outputs.front());
}
CityOutput Game::inspectCityOutput(EntityId id) {
    auto output=cityOutput(id);
    if (campaignTurns_) for (auto& city:cities_) if (city.id==id) {city.lastLocalTrade=output.localTrade;break;}
    return output;
}
void Game::improveCityTile(int x,int y) {
    auto& cell=tiles_[size_t(y)*rules_.width+x];
    if (rules_.improvements.cityRoad) cell.road=true;
    const auto& irrigable=rules_.improvements.cityIrrigation;
    if (std::find(irrigable.begin(),irrigable.end(),cell.terrain)!=irrigable.end()) {
        cell.irrigation=true;cell.mine=false;
    }
}
void Game::cancelWork(Unit& u) {
    u.work=Work::None;u.workRemaining=0;u.workTerrain=-1;u.activity=Activity::Active;u.cityReserve=false;
}
void Game::finishFortification(Unit& unit) {
    unit.activity=Activity::Fortified;
    unit.moves=0;
    const auto* home=cityAt(unit.x,unit.y);
    if (!home || unit.home!=home->id) return;
    const auto foreignNeighbor=[&](const auto& object) {
        return object.owner!=unit.owner && mapDistance(unit.x,unit.y,object.x,object.y)<=1;
    };
    if (std::any_of(units_.begin(),units_.end(),foreignNeighbor) ||
        std::any_of(cities_.begin(),cities_.end(),foreignNeighbor)) return;
    std::vector<Unit*> defenders;
    int stored=0;
    for (auto& other:units_) {
        if (other.home!=home->id || other.x!=unit.x || other.y!=unit.y || other.activity!=Activity::Fortified) continue;
        if (other.cityReserve) ++stored;
        else defenders.push_back(&other);
    }
    std::sort(defenders.begin(),defenders.end(),[](const Unit* a,const Unit* b){return a->rosterSlot<b->rosterSlot;});
    for (size_t i=1;i<defenders.size() && stored<2;++i,++stored) defenders[i]->cityReserve=true;
}
std::string Game::workTechnology(Work kind,int terrain) const {
    if (kind==Work::Railroad) return rules_.improvements.railroadTechnology;
    if (kind==Work::Fortress) return rules_.improvements.fortressTechnology;
    if (kind==Work::Road && std::find(rules_.improvements.bridgeTerrains.begin(),rules_.improvements.bridgeTerrains.end(),terrain)!=rules_.improvements.bridgeTerrains.end()) return rules_.improvements.bridgeTechnology;
    return {};
}
bool Game::obsoleteWork(const Unit& u) const {
    const auto& c=*tile(u.x,u.y);
    return !rules_.terrains[size_t(c.terrain)].land || (u.work!=Work::Pollution && cityAt(u.x,u.y)) ||
        (c.terrain!=u.workTerrain && !canRetargetWork(u)) ||
        (u.work==Work::Road && c.road && !canContinueRoad(u)) || (u.work==Work::Railroad && (!c.road || c.railroad)) ||
        (u.work==Work::Fortress && c.fortress) || (u.work==Work::Irrigation && c.irrigation) ||
        (u.work==Work::Mine && c.mine) || (u.work==Work::Pollution && !c.pollution);
}
bool Game::canRetargetWork(const Unit& u) const {
    const auto& enabled=rules_.improvements.terrainChangeWork;
    return std::find(enabled.begin(),enabled.end(),u.work)!=enabled.end() &&
        workRule(u.work,tile(u.x,u.y)->terrain).turns!=0;
}
bool Game::canContinueRoad(const Unit& u) const {
    const auto hasTechnology=[&](const std::string& id) {
        return id.empty() || knows(id,u.owner);
    };
    return rules_.improvements.roadAutoRailroad && !tile(u.x,u.y)->railroad &&
        hasTechnology(workTechnology(Work::Road,u.workTerrain)) &&
        hasTechnology(workTechnology(Work::Railroad,u.workTerrain));
}
WorkRule Game::workRule(Work kind,int terrain) const {
    if (kind==Work::Pollution) return rules_.improvements.pollutionCleanup;
    if (kind==Work::Railroad) {auto rule=rules_.improvements.railroad;rule.turns=multiply(rule.turns,uint64_t(rules_.terrains[size_t(terrain)].movement));return rule;}
    if (kind==Work::Fortress) {auto rule=rules_.improvements.fortress;rule.turns=add(rule.turns,uint64_t(rules_.terrains[size_t(terrain)].movement));return rule;}
    return rules_.terrains[size_t(terrain)].work[size_t(kind)-1];
}
void Game::workStep(Unit& u,bool recordEvent) {
    auto& cell=tiles_[size_t(u.y)*rules_.width+u.x];
    if (obsoleteWork(u)) {
        // A project completed before this worker's slot does not spend its new turn.
        cancelWork(u);return;
    }
    const auto kind=u.work==Work::Road && cell.road ? Work::Railroad : u.work;
    if (kind!=u.work || cell.terrain!=u.workTerrain) {
        // Native orders re-evaluate the tile at this worker's slot, retaining its counter.
        const auto accrued=workRule(u.work,u.workTerrain).turns-u.workRemaining;
        const auto duration=workRule(kind,cell.terrain).turns;
        u.workRemaining=duration-std::min(duration,accrued);
        u.work=kind;u.workTerrain=cell.terrain;
    }
    const auto& spec=workRule(kind,cell.terrain);
    if (!spec.turns) { cancelWork(u);return; }
    if (kind==Work::Irrigation && spec.result<0 && !irrigationWater(u.x,u.y)) { cancelWork(u);return; }
    u.moves=0;
    const uint64_t speed=kind==Work::Pollution ? 1 : uint64_t(std::max(1,technologyEffect("worker_multiplier",u.owner)));
    u.workRemaining-=std::min(u.workRemaining,multiply(rules_.units[size_t(u.type)].workPerTurn,speed));
    if (u.workRemaining) return;
    if (kind==Work::Pollution) cell.pollution=false;
    else if (kind==Work::Railroad) cell.railroad=true;
    else if (kind==Work::Fortress) cell.fortress=true;
    else if (spec.result>=0) {
        if (rules_.terrains[size_t(cell.terrain)].land!=rules_.terrains[size_t(spec.result)].land) {
            landSectors_.reset();councilRegions_.reset();
        }
        cell.terrain=spec.result;cell.irrigation=false;cell.mine=false;
    }
    else if (kind==Work::Road) cell.road=true;
    else if (kind==Work::Irrigation) { cell.irrigation=true;cell.mine=false; }
    else { cell.mine=true;cell.irrigation=false; }
    if (recordEvent) turnEvents_.push_back({"notice.work_complete",{{"job",workName(kind)},{"unit",std::to_string(u.id)}}});
    cancelWork(u);
}
void Game::advanceWork(bool legacy) {
    std::vector<Unit*> workers;
    for (auto& u:units_) if (u.activity==Activity::Working &&
            (legacy || !rules_.generation.native || !rules_.rivalExpansion.enabled || !rules_.rivalEngineering.enabled ||
             !participant(u.owner) || unitPass(u)!=UnitPass::Settlers))
        workers.push_back(&u);
    std::sort(workers.begin(),workers.end(),[](const Unit* a,const Unit* b) {
        return std::tie(a->owner,a->rosterSlot)<std::tie(b->owner,b->rosterSlot);
    });
    for (auto* worker:workers) workStep(*worker,!worker->owner);
    // Another worker may have completed or converted this cell later in saved order.
    // Pending upgrades/terrain changes retain their old counters until the next slot.
    for (auto& u:units_) if (u.activity==Activity::Working) {
        if (obsoleteWork(u)) {
            cancelWork(u);
        }
    }
}
bool Game::knows(const std::string& id,int owner) const {
    if (!owner) return known_.count(id)!=0;
    const auto found=foreignKnowledge_.find(owner);
    return found!=foreignKnowledge_.end() && found->second.count(id)!=0;
}
bool Game::canResearch(const std::string& id) const {
    const int index=rules_.technology(id);
    if (index<0 || (knows(id) && !rules_.technologies[size_t(index)].repeatable)) return false;
    const auto& required=rules_.technologies[size_t(index)].required;
    return std::all_of(required.begin(),required.end(),[&](const std::string& t){return knows(t);});
}
std::vector<size_t> Game::offeredResearch() const {
    const auto& policy=rules_.research;
    const uint64_t count=researchAdvanceCount();
    std::vector<size_t> result;
    for (size_t slot=0;slot<policy.offerOrder.size();++slot) {
        const int index=policy.offerOrder[slot];
        if (index<0 || !canResearch(rules_.technologies[size_t(index)].id)) continue;
        const bool committed=rules_.technologies[size_t(index)].id==researchTarget_;
        if (!committed && policy.offerPeriod && difficulty_>=policy.offerMinimumDifficulty &&
            result.size()>=policy.protectedChoices && slot%policy.offerPeriod==count%policy.offerPeriod) continue;
        result.push_back(size_t(index));
    }
    return result;
}
std::vector<size_t> Game::researchChoices() const {
    if (!conquestChoice()) return offeredResearch();
    std::vector<size_t> result;
    for (auto it=rules_.research.offerOrder.rbegin();it!=rules_.research.offerOrder.rend();++it)
        if (*it>=0 && canTakeTechnology(rules_.technologies[size_t(*it)].id)) result.push_back(size_t(*it));
    return result;
}
std::vector<int64_t> Game::reportedActiveForces(int owner) const {
    std::vector<int64_t> totals(rules_.units.size());
    for (const auto& unit:units_) if (unit.owner==owner && !(unit.cityReserve && unit.activity==Activity::Fortified))
        ++totals[size_t(unit.type)];
    for (auto it=dosForceAdjustment_.lower_bound({owner,0});it!=dosForceAdjustment_.end() && it->first.first==owner;++it)
        totals[size_t(it->first.second)]+=it->second;
    return totals;
}
uint64_t Game::researchAdvanceCount(int owner) const {
    uint64_t count=owner && eliminated(owner) && rules_.replacementKnowledge.enabled ? rules_.replacementKnowledge.initialCount : rules_.research.initialCount;
    const auto foreign=foreignKnowledge_.find(owner),initial=startingKnowledge_.find(owner);
    const auto* known=owner==0 ? &known_ : foreign==foreignKnowledge_.end() ? nullptr : &foreign->second;
    if (known) for (const auto& t:rules_.technologies)
        if (!t.repeatable && known->count(t.id) && (initial==startingKnowledge_.end() || !initial->second.count(t.id))) count=add(count,1);
    const auto progress=foreignResearch_.find(owner);
    if (const auto entry=dosResearchAdjustment_.find(owner);entry!=dosResearchAdjustment_.end()) {
        if (entry->second<0) count-=std::min(count,uint64_t(-entry->second));
        else count=add(count,unsigned(entry->second));
    }
    return add(count,owner==0 ? futureTechnologies_ : progress==foreignResearch_.end() ? 0 : progress->second.future);
}
uint64_t Game::researchCost(int owner) const {
    if (owner) return rivalResearchCost(rules_.rivalResearch,researchAdvanceCount(owner),difficulty_,researchCatchup_,year_);
    const uint64_t count=researchAdvanceCount();
    const uint64_t base=add(add(rules_.research.perAdvanceCost,uint64_t(difficulty_)*2),uint64_t(researchCatchup_));
    const uint64_t early=count<uint64_t(rules_.research.earlyFloor) ? uint64_t(rules_.research.earlyFloor)-count : 0;
    return multiply(add(multiply(count,std::max(base,early)),1),year_<0 ? 1 : 2);
}
int Game::researchLamp() const {
    const auto factor=uint64_t(rules_.research.perAdvanceCost)+2*uint64_t(difficulty_)+uint64_t(researchCatchup_);
    const auto denominator=add(multiply(multiply(researchAdvanceCount(),factor),year_<0 ? 1 : 2),1);
    // Compare against ceil(n * denominator / 4) without overflowing the numerator.
    for (int n=3;n>0;--n)
        if (research_>=denominator/4*n+(denominator%4*n+3)/4) return n;
    return 0;
}
std::optional<uint64_t> Game::discoveryForecast(uint64_t science) const {
    if (!science) return {};
    const uint64_t years=year_<0 ? 1 : year_<1750 ? 2 : 3;
    return multiply(multiply(researchAdvanceCount(),uint64_t(rules_.research.perAdvanceCost)+2*uint64_t(difficulty_)),years)/science;
}
bool Game::canProduce(EntityId city,const std::string& id) const {
    const auto c=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==city;});
    const auto* p=rules_.product(id);
    if (c==cities_.end() || !p || c->buildings.count(id)) return false;
    const int buildingIndex=rules_.building(id);
    if (!p->obsolete.empty() && (buildingIndex<0 ? knows(p->obsolete,c->owner) :
        rules_.buildings[size_t(buildingIndex)].category!="wonder" && worldKnows(p->obsolete))) return false;
    if (!std::all_of(p->required.begin(),p->required.end(),[&](const std::string& t){return knows(t,c->owner);})) return false;
    auto coast=[&]() {for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {const auto* t=tile(c->x+dx,c->y+dy);if (t && !rules_.terrains[size_t(t->terrain)].land) return true;}return false;};
    const int u=rules_.unit(id),b=rules_.building(id);
    if (u>=0) {
        const auto& spec=rules_.units[size_t(u)];
        if (spec.domain==Domain::Sea && !coast()) return false;
        for (const auto& wonder:spec.requiredWonders) if (!builtWonders_.count(wonder)) return false;
    }
    if (b>=0) {
        const auto& spec=rules_.buildings[size_t(b)];
        const bool rivalSpace=c->owner && participant(c->owner) && campaignCouncil() &&
            !rules_.rivalShipLayout.empty() && spec.category=="spaceship";
        if (!spec.enabled && !rivalSpace) return false;
        if (effect(spec.effects,"capital") && c->id==capital_) return false;
        if (spec.category=="wonder" && builtWonders_.count(id)) return false;
        for (const auto& id:spec.blockingBuildings) if (c->buildings.count(id)) return false;
        if (spec.exclusiveGroup=="power" && cityEffect(*c,"power_bonus_percent")) return false;
        for (const auto& required:spec.requiredBuildings) if (!c->buildings.count(required)) {
            const auto& base=rules_.buildings.at(size_t(rules_.building(required)));
            if (!spec.prereqsRequireKnowledge ||
                std::all_of(base.required.begin(),base.required.end(),[&](const auto& t){return knows(t,c->owner);})) return false;
        }
        for (const auto& required:spec.requiredWonders) if (!builtWonders_.count(required)) return false;
        if (spec.location=="coast" && !coast()) return false;
        if (spec.location=="river_or_mountain") {
            bool water=false;for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {const auto* t=tile(c->x+dx,c->y+dy);if ((dx || dy) && t) {const auto& name=rules_.terrains[size_t(t->terrain)].id;if (name=="river" || name=="mountains") water=true;}}
            if (!water) return false;
        }
        if (spec.category=="spaceship") {
            if (rivalSpace) {
                const auto ship=spacecraft_.find(c->owner);
                return ship==spacecraft_.end() || !ship->second.launched;
            }
            if (c->owner || launched()) return false;
            const uint64_t count=id=="ss_structural" ? spaceship_[0] : id=="ss_component" ? add(spaceship_[1],spaceship_[2]) : add(add(spaceship_[3],spaceship_[4]),spaceship_[5]);
            const auto limit=effect(rules_.policies,id=="ss_structural" ? "ship_structural_limit" : id=="ss_component" ? "ship_component_limit" : "ship_module_limit");
            const int kind=id=="ss_structural" ? 0 : id=="ss_component" ? 1 : 2;
            if (limit && (count>=uint64_t(limit) || unfittedParts_[kind]>=uint64_t(limit)-count)) return false;
        }
    }
    return true;
}
bool Game::needsProductionChoice(EntityId city) const {
    const auto c=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==city;});
    if (c==cities_.end() || c->owner) return false;
    const int building=rules_.building(c->production);
    if (building<0) return false;
    // Native CHANGE flashes while the selected improvement is already present
    // or its wonder has been built. The completed order remains in the city.
    return c->buildings.count(c->production) ||
        (rules_.buildings[size_t(building)].category=="wonder" && builtWonders_.count(c->production)) ||
        (rules_.buildings[size_t(building)].category=="spaceship" && !canProduce(city,c->production));
}
std::vector<std::string> Game::productionChoices(EntityId city) const {
    std::vector<std::string> result;
    for (const auto& u:rules_.units) if (canProduce(city,u.id)) result.push_back(u.id);
    for (const auto& b:rules_.buildings) if (canProduce(city,b.id)) result.push_back(b.id);
    return result;
}
void Game::advanceResearch() {
    const auto humanCity=std::find_if(cities_.begin(),cities_.end(),[](const City& c){return c.owner==0;});
    if (!campaignTurns_ && !researchTarget_.empty() && research_>=researchCost()) discover(researchTarget_,0,Independent,true);
    bool progress=true;
    while (progress) {
        progress=false;
        for (const auto& t:rules_.technologies) if (!t.repeatable && canResearch(t.id) && humanCity!=cities_.end()) {
            const int needed=cityEffect(*humanCity,"shared_advances");if (!needed) continue;
            int count=0;for (const auto& p:foreignKnowledge_) if (p.second.count(t.id)) ++count;
            if (count>=needed) {discover(t.id,0,GreatLibrary);progress=true;}
        }
    }
    refreshProduction();
}
uint64_t Game::cityFoodBox(const City& c) const {
    const auto base=add(rules_.economy.foodBoxBase,multiply(c.population,rules_.economy.foodBoxPerCitizen));
    if(!c.owner || !rules_.cityGrowth.enabled)return base;
    return rivalCityCost(base, rules_.cityGrowth.rivalFoodBoxPercent[size_t(difficulty_)]);
}
uint64_t Game::rivalCityCost(uint64_t base, int percent) const {
    const auto& policy = rules_.powerStandings;
    const int humanRank = powerRanking();
    if (policy.enabled && rules_.generation.native && year_ >= policy.fromYear &&
        difficulty_ >= policy.minimumDifficulty && humanRank > 0 &&
        size_t(humanRank) == rules_.competition.slots.size()) {
        percent = std::max(0, percent - policy.costReduction);
    }
    return std::max<uint64_t>(1,fraction(base,uint64_t(percent),100));
}
bool Game::festivalGrowth(const City& c,uint64_t food,uint64_t consumption) const {
    return rules_.economy.celebrationGrowth.count(government(c.owner)) && food>consumption &&
        (c.population<uint64_t(effect(rules_.policies,"growth_limit")) || cityEffect(c,"growth_limit_removed")) &&
        c.population<UINT64_MAX && Limits::allows(limits_.population,c.population+1);
}
void Game::assignGrowthWorker(City& city) {
    const auto available=cityOutputs(false,nullptr,city.id,true).front().available;
    const auto next=std::find_if(available.begin(),available.end(),[&](const auto& tile){
        return std::find(city.workers.begin(),city.workers.end(),tile)==city.workers.end();
    });
    if (next!=available.end()) city.workers.push_back(*next);
}
bool Game::resolveCityFood(City& c) {
    auto event=[&](const char* key,const City& c,const std::string& item={}) {
        if (!c.owner) turnEvents_.push_back({key,{{"city",c.name},{"population",std::to_string(c.population)},{"item",item}},std::make_pair(c.x,c.y)});
    };
    // The original checks last turn's signed food store before computing new yields.
    if (c.foodDeficit) {
        const Unit* settler=nullptr;
        for (const auto& u:units_) if (u.owner==c.owner && u.home==c.id && rules_.units[size_t(u.type)].foundCity &&
                (!settler || u.rosterSlot<settler->rosterSlot)) settler=&u;
        if (settler) {
            event("notice.city_settler_starvation",c,rules_.units[size_t(settler->type)].id);
            removeUnits({settler->id});
        } else if (c.population>1) {
            --c.population;event("notice.city_starvation",c);normalizeWorkers();
        } else {
            event("notice.city_starved",c);
            const int owner=c.owner;destroyCity(c.id);checkRivalLoss(owner,-1);
            return false;
        }
        c.food=c.foodDeficit=0;
    }
    if (c.food<cityFoodBox(c)) return true;
    if (c.population==UINT64_MAX || !Limits::allows(limits_.population,c.population+1)) {
        c.food=cityFoodBox(c);return true;
    }
    int retained=0;
    for (const auto& id:c.buildings) retained=std::max(retained,rules_.buildings[size_t(rules_.building(id))].foodRetention);
    // Granaries retain half the next human-sized box, including when growth is capped.
    const auto nextBox=add(rules_.economy.foodBoxBase,multiply(c.population+1,rules_.economy.foodBoxPerCitizen));
    c.food=fraction(nextBox,uint64_t(retained),100);
    if (!cityEffect(c,"growth_limit_removed") && c.population>=uint64_t(effect(rules_.policies,"growth_limit"))) {
        event("notice.city_aqueduct",c);return true;
    }
    ++c.population;event("notice.city_growth",c);
    if (c.manualWorkers) assignGrowthWorker(c);
    return true;
}
uint64_t Game::freeUnitSlot(int owner,const Unit* releasing) const {
    // Even a sparse imported roster has a free slot at or below the live count.
    std::vector<bool> used(units_.size()+1);
    for (const auto& u:units_) if (u.owner==owner && &u!=releasing && u.rosterSlot<used.size())
        used[size_t(u.rosterSlot)]=true;
    return uint64_t(std::find(used.begin(),used.end(),false)-used.begin());
}
void Game::addUnit(Unit unit) {
    unit.rosterSlot=freeUnitSlot(unit.owner);
    enterStack(unit,unit.x,unit.y);
    units_.push_back(std::move(unit));
}
void Game::createProducedUnit(const City& c,int type) {
    if (nextId_==UINT64_MAX) throw std::runtime_error("Entity id overflow during city production");
    const auto& spec=rules_.units.at(size_t(type));
    Unit u;u.id=nextId_;u.type=type;u.x=c.x;u.y=c.y;u.home=c.id;u.owner=c.owner;
    u.veteran=cityEffect(c,"veterans")!=0;u.fuel=spec.fuel;u.moves=unitMovement(u);
    addUnit(std::move(u));++nextId_;
    if (producedTypes_.insert(spec.id).second)
        history_.events.push_back(historicalEvent(HistoryKind::FirstUnit,c.owner,spec.id));
}
bool Game::advanceRivalProduction(City& c) {
    if (!rules_.rivalProduction.enabled) return false;
    const bool palaceOrder=c.inheritedProduction && c.production=="palace" && !c.buildings.count("palace");
    if (!palaceOrder && !canProduce(c.id,c.production)) chooseCityProduction(c);
    const int building=rules_.building(c.production);
    if (building>=0 && rules_.buildings[size_t(building)].category=="spaceship" && canProduce(c.id,c.production)) {
        const auto cost=rivalCityCost(rules_.buildings[size_t(building)].cost,rules_.rivalProduction.costPercent[size_t(difficulty_)]);
        if (c.shields>=cost) buildRivalShip(c,cost,c.production=="ss_structural" ? 0 : c.production=="ss_component" ? 1 : 2);
        return false;
    }
    if (building>=0 && (rules_.buildings[size_t(building)].category=="building" || rules_.buildings[size_t(building)].category=="wonder") &&
        (palaceOrder || canProduce(c.id,c.production))) {
        const auto& spec=rules_.buildings[size_t(building)];
        const auto cost=rivalCityCost(spec.cost,rules_.rivalProduction.costPercent[size_t(difficulty_)]);
        if (c.shields>=cost) {completeBuilding(c,spec);c.shields=0;c.inheritedProduction=false;chooseCityProduction(c);}
        return false;
    }
    const int type=rules_.unit(c.production);
    if (type<0 || !canProduce(c.id,c.production)) return false;
    const auto& spec=rules_.units[size_t(type)];
    const bool founder=rules_.rivalSelection.enabled && spec.foundCity && spec.ability=="settler";
    const bool civilian=campaignCouncil() && (spec.ability=="caravan" || spec.ability=="diplomat");
    const bool missile=campaignCouncil() && spec.ability=="nuclear";
    if (!founder && !civilian && !missile && (spec.ability!="none" || spec.foundCity || spec.populationCost)) return false;
    const auto cost=rivalCityCost(spec.cost,rules_.rivalProduction.costPercent[size_t(difficulty_)]);
    if (c.shields<cost || !Limits::allows(limits_.units,uint64_t(units_.size())+1)) return false;
    if (civilian) {
        if (produceRivalCivilian(c,type)) c.shields-=cost;
        c.inheritedProduction=false;chooseCityProduction(c);return false;
    }
    bool abandon=false,spareLastCitizen=false;
    if (founder && c.population<=spec.populationCost) {
        // Native size-one settlers wait on Chieftain. At higher difficulty the
        // last city keeps its citizen; another city can be converted to a settler.
        if (c.population!=1 || spec.populationCost!=1 || difficulty_<rules_.rivalSelection.lastCitizenDifficulty) return false;
        spareLastCitizen=std::count_if(cities_.begin(),cities_.end(),[&](const City& other){return other.owner==c.owner;})==1;
        abandon=!spareLastCitizen;
    }
    createProducedUnit(c,type);
    c.shields-=cost;c.inheritedProduction=false;
    if (abandon) {units_.back().home=0;units_.back().veteran=false;return true;}
    if (founder && !spareLastCitizen) {c.population-=spec.populationCost;normalizeWorkers();}
    chooseCityProduction(c);
    return false;
}
void Game::advanceCities(int owner) {
    std::vector<std::pair<uint64_t,EntityId>> order;
    for (const auto& city:cities_) if (city.owner==owner) order.emplace_back(city.planningSlot,city.id);
    if (order.empty()) {
        if (campaignTurns_) populationCensus_[owner]=0;
        if (owner) advanceRivalBudget(owner,false,false);
        capDosTurnTreasury(owner);
        return;
    }
    std::sort(order.begin(),order.end());
    bool disorder=false,balanced=false;
    GovernmentSurvey survey;
    auto observeMood=[&](const City& city,const CityOutput& out) {
        survey.support+=out.governmentSurvey.support;
        survey.trade+=out.governmentSurvey.trade;
        disorder=disorder || out.disorder;
        balanced=balanced || (city.population>uint64_t(rules_.financePolicy.balancedCitySize) && out.happy==out.unhappy);
    };
    auto updateCelebration=[&](City& city,const CityOutput& out) {
        const bool wasCelebrating=city.celebrating;
        const auto& regime=government(city.owner);
        // Disorder preserves the celebration flag until order is restored.
        if (campaignTurns_ && out.unhappy>out.happy) return;
        city.celebrating=rules_.celebration.qualifies(regime,city.population,out.happy,out.unhappy);
        if (!campaignTurns_) return;
        if (city.celebrating!=wasCelebrating && !city.owner)
            turnEvents_.push_back({city.celebrating ? "notice.city_festival" : "notice.city_festival_ended",{{"city",city.name}},std::make_pair(city.x,city.y)});
        if (wasCelebrating && city.celebrating && festivalGrowth(city,out.food,out.consumption)) ++city.population;
    };
    const auto firstSlot=!owner ? scienceResumeSlot_.value_or(0) : 0;
    std::vector<EntityId> grown;
    if (!owner) {scienceResumeSlot_.reset();grown.swap(growingDuringResearch_);}
    auto event = [&](const char* key,const City& city,const std::string& item = {}) {
        turnEvents_.push_back({key,{{"city",city.name},{"population",std::to_string(city.population)},{"item",item}},std::make_pair(city.x,city.y)});
    };
    auto resolveSupport=[&](City& c) {
        auto out=cityOutput(c.id);
        while (out.support>out.grossShields) {
            const Unit* furthest=nullptr;int far=-1;
            for (const auto& u:units_) if (u.owner==owner && u.home==c.id && rules_.units[size_t(u.type)].militarySupport) {
                const int distance=mapDistance(c.x,c.y,u.x,u.y);
                if (distance>far || (distance==far && u.rosterSlot<furthest->rosterSlot)) {furthest=&u;far=distance;}
            }
            if (!furthest) break;
            if (!owner) {
                event("notice.unsupported_unit",c,rules_.units[size_t(furthest->type)].id);
                turnEvents_.back().arguments.emplace_back("unit",std::to_string(furthest->id));
            }
            removeUnits({furthest->id});out=cityOutput(c.id);
        }
        return out;
    };
    for (const auto& entry:order) {
        if (gameOver()) break;
        if (entry.first<firstSlot) continue;
        if (!owner && campaignTurns_ && researchTarget_.empty() && (research_ || researchDecision_)) {
            research_=0;pauseForResearch(entry.first,std::move(grown));return;
        }
        const auto it=std::find_if(cities_.begin(),cities_.end(),[&](const City& city){return city.id==entry.second;});
        if (it==cities_.end() || it->owner!=owner) continue;
        auto& c=*it;
        const auto openingPopulation=c.population;
        const auto specialists=c.manualWorkers && c.population>c.workers.size() ? c.population-c.workers.size() : 0;
        if (rules_.cityGrowth.enabled && !resolveCityFood(c)) continue;
        if (campaignTurns_ && owner && !rules_.economy.workerScan.empty()) arrangeRivalWorkers(*this,c,specialists);
        auto out=cityOutput(c.id);
        if (campaignTurns_ && !rules_.economy.workerScan.empty() && !c.manualWorkers) c.workers=out.worked;
        if (owner && !rules_.cityGrowth.enabled) {observeMood(c,out);continue;}
        const uint64_t oldPopulation=c.population;
        if (rules_.cityGrowth.enabled) {
            if (out.food>=out.consumption) c.food=add(c.food,out.food-out.consumption);
            else {
                const auto deficit=out.consumption-out.food;
                if (deficit<=c.food) c.food-=deficit;
                else {c.foodDeficit=deficit-c.food;c.food=0;}
            }
            if (c.population==UINT64_MAX || !Limits::allows(limits_.population,c.population+1)) c.food=std::min(c.food,out.foodBox);
        } else if (out.food >= out.consumption) {
            c.food=add(c.food,out.food-out.consumption);
            const bool aqueduct=cityEffect(c,"growth_limit_removed") || c.population<uint64_t(effect(rules_.policies,"growth_limit"));
            if (c.food>=out.foodBox && aqueduct && !out.disorder && c.population<UINT64_MAX && Limits::allows(limits_.population,c.population+1)) {
                int retained=0;for (const auto& id:c.buildings) retained=std::max(retained,rules_.buildings[size_t(rules_.building(id))].foodRetention);
                ++c.population; c.food=fraction(out.foodBox,uint64_t(retained),100); event("notice.city_growth",c);
            } else if (c.food>=out.foodBox) c.food=out.foodBox;
        } else {
            const auto deficit = out.consumption-out.food;
            if (deficit<=c.food) c.food-=deficit;
            else { c.food=0; if (c.population>1) { --c.population; event("notice.city_starvation",c); } }
        }
        const bool wasDisorder=c.disorderTurns!=0;
        // Production precedes the mood check in the original city turn.
        const bool productionBlocked=campaignTurns_ ? wasDisorder : out.disorder;
        if (c.owner) {
            if (!productionBlocked) c.shields=add(c.shields,out.shields);
            if (advanceRivalProduction(c)) {destroyCity(c.id);checkRivalLoss(owner,-1);}
            else {
                if (campaignTurns_ && wasDisorder) fundRivalDisorderProduction(c);
                const auto finalOutput=campaignTurns_ ? resolveSupport(c) : cityOutput(c.id);
                const bool disorder=campaignTurns_ ? finalOutput.disorder : out.disorder;
                if (campaignTurns_ && wasDisorder && disorder && government(owner)=="democracy" && !rules_.campaignDifficulty.wonderDraws.empty())
                    setRivalGovernment(owner,rules_.governmentTransition.anarchy);
                c.disorderTurns=disorder ? add(c.disorderTurns,1) : 0;
                if (campaignTurns_ && wasDisorder!=disorder) chooseCityProduction(c);
                if (campaignTurns_) c.lastLocalTrade=finalOutput.localTrade;
                observeMood(c,finalOutput);payCityFinances(c,finalOutput);updateCelebration(c,finalOutput);
            }
            continue;
        }
        bool cityReview=c.population<openingPopulation || (out.disorder && !c.disorderTurns);
        if (out.disorder) {
            if (!c.disorderTurns) event("notice.city_disorder",c);
            else if (campaignTurns_) {
                if (government_=="democracy" && rules_.governmentTransition.enabled) {
                    government_=rules_.governmentTransition.anarchy;
                    revolutionActive_=overthrowDelay_=true;governmentChoice_=false;
                    clearGovernmentGrudges(0);
                    history_.events.push_back(historicalEvent(HistoryKind::Government,0,government_));
                    event("notice.city_government_falls",c);
                } else event("notice.city_disorder_continues",c);
            }
            c.disorderTurns=add(c.disorderTurns,1);
        }
        else {
            if (campaignTurns_ && c.disorderTurns) event("notice.city_order_restored",c);
            c.disorderTurns=0;
        }
        c.inheritedProduction=false;
        if (!needsProductionChoice(c.id) && !canProduce(c.id,c.production)) {
            const auto choices=productionChoices(c.id);
            if (choices.empty()) throw std::runtime_error("No production remains available");
            c.production=canProduce(c.id,rules_.economy.defaultProduction) ? rules_.economy.defaultProduction : choices.front();
        }
        const auto* product=rules_.product(c.production);
        // Disorder stops new shields, but a funded order still completes.
        if (!productionBlocked) c.shields=add(c.shields,out.shields);
        const int building=rules_.building(c.production);
        // A completed order keeps accumulating shields without building twice.
        const bool ready=!needsProductionChoice(c.id) && c.shields>=product->cost;
        if (ready && building>=0) {
            completeBuilding(c,rules_.buildings[size_t(building)]);c.shields=0;
            cityReview=true;
        } else if (ready) {
            const auto& unitRule=rules_.units.at(size_t(rules_.unit(c.production)));
            const bool sizeOneSettler=rules_.generation.native && unitRule.foundCity && c.population==1 &&
                unitRule.populationCost==1 && difficulty_>=rules_.rivalSelection.lastCitizenDifficulty;
            if (!sizeOneSettler && c.population <= unitRule.populationCost) { c.shields=unitRule.cost; event("notice.production_population",c); }
            else if (!Limits::allows(limits_.units,uint64_t(units_.size())+1)) { c.shields=unitRule.cost; event("notice.production_unit_limit",c); }
            else {
                const int type=rules_.unit(c.production);
                createProducedUnit(c,type);
                c.shields=0;event("notice.unit_built",c,c.production);
                if (unitRule.foundCity || unitRule.ability=="diplomat" || unitRule.ability=="caravan") cityReview=true;
                if (sizeOneSettler) {
                    if (std::count_if(cities_.begin(),cities_.end(),[](const auto& own){return !own.owner;})>1) {
                        units_.back().home=0;units_.back().veteran=false;
                        destroyCity(c.id);continue;
                    }
                } else c.population-=unitRule.populationCost;
            }
        }
        if (c.autoProduction && (!c.shields || needsProductionChoice(c.id)) && chooseCityProduction(c)) cityReview=false;
        // Native income and upkeep see buildings completed in this city phase.
        if (c.population<oldPopulation) normalizeWorkers();
        const auto finalOutput=campaignTurns_ ? resolveSupport(c) : cityOutput(c.id);
        if (campaignTurns_) c.lastLocalTrade=finalOutput.localTrade;
        std::optional<std::string> advice;
        if (!effect(rules_.governments[size_t(rules_.government(government_))].effects,"no_economy")) {
            auto science=add(finalOutput.science,fraction(finalOutput.science,uint64_t(cityEffect(c,"research_bonus_percent")),100));
            if (!difficulty_ && discoveryOrigins_.count(researchTarget_)) science=add(science,finalOutput.science);
            research_=add(research_,science);
            if (!Limits::allows(limits_.research,research_)) throw ResearchLimitError{};
            // A city report banks this city's science. DOS tests the threshold at the next ordinary city.
            if (campaignTurns_ && !cityReview && !researchTarget_.empty() && research_>=researchCost()) {
                advice=rollScienceAdvice(rules_.technology(researchTarget_));
                discover(researchTarget_,0,Independent,true);
            }
        }
        if (campaignTurns_) advanceCityEnvironment(c,finalOutput);
        payCityFinances(c,finalOutput);updateCelebration(c,finalOutput);
        if (c.manualWorkers && c.population>oldPopulation) grown.push_back(c.id);
        if (campaignTurns_ && researchTarget_.empty() && (researchDecision_ || (!cityReview && research_>=researchCost()))) {
            research_=0;pauseForResearch(entry.first+1,std::move(grown),std::move(advice));return;
        }
    }
    normalizeWorkers();
    for (auto& c:cities_) if (std::find(grown.begin(),grown.end(),c.id)!=grown.end()) {
        assignGrowthWorker(c);
    }
    if (campaignTurns_ && !eliminated(owner)) {
        uint64_t total=0;for (const auto& town:cities_) if (town.owner==owner) total=add(total,town.population);
        populationCensus_[owner]=total;
    }
    if (owner && !gameOver() && !eliminated(owner)) {
        advanceRivalBudget(owner,disorder,balanced);
        capDosTurnTreasury(owner);
        if (campaignTurns_) reviewRivalGovernment(owner,survey);
    } else capDosTurnTreasury(owner);
}
std::string Game::customIdentity(uint32_t seed,WorldSettings world,int count) const {
    auto configured=rules_;worldDimensions(configured,world,limits_);
    return customTribeIdentity(configured,seed,world,count);
}
void Game::newGame(uint32_t seed,const std::string& civilization,int difficulty,const std::string& leader,
                  std::optional<WorldSettings> world,int competition,const std::string& tribeName,bool fromMenu) {
    const auto civ=civilization.empty() ? rules_.defaultCivilization : civilization;
    if (rules_.civilization(civ)<0) throw std::runtime_error("Unknown starting civilization");
    const int level=difficulty==-1 ? rules_.research.difficulty : difficulty;
    const auto name=leader.empty() ? rules_.civilizations[size_t(rules_.civilization(civ))].leader : leader;
    if (level<0 || level>4) throw std::runtime_error("Invalid starting difficulty");
    if (!validLeaderName(name,limits_)) throw std::runtime_error("Invalid starting leader name");
    if (!tribeName.empty() && !validTribeName(tribeName)) throw std::runtime_error("Invalid starting tribe name");
    auto settings=world.value_or(rules_.generation.defaults);
    if (!settings.valid()) throw std::runtime_error("Invalid starting world settings");
    auto configured=rules_;worldDimensions(configured,settings,limits_);
    const int count=competition==-1 ? (configured.generation.native ? configured.competition.defaultCount : 1) : competition;
    if (count<1 || (!configured.generation.native && count!=1))
        throw std::runtime_error("Invalid starting competition");
    if (!configured.generation.native && (configured.width!=rules_.source["world"]["width"].asInt() ||
        configured.height!=rules_.source["world"]["height"].asInt()))
        throw std::runtime_error("Development generator requires its configured dimensions");
    if (!Limits::allows(limits_.units, 1))
        throw std::runtime_error("Starting world exceeds limits.json");
    if (size_t(configured.width) > tiles_.max_size() / size_t(configured.height)) throw std::runtime_error("Map allocation size overflow");
    // Generate before replacing the current session, including potentially failing allocations.
    std::optional<GeneratedWorld> generated;
    if (configured.generation.native) generated=prepareCivilizations(configured,seed,generateWorld(configured,seed,settings),civ,count,fromMenu,!tribeName.empty());
    const auto bonuses=generated ? evaluateStartingBonuses(configured,*generated) : StartingBonuses{};
    uint64_t startingUnits=generated ? generated->civilizations.size() : 1;
    for (const auto& package:bonuses.packages) startingUnits=add(startingUnits,uint64_t(package.settlers-1));
    if (!Limits::allows(limits_.units,startingUnits))
        throw std::runtime_error("Starting civilizations exceed limits.json");
    const auto initialFinance=startingFinances(configured,level,true,civ);
    if (!Limits::allows(limits_.money,initialFinance.money) ||
        (generated && generated->civilizations.size()>1 && configured.financePolicy.initialEnabled && !Limits::allows(limits_.money,configured.financePolicy.rivalMoney)))
        throw std::runtime_error("Starting treasury exceeds limits.json");
    rules_=std::move(configured);worldSettings_=settings;
    campaignTurns_=fromMenu && rules_.generation.native;
    nextHistorianTurn_=generated ? generated->firstHistorianTurn : 0;
    scienceResumeSlot_.reset();growingDuringResearch_.clear();scienceRecommendation_.clear();
    seed_ = seed; turn_ = research_ = 0;researchDecision_=false;money_=initialFinance.money;nextId_ = 1; units_.clear(); cities_.clear();allocatedNameSlots_.clear(); noticeArguments_.clear(); turnEvents_.clear();
    known_={rules_.research.starting.begin(),rules_.research.starting.end()};researchTarget_.clear();tradeRates_=initialFinance.rates;
    civilization_=civ;difficulty_=level;leader_=name;tribeName_=tribeName;
    competition_=count;participants_=generated && !rules_.competition.slots.empty() ?
        generated->civilizations : std::vector<StartingCivilization>{};
    government_=rules_.defaultGovernment;revolutionActive_=governmentChoice_=overthrowDelay_=false;futureTechnologies_=freeAdvances_=0;
    capital_=0;mapMeridian_.reset();spaceship_={};unfittedParts_={};spacecraft_.clear();spaceshipLanding_.reset();spaceArrival_.reset();
    climatePressure_=0;warmingEvents_=0;
    huts_.clear();reducedHutSites_.clear();pendingTribe_=0;
    rivalMissionRequests_.clear();
    settlementSites_.clear();
    dosRegionPlans_.reset();dosTroopCensus_.reset();dosMilitaryPower_.reset();
    dosRivalTreaties_.clear();
    landSectors_.reset();councilRegions_.reset();landRouteField_={};
    foreignTreasuries_.clear();foreignEconomies_.clear();foreignResearch_.clear();dosResearchAdjustment_.clear();dosForceAdjustment_.clear();dosTribeFlags_.reset();conquestOwner_=-1;
    barbarianSlotActive_=true;
    if (rules_.financePolicy.initialEnabled) for (const auto& player:participants_) if (player.owner) {
        const auto finance=startingFinances(rules_,level,false,player.civilization);
        foreignTreasuries_[player.owner]=finance.money;
        foreignEconomies_[player.owner]={rules_.defaultGovernment,finance.rates};
    }
    builtWonders_.clear();foreignKnowledge_.clear();rivalExploration_.clear();startingKnowledge_.clear();embassies_.clear();peaceTreaties_.clear();pairContacts_.clear();hostilities_.clear();nuclearWarnings_.clear();surpriseAttacks_.clear();worldActions_.clear();contacts_.clear();audience_={};sightProbe_=0;pendingTurn_={};
    outcome_=GameOutcome::Ongoing;yearLimitTurn_.reset();continuedAfterLimit_=deadlinePending_=deadlineResumeOwners_=false;
    peaceTurns_=0;recordedScore_.reset();
    populationCensus_.clear();combatLosses_.clear();
    fameId_=newFameId();roundTreasury_=money_;palaceAwards_=0;palaceHeights_=initialPalace_;palaceStyles_={};history_={};producedTypes_.clear();
    powerRankings_.assign(rules_.competition.slots.size(),0);
    powerHistory_.clear();
    eliminations_.clear();replacements_.clear();civilWars_.clear();replacementSites_=generated ? generated->sites : WorldSites{};
    pendingElimination_={};discoveryOrigins_.clear();technologySources_.clear();
    leaderTraits_.clear();
    randomCounter_=generated ? (rules_.startingBonuses.enabled ? bonuses.randomState : generated->randomState) : seed;
    year_=rules_.startingYear;researchCatchup_=0;
    const auto& starting=rules_.civilizations[size_t(rules_.civilization(civ))].starting;
    known_.insert(starting.begin(),starting.end());
    for (const auto& player:participants_) if (player.owner) {
        auto& known=foreignKnowledge_[player.owner];
        known.insert(rules_.research.starting.begin(),rules_.research.starting.end());
        const auto& initial=rules_.civilizations[size_t(rules_.civilization(player.civilization))].starting;
        known.insert(initial.begin(),initial.end());
    }
    for (const auto& package:bonuses.packages) {
        auto& known=package.owner ? foreignKnowledge_[package.owner] : known_;
        known.insert(package.technologies.begin(),package.technologies.end());
        // Native turn-zero grants set knowledge without incrementing discovery count.
        for (const auto& id:package.technologies) if (!rules_.technologies[size_t(rules_.technology(id))].repeatable)
            startingKnowledge_[package.owner].insert(id);
    }
    scrp::Rng bonusRng(seed);
    for (uint64_t n=0;n<rules_.research.bonusTechnologies;++n) {
        std::vector<std::string> choices;for (const auto& t:rules_.technologies) if (canResearch(t.id)) choices.push_back(t.id);
        if (choices.empty()) break;
        known_.insert(choices[size_t(bonusRng.rangeInt(0,int(choices.size())-1))]);
    }
    tiles_.assign(size_t(rules_.width) * rules_.height, {});
    if (generated) {
        for (size_t i=0;i<tiles_.size();++i) {
            tiles_[i].terrain=generated->terrain[i];
            tiles_[i].alternateRiver=i<generated->alternateRivers.size() && generated->alternateRivers[i];
        }
    } else {
    scrp::Rng rng(seed);
    const auto& generator = rules_.source["generator"];
    int total = 0; for (const auto& field : generator["land_weights"].object) total += field.second.asInt();
    for (int y = 0; y < rules_.height; ++y) for (int x = 0; x < rules_.width; ++x) {
        int terrain = rules_.terrain("ocean");
        for (const auto& continent : generator["continents"].array) {
            double dx = std::abs(x - continent["x"].asInt());
            if (rules_.wrapX) dx = std::min(dx, rules_.width - dx);
            dx /= continent["radius_x"].asInt();
            const double dy = double(y - continent["y"].asInt()) / continent["radius_y"].asInt();
            if (dx * dx + dy * dy < 1 + rng.range(-.18f, .18f)) {
                int pick = rng.rangeInt(1, total);
                for (const auto& field : generator["land_weights"].object) {
                    pick -= field.second.asInt(); if (pick <= 0) { terrain = rules_.terrain(field.first); break; }
                }
                break;
            }
        }
        if (y == 0 || y == rules_.height - 1) terrain = rules_.terrain("arctic");
        tiles_[size_t(y) * rules_.width + x].terrain = terrain;
    }
    }
    // A safe starting area is a development-generator policy, not a DOS algorithm.
    if (!generated) for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
        const int x = wrap(rules_.startX + dx), y = rules_.startY + dy;
        if (tile(x, y)) tiles_[size_t(y) * rules_.width + x].terrain = rules_.terrain("grassland");
    }
    const int type = rules_.unit(rules_.source["start_unit"].asString());
    addUnit({nextId_++, type, generated ? generated->startX : rules_.startX,
        generated ? generated->startY : rules_.startY, rules_.units[type].movement});
    for (const auto& player:participants_) if (player.owner) {
        Unit unit{nextId_++,type,player.x,player.y,rules_.units[type].movement};
        unit.owner=player.owner;addUnit(std::move(unit));
    }
    for (const auto& package:bonuses.packages) for (int n=1;n<package.settlers;++n) {
        const auto player=std::find_if(generated->civilizations.begin(),generated->civilizations.end(),
            [&](const auto& p){return p.owner==package.owner;});
        Unit unit{nextId_++,type,player->x,player->y,rules_.units[type].movement};
        unit.owner=package.owner;addUnit(std::move(unit));
    }
    updateVision();
    if (generated && rules_.huts.enabled) for (int y=2;y<rules_.height-2;++y) for (int x=0;x<rules_.width;++x)
        if (worldHut(seed_,x,y,rules_.height) && rules_.terrains[size_t(tile(x,y)->terrain)].land)
            huts_.insert(size_t(y)*rules_.width+x);
    scanCoast(0,false);
    openingBorder_=campaignTurns_ ? random(2) : 0;
    if (const auto* human=participant(0); human && human->slot>1) continueTurn(RoundPart::BeforeInput);
}
bool Game::exploredBy(int owner,int x,int y) const {
    const auto* t=tile(x,y);
    if (!t || !owner) return t && t->explored;
    const auto found=rivalExploration_.find(owner);
    return found!=rivalExploration_.end() && found->second.count(size_t(y)*rules_.width+wrap(x));
}
void Game::updateVision() {
    for (auto& t:tiles_) {
        if (t.visible) t.lastSeenImprovements=t.improvementFlags();
        t.visible=false;
    }
    for (const auto& u:units_) revealUnitVision(u);
    for (const auto& c:cities_) {
        tiles_[size_t(c.y)*rules_.width+c.x].landClaim=c.owner;
        if (campaignTurns_ && rules_.coastalSight.enabled) {
            revealCell(c.owner,c.x,c.y);
            for (const auto& [dx,dy]:rules_.economy.radius) {
                const int x=wrap(int64_t(c.x)+dx),y=c.y+dy;
                if (exploredBy(c.owner,x,y)) revealCell(c.owner,x,y);
            }
        } else revealVision(c.owner,c.x,c.y,rules_.citySight);
    }
}
void Game::revealCell(int owner,int x,int y) {
    if (owner==barbarianOwner() || !tile(x,y)) return;
    const auto cell=size_t(y)*rules_.width+x;
    if (owner) rivalExploration_[owner].insert(cell);
    else {
        auto& t=tiles_[cell];t.explored=t.visible=true;t.lastSeenImprovements=t.improvementFlags();
    }
}
void Game::revealUnitVision(const Unit& u) {
    const auto& spec=rules_.units[size_t(u.type)];
    if (campaignTurns_ && rules_.coastalSight.enabled)
        revealVision(u.owner,u.x,u.y,spec.extendedLookout ? 2 : 1,spec.domain==Domain::Sea);
    else revealVision(u.owner,u.x,u.y,spec.sight);
}
void Game::revealVision(int owner,int cx,int cy,int radius,bool waterOuter) {
    if (owner==barbarianOwner()) return;
    const int minY = int(std::max<int64_t>(0, int64_t(cy) - radius)), maxY = int(std::min<int64_t>(rules_.height - 1, int64_t(cy) + radius));
    int64_t minX = int64_t(cx) - radius, maxX = int64_t(cx) + radius;
    if (rules_.wrapX && int64_t(radius) * 2 + 1 >= rules_.width) { minX = 0; maxX = rules_.width - 1; }
    if (!rules_.wrapX) { minX = std::max<int64_t>(0, minX); maxX = std::min<int64_t>(rules_.width - 1, maxX); }
    for (int y = minY; y <= maxY; ++y) for (int64_t wx = minX; wx <= maxX; ++wx) {
        const int x = wrap(wx);const size_t cell=size_t(y)*rules_.width+x;
        if (waterOuter && rules_.terrains[size_t(tiles_[cell].terrain)].land && civilWarDistance(rules_,cx,cy,x,y)>1) continue;
        revealCell(owner,x,y);
    }
}
void Game::finishRivalUnit() {
    ++pendingTurn_.cursor;pendingTurn_.started=false;pendingTurn_.threat=false;pendingTurn_.visited.clear();
}
void Game::advanceCalendar() {
    int step=1;for (const auto& period:rules_.calendar) if (year_<period.first) {step=period.second;break;}
    if (std::any_of(spacecraft_.begin(),spacecraft_.end(),[](const auto& entry){return entry.second.launched;}) && year_>=1750 && year_<1850) step=1;
    if (year_>INT64_MAX-step) {
        if (outcome_==GameOutcome::Conquest) {year_=INT64_MAX;return;}
        throw std::runtime_error("Calendar overflow");
    }
    year_+=step;
    if (!year_) {
        year_=1;research_=multiply(research_,2);
        for (auto& nation:foreignResearch_) nation.second.progress=multiply(nation.second.progress,2);
        if (!Limits::allows(limits_.research,research_)) throw ResearchLimitError();
        for (const auto& nation:foreignResearch_)
            if (!Limits::allows(limits_.research,nation.second.progress)) throw ResearchLimitError();
    }
    if (year_==21) year_=20;
}
Game::UnitPass Game::unitPass(const Unit& u) const {
    const auto& spec=rules_.units[size_t(u.type)];
    if (!u.owner) return UnitPass::None;
    if (u.transport) {
        const auto* ship=unit(u.transport);
        return ship && rivalTransport(*ship) && transportRole(u)>=0 ? UnitPass::Passenger : UnitPass::None;
    }
    if (rivalTransport(u)) return UnitPass::SeaTransport;
    if (rivalWarship(u)) return UnitPass::Warship;
    if (campaignCouncil() && spec.ability=="nuclear") return UnitPass::Military;
    if (rules_.airCampaign.rivalSorties && fliesSorties(u)) return UnitPass::Aircraft;
    if (rules_.rivalOpening.enabled && spec.foundCity) return UnitPass::Settlers;
    if (rules_.rivalLand.enabled && spec.ability=="diplomat") return UnitPass::Military;
    if (!rules_.rivalLand.enabled || spec.domain!=Domain::Land || !rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) return UnitPass::None;
    const auto role=rules_.rivalSelection.roles.find(spec.id);
    return role!=rules_.rivalSelection.roles.end() && (role->second==1 || role->second==2) ? UnitPass::Military : UnitPass::None;
}
bool Game::canActInRoster(const Unit& u,UnitPass kind) const {
    if (kind==UnitPass::Passenger) {
        const auto* ship=unit(u.transport);
        return ship && ship->voyage && ship->voyage->stage==VoyageStage::Landing;
    }
    if (kind==UnitPass::SeaTransport || kind==UnitPass::Warship || kind==UnitPass::Aircraft) return u.activity==Activity::Active;
    if (u.activity==Activity::Working)
        return kind==UnitPass::Settlers && rules_.rivalExpansion.enabled && rules_.rivalEngineering.enabled && pendingTurn_.part!=RoundPart::Legacy;
    if (u.activity==Activity::Sentry ||
        (pendingTurn_.stage==UnitPass::Roster && u.activity==Activity::Fortified)) return false;
    const bool hasCity=std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==u.owner;});
    if (kind==UnitPass::Settlers) return u.activity==Activity::Active && (!hasCity || rules_.rivalExpansion.enabled);
    return kind==UnitPass::Military && (hasCity || rules_.units[size_t(u.type)].ability=="diplomat");
}
void Game::advanceOwnerUnits(std::optional<WorldSites>& sites) {
    if (!rules_.generation.native) return;
    auto& phase=pendingTurn_;
    std::optional<bool> freeRail;
    for (;;) {
        if (phase.order.empty()) {
            if (phase.stage==UnitPass::Military && phase.owner<0 && rules_.rivalLand.enabled) assignRivalMissions(-1,sites);
            std::vector<std::tuple<int,uint64_t,EntityId>> order;
            for (auto& u:units_) {
                if (phase.owner>=0 && phase.owner!=u.owner) continue;
                if (u.cityReserve) continue;
                const auto kind=unitPass(u);
                const auto* player=participant(u.owner);
                if (kind==UnitPass::None || !player) continue;
                if (phase.stage!=UnitPass::Roster && (phase.stage!=kind || !canActInRoster(u,kind))) continue;
                if (phase.stage==UnitPass::Roster && (u.activity!=Activity::Working || canActInRoster(u,kind))) u.moves=unitMovement(u);
                order.emplace_back(player->slot,phase.stage==UnitPass::Roster ? u.rosterSlot : u.id,u.id);
            }
            std::sort(order.begin(),order.end());
            for (const auto& entry:order) phase.order.push_back(std::get<2>(entry));
        }
        if (!phase.order.empty()) updateVision();
        while (phase.cursor<phase.order.size() && !gameOver()) {
            const auto id=phase.order[phase.cursor];
            auto unit=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
            if (unit!=units_.end()) {
                auto kind=unitPass(*unit);
                // DOS checks the occupied slot for sightings before testing its orders.
                if (phase.stage!=UnitPass::Settlers) scanCoast(id,true);
                if (phase.stage!=UnitPass::Settlers && requestSightContact(*unit)) return;
                if (phase.stage==UnitPass::Roster && unit->activity==Activity::Fortifying && unit->moves>0) {
                    if (const auto* town=cityAt(unit->x,unit->y);town && town->owner==unit->owner && town->population>=3)
                        unit->home=town->id;
                    finishFortification(*unit);
                }
                if (kind==UnitPass::Passenger && canActInRoster(*unit,kind)) {
                    landPassenger(*unit);
                    if (audience_.owner>=0) return;
                    unit=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
                    if (unit==units_.end()) {finishRivalUnit();continue;}
                    kind=unit->transport ? UnitPass::None : unitPass(*unit);
                }
                if (unit->portTarget && !validLandDestination(*unit)) unit->clearLandDestination();
                if (canActInRoster(*unit,kind)) {
                    if (kind==UnitPass::SeaTransport) advanceRivalTransport(*unit,turnSites(sites));
                    else if (kind==UnitPass::Warship) advanceWarship(id,turnSites(sites));
                    else if (kind==UnitPass::Aircraft) {advanceAircraft(id);std::string message;finishUnitMovement(id,message);}
                    else if (rules_.units[size_t(unit->type)].ability=="nuclear") launchRivalMissile(*unit);
                    else if (rules_.units[size_t(unit->type)].ability=="diplomat") advanceRivalEnvoy(id);
                    else if (unit->portTarget) advancePortReinforcement(*unit,turnSites(sites));
                    else if (kind==UnitPass::Settlers) advanceRivalSettler(*unit,turnSites(sites));
                    else {
                        if (!freeRail.has_value()) freeRail=improvedRivalRoutes() &&
                            std::any_of(tiles_.begin(),tiles_.end(),[](const Tile& t){return t.railroad;});
                        advanceRivalLandUnit(*unit,turnSites(sites),*freeRail);
                    }
                    if (audience_.owner>=0) return;
                }
            }
            finishRivalUnit();
        }
        noticeArguments_.clear();
        if (phase.stage==UnitPass::Roster && phase.owner>0 && !gameOver()) serviceAircraft(phase.owner);
        if (phase.stage!=UnitPass::Settlers || gameOver()) return;
        // Continue a saved pre-0.56 settler pass with its original military queue.
        const int owner=phase.owner;
        phase={};phase.stage=UnitPass::Military;phase.owner=owner;
    }
}
void Game::runOwnerSlots(int first,int end,int humanSlot,RoundPart part,std::optional<WorldSites>& sites) {
    auto startOwner=[&](int owner) {
        pendingTurn_={};pendingTurn_.stage=UnitPass::Roster;pendingTurn_.owner=owner;pendingTurn_.part=part;
        advanceCities(owner);
        if (campaignTurns_ && owner && participant(owner) && !rules_.campaignDifficulty.wonderDraws.empty()) {
            if (government(owner)==rules_.governmentTransition.anarchy && (turn_%uint64_t(rules_.governmentTransition.period)==0 ||
                std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==owner && cityEffect(c,"no_anarchy");})))
                setRivalGovernment(owner,rules_.defaultGovernment);
            auto state=foreignEconomies_.find(owner);
            if (state!=foreignEconomies_.end() && state->second.unrest) setRivalGovernment(owner,state->second.government);
        }
        if (campaignCouncil()) reviewContacts(owner);
        if (!Limits::allows(limits_.money,money(owner))) throw TreasuryLimitError{};
        if (!Limits::allows(limits_.research,research(owner))) throw ResearchLimitError{};
    };
    for (int slot=first;slot<end && !gameOver();++slot) {
        if (part==RoundPart::Legacy && slot==humanSlot) startOwner(0);
        if (!slot && !gameOver()) {refreshDosRegionPlans(barbarianOwner());moveBarbarians(sites);}
        if (!slot || gameOver()) continue;
        // Scenarios can include owner IDs without a generated participant.
        const bool alive=std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==slot;}) ||
            std::any_of(units_.begin(),units_.end(),[&](const Unit& u){return u.owner==slot;});
        if (!alive) continue;
        startOwner(slot);
        if (gameOver() || !participant(slot) || eliminated(slot)) continue;
        if (rules_.rivalLand.enabled && rules_.generation.native) {
            updateVision();
            refreshDosRegionPlans(slot);
            assignRivalMissions(slot,sites);
        }
        if (seekWarSupport(slot)) return;
        advanceOwnerUnits(sites);
        if (audience_.owner>=0) return;
    }
}
void Game::continueTurn(RoundPart part) {
    std::optional<WorldSites> sites;
    const auto* human=participant(0);
    const int humanSlot=human ? human->slot : 0;
    const int end=std::max(humanSlot+1,int(rules_.civilizations.size()));
    if (!human) part=RoundPart::Legacy; // Development maps have no physical owner roster.
    // Unregistered scenario owners can also use the human's physical slot.
    int first=part==RoundPart::AfterInput ? humanSlot : 0;
    if (turnPending()) {
        part=pendingTurn_.part;
        first=pendingTurn_.owner<0 ? end : pendingTurn_.owner+1;
        if (pendingTurn_.order.empty() && pendingTurn_.owner>0 && seekWarSupport(pendingTurn_.owner)) return;
        advanceOwnerUnits(sites);
        if (audience_.owner>=0) return;
    }
    if (part!=RoundPart::BeforeInput) {
        runOwnerSlots(first,end,humanSlot,part,sites);
        if (audience_.owner>=0) return;
        if (outcome_==GameOutcome::Conquest) {finishConquestRound();return;}
        if (!gameOver()) spawnBarbarianRaids(sites);
        advanceClimate();
        if (campaignTurns_ && part!=RoundPart::Legacy && !gameOver()) {
            advanceRivalWonders();advanceDisasters();refreshPowerStandings();
            if (money_<100 && roundTreasury_>money_ && roundTreasury_-money_>money_/10 &&
                std::count_if(cities_.begin(),cities_.end(),[](const City& c){return !c.owner;})>1)
                turnEvents_.push_back({"world.treasury_warning",{}});
            roundTreasury_=money_;
        }
        ++turn_;
        if (part==RoundPart::AfterInput) advanceCalendar();
        if (campaignTurns_ && part!=RoundPart::Legacy && !gameOver()) {
            if (!(turn_%50)) {updateResearchCatchup();recordCensus();}
            if (nextHistorianTurn_ && turn_>=nextHistorianTurn_) publishHistorian();
            evaluatePalaceAward();
        }
        if (part!=RoundPart::Legacy && !gameOver()) {
            const bool arrival=checkSpaceArrival(true);
            if (campaignTurns_ || arrival) checkRetirementDate();
            if (awaitingYearLimitChoice()) {
                deadlineResumeOwners_=!arrival;
                pendingTurn_={};return;
            }
        }
        first=0;
    }
    if (part!=RoundPart::Legacy) {
        runOwnerSlots(first,humanSlot,humanSlot,RoundPart::BeforeInput,sites);
        if (audience_.owner>=0) return;
        pendingTurn_={};
        if (!gameOver()) advanceCities(0);
        if (researchPhasePaused()) return;
    }
    finishHumanTurn(part);
}
void Game::updateResearchCatchup() {
    uint64_t maxCount=researchAdvanceCount();
    for (const auto& nation:foreignKnowledge_) maxCount=std::max(maxCount,researchAdvanceCount(nation.first));
    researchCatchup_=year_>=0 && maxCount>turn_/9 ? int(std::min<uint64_t>(6,maxCount-turn_/9)) : 0;
}
void Game::finishHumanTurn(RoundPart part) {
    if (outcome_==GameOutcome::Conquest) {finishConquestRound();return;}
    pendingTurn_={};
    refreshDosRegionPlans(0);
    // DOS 02569..02583 checks the city and settler census before restoring movement.
    const bool checkDefeat=rules_.civilizationLifecycle.humanDefeat && rules_.generation.native;
    if (part!=RoundPart::Legacy && checkDefeat && humanDefeatReady()) {
        outcome_=GameOutcome::Defeat;turnEvents_.push_back({endingNotice(),{}});updateVision();return;
    }
    // A generated opening already has fresh human units and no human cities.
    if (!turn_) {updateVision();return;}
    advanceGovernment();
    advanceUnits();
    advanceWork(part==RoundPart::Legacy);
    if (!campaignTurns_) {
        for (auto& city:cities_) if (!city.owner) advanceCityEnvironment(city,cityOutput(city.id));
        normalizeWorkers();
    }
    if (part==RoundPart::Legacy) advanceCalendar();
    if (!Limits::allows(limits_.money,money_)) throw TreasuryLimitError{};
    for (const auto& treasury:foreignTreasuries_)
        if (!Limits::allows(limits_.money,treasury.second)) throw TreasuryLimitError{};
    if (!Limits::allows(limits_.research,research_)) throw ResearchLimitError();
    for (const auto& nation:foreignResearch_)
        if (!Limits::allows(limits_.research,nation.second.progress)) throw ResearchLimitError();
    advanceResearch();
    updateVision();
    if(part==RoundPart::Legacy && checkDefeat && humanDefeatReady()) {
        outcome_=GameOutcome::Defeat;turnEvents_.push_back({endingNotice(),{}});
    }
    if(!gameOver() && (!campaignTurns_ || part==RoundPart::Legacy)) {
        refreshPowerStandings();
        if (!(turn_%50)) {updateResearchCatchup();recordCensus();}
    }
    if (!gameOver() && campaignTurns_ && part!=RoundPart::Legacy && rules_.civilizationScore.enabled && year_>0)
        peaceTurns_=add(peaceTurns_,1);
    if (!gameOver() && part==RoundPart::Legacy) checkSpaceArrival(false);
    if (!gameOver() && (!campaignTurns_ || part==RoundPart::Legacy)) checkRetirementDate();
    if (!gameOver() && !awaitingYearLimitChoice()) advanceGoTo();
}
bool Game::apply(const Command& command, std::string& message) {
    noticeArguments_.clear();
    auto fail = [&](const char* reason) { message = reason; return false; };
    if(gameOver()) return fail(endingNotice());
    if (tiles_.empty()) return fail("notice.no_game");
    if (researchPhasePaused() && command.order!=Order::Research && command.order!=Order::ShipPart && command.order!=Order::Launch) return fail("science.choose");
    if (command.order==Order::ShipPart) {
        const int slot=command.dx;
        if (awaitingYearLimitChoice() || !canFitShipPart(slot)) return fail("notice.no_ship_part");
        auto& ship=spacecraft_[0];
        const auto& part=*nextShipFitting(ship,slot);
        ship.parts.emplace(std::make_pair(part[0],part[1]),part[2]);
        --unfittedParts_[slot==0 ? 0 : slot<3 ? 1 : 2];++spaceship_[slot];
        const int years=shipStatistics().flightTenths/10;
        ship.arrival=year_>INT64_MAX-years ? INT64_MAX : year_+years;
        message="notice.ship_part_fitted";return true;
    }
    if (pendingTribe_) {
        if (command.unit!=pendingTribe_ || (command.order!=Order::FoundCity && command.order!=Order::Skip))
            return fail("world.hut_name_required");
        if (command.order==Order::FoundCity && !foundCity(pendingTribe_,command.name,message,true)) return false;
        if (command.order==Order::Skip) message="world.hut_declined";
        const auto* explorer=unit(pendingTribe_);
        pendingTribe_=0;
        if (explorer) requestSightContact(*explorer);
        return true;
    }
    if (awaitingYearLimitChoice()) {
        if (command.order!=Order::YearLimitChoice) return fail("retirement.question");
        const bool arrival=spaceArrival_ && spaceArrival_->pending;
        if (command.name=="continue") {
            Game next=*this;next.continuedAfterLimit_=true;next.deadlinePending_=false;
            const bool resume=next.deadlineResumeOwners_ || (arrival && next.spaceArrival_->resumeOwners);
            next.deadlineResumeOwners_=false;
            if (arrival) next.spaceArrival_->pending=next.spaceArrival_->resumeOwners=false;
            if (resume) try {next.continueTurn(RoundPart::BeforeInput);}
            catch (const std::exception&) {return fail("notice.economy_overflow");}
            *this=std::move(next);message="retirement.continued";
        } else if (command.name=="finish") {
            deadlinePending_=deadlineResumeOwners_=false;
            outcome_=arrival ? (spaceArrival_->owner ? GameOutcome::SpaceLoss : GameOutcome::SpaceVictory) : GameOutcome::YearLimit;
            if (arrival) spaceArrival_->pending=spaceArrival_->resumeOwners=false;
            message=endingNotice();
        }
        else return fail("retirement.invalid_choice");
        return true;
    }
    if (command.order==Order::YearLimitChoice) return fail("retirement.invalid_choice");
    if (command.order==Order::Launch) {
        if (!canLaunch() || governmentChoice_ || turnPending() || audience_.owner>=0) return fail("ship.unavailable");
        auto& ship=spacecraft_.at(0);
        const int years=shipStatistics().flightTenths/10;
        ship.departure=year_;ship.arrival=year_>INT64_MAX-years ? INT64_MAX : year_+years;ship.launched=true;
        message="ship.launched";return true;
    }
    if (governmentChoice_ && command.order!=Order::Government) return fail("notice.choose_government");
    if(command.order==Order::Audience || command.order==Order::Peace) {
        Game next=*this;
        try {
            if(!(command.order==Order::Audience ? next.diplomaticAudience(command,message) : next.peaceResponse(command,message))) return false;
            if(next.audience_.owner<0) {
                next.resumeContact();
                if(next.gameOver()) message=next.endingNotice();
                else if(next.awaitingYearLimitChoice()) message="retirement.question";
                else if(next.audience_.owner>=0) message="notice.audience_requested";
                else if(next.turn_!=turn_ || (turnPending() && !next.turnPending())) message="notice.new_turn";
            }
        }
        catch(const TreasuryLimitError&) {return fail("notice.money_limit");}
        catch(const ResearchLimitError&) {return fail("notice.research_limit");}
        catch(const std::exception&) {return fail("notice.economy_overflow");}
        *this=std::move(next);return true;
    }
    if (audience_.owner>=0) return fail("notice.finish_audience");
    if (conquestChoice()) {
        if (command.order!=Order::Research) return fail("notice.choose_captured_technology");
        if (!canTakeTechnology(command.name)) return fail("notice.invalid_research");
        Game next=*this;
        try {next.discover(command.name,0,next.conquestOwner_);(void)next.researchAdvanceCount();next.refreshProduction();next.conquestOwner_=-1;
            if(next.pendingElimination_.owner) next.checkRivalLoss(next.pendingElimination_.owner,next.pendingElimination_.captor);}
        catch (const std::exception&) {return fail("notice.economy_overflow");}
        *this=std::move(next);
        noticeArguments_={{"technology",command.name}};message="notice.technology_discovered";return true;
    }
    if (command.order==Order::Government) {
        const bool pending=governmentChoice_;
        if (!changeGovernment(command,message)) return false;
        if (pending && !governmentChoice_) {worldActions_.clear();advanceGoTo();}
        return true;
    }
    if (command.order==Order::Retire) {
        if (!canRetire()) return fail("retirement.unavailable");
        try {recordCivilizationScore();}
        catch (const std::exception&) {return fail("notice.economy_overflow");}
        outcome_=GameOutcome::Retired;message=endingNotice();return true;
    }
    if (command.order == Order::EndTurn) {
        if (turn_ == std::numeric_limits<uint64_t>::max() || !Limits::allows(limits_.turns, turn_ + 1)) return fail("notice.turn_limit");
        Game next=*this;next.turnEvents_.clear();next.worldActions_.clear();
        try {
            // Development maps count peace when the round starts. The DOS roster
            // counts it when the human regains control after the yearly events.
            if ((!next.campaignTurns_ || !next.participant(0)) && next.rules_.civilizationScore.enabled &&
                next.year_>0 && !next.humanDefeatReady()) next.peaceTurns_=add(next.peaceTurns_,1);
            next.serviceAircraft(0);
            next.continueTurn();
        } catch(const TreasuryLimitError&) {return fail("notice.money_limit");}
        catch(const ResearchLimitError&) {return fail("notice.research_limit");}
        catch(const std::exception&) {return fail("notice.economy_overflow");}
        const bool paused=next.turnPending() || next.audience_.owner>=0;*this=std::move(next);
        message=paused ? "notice.audience_requested" : (gameOver() || awaitingYearLimitChoice()) ? endingNotice() : "notice.new_turn";return true;
    }

    if (command.order==Order::Research) {
        bool offered=false;
        try {
            const auto choices=offeredResearch();const int index=rules_.technology(command.name);
            offered=index>=0 && std::find(choices.begin(),choices.end(),size_t(index))!=choices.end();
        } catch (const std::exception&) { return fail("notice.economy_overflow"); }
        if (freeAdvances_ && offered) {
            Game next=*this;
            try {--next.freeAdvances_;next.discover(command.name,0,Independent,true);next.refreshProduction();}
            catch (const std::exception&) {return fail("notice.economy_overflow");}
            *this=std::move(next);
            noticeArguments_={{"technology",command.name}};message="notice.technology_discovered";return true;
        }
        if (!researchTarget_.empty()) return fail("notice.research_committed");
        if (!offered) return fail("notice.invalid_research");
        if (researchPhasePaused()) {
            Game next=*this;
            try {
                next.researchTarget_=command.name;next.researchDecision_=false;next.scienceRecommendation_.clear();
                next.turnEvents_.clear();next.worldActions_.clear();
                next.advanceCities(0);
                if (!next.researchPhasePaused()) next.finishHumanTurn(RoundPart::BeforeInput);
            } catch (const ResearchLimitError&) {return fail("notice.research_limit");}
              catch (const TreasuryLimitError&) {return fail("notice.money_limit");}
              catch (const std::exception&) {return fail("notice.economy_overflow");}
            *this=std::move(next);
        } else {researchTarget_=command.name;researchDecision_=false;}
        noticeArguments_={{"technology",command.name}};message="notice.research_selected";return true;
    }
    if (command.order==Order::TradeRates) {
        if (command.dx<0 || command.dy<0 || command.dx>10 || command.dy>10-command.dx) return fail("notice.invalid_rates");
        tradeRates_={command.dx,command.dy,10-command.dx-command.dy};message="notice.rates_changed";return true;
    }
    if (command.order==Order::SellBuilding) {
        const auto quote=saleQuote(command.city,command.name);
        if (!quote.allowed()) return fail(quote.reason.c_str());
        Game next=*this;
        try {
            auto& city=*std::find_if(next.cities_.begin(),next.cities_.end(),[&](const City& c){return c.id==command.city;});
            const auto& building=rules_.buildings[size_t(rules_.building(command.name))];
            next.money_=add(next.money_,quote.proceeds);city.buildings.erase(command.name);
            city.soldTurn=turn_;city.hasSoldBuilding=true;
            if (building.walls) city.walls=std::any_of(city.buildings.begin(),city.buildings.end(),[&](const auto& id){return rules_.buildings[size_t(rules_.building(id))].walls;});
            if (next.capital_==city.id && effect(building.effects,"capital")) next.capital_=0;
            next.clampMovement();
            next.noticeArguments_={{"city",city.name},{"item",command.name},{"money",std::to_string(quote.proceeds)}};
        } catch (const std::exception&) {return fail("notice.sale_overflow");}
        *this=std::move(next);message="notice.building_sale";return true;
    }
    if (command.order==Order::BuyProduction) {
        const auto quote=purchaseQuote(command.city);
        if (!quote.allowed()) return fail(quote.reason.c_str());
        auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==command.city;});
        noticeArguments_={{"city",city->name},{"item",city->production},{"cost",std::to_string(quote.cost)}};
        city->shields=rules_.product(city->production)->cost;money_-=quote.cost;
        message="notice.production_purchased";return true;
    }
    if (command.order == Order::RenameCity) {
        auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==command.city;});
        if (city==cities_.end() || city->owner!=0) return fail("notice.unknown_city");
        auto name=command.name;
        while (!name.empty() && name.back()==' ') name.pop_back();
        if (name.empty() || !scrp::Utf8::valid(name) || !Limits::allows(limits_.cityNameBytes,name.size()) ||
            std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32 || c==127;}))
            return fail("notice.invalid_name");
        city->name=std::move(name);noticeArguments_={{"city",city->name}};
        message="notice.city_renamed";return true;
    }
    if (command.order==Order::AutoProduction) {
        auto c=std::find_if(cities_.begin(),cities_.end(),[&](const City& town){return town.id==command.city;});
        if (c==cities_.end() || c->owner || !rules_.rivalSelection.enabled) return fail("notice.invalid_production");
        c->autoProduction=!c->autoProduction;
        if (c->autoProduction) chooseCityProduction(*c);
        noticeArguments_={{"city",c->name}};message="notice.production_changed";return true;
    }
    if (command.order == Order::Production) {
        auto city = std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==command.city;});
        if (city==cities_.end() || city->owner!=0 || !canProduce(command.city,command.name)) return fail("notice.invalid_production");
        city->autoProduction=false;city->inheritedProduction=false;city->production=command.name; noticeArguments_={{"city",city->name}};
        message="notice.production_changed"; return true;
    }
    if (command.order==Order::WorkTile || command.order==Order::AutoWorkers || command.order==Order::CycleSpecialist) {
        auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==command.city;});
        if (city==cities_.end() || city->owner!=0) return fail("notice.unknown_city");
        noticeArguments_={{"city",city->name}};
        if (command.order==Order::AutoWorkers) {
            city->manualWorkers=false;city->workers.clear();city->specialistRoles.clear();message="notice.workers_auto";return true;
        }
        CityOutput current;
        try { current=cityOutput(city->id,false); }
        catch (const std::exception&) { return fail("notice.economy_overflow"); }
        if (command.order==Order::CycleSpecialist) {
            if (command.citizen>=city->population-current.worked.size() ||
                (rules_.economy.productiveSpecialistSlots && command.citizen>=rules_.economy.productiveSpecialistSlots))
                return fail("notice.not_specialist");
            const auto existing=city->specialistRoles.find(command.citizen);
            const auto role=existing==city->specialistRoles.end() ? Specialist::Entertainer : existing->second;
            const auto& cycle=rules_.economy.specialistCycle;
            const size_t start=size_t(std::find(cycle.begin(),cycle.end(),role)-cycle.begin());
            auto next=role;
            for (size_t step=1;step<=cycle.size();++step) {
                const auto candidate=cycle[(start+step)%cycle.size()];
                if (city->population>=rules_.economy.specialists[size_t(candidate)].minimumPopulation) { next=candidate;break; }
            }
            if (next==role) return fail("notice.specialist_size");
            city->manualWorkers=true;city->workers=std::move(current.worked);
            if (next==Specialist::Entertainer) city->specialistRoles.erase(command.citizen);
            else city->specialistRoles[command.citizen]=next;
            noticeArguments_.emplace_back("role",specialistName(next));message="notice.specialist_changed";return true;
        }
        const int x=wrap(int64_t(city->x)+command.dx);const int64_t y=int64_t(city->y)+command.dy;
        if (y<0 || y>=rules_.height || !workable(*city,x,int(y))) return fail("notice.tile_unavailable");
        const auto point=std::make_pair(x,int(y));
        const auto assigned=std::find(current.worked.begin(),current.worked.end(),point);
        if (assigned!=current.worked.end()) current.worked.erase(assigned);
        else {
            if (std::find(current.available.begin(),current.available.end(),point)==current.available.end()) return fail("notice.tile_unavailable");
            if (city->population==current.worked.size()) return fail("notice.no_free_citizen");
            current.worked.push_back(point);
        }
        city->workers=std::move(current.worked);city->manualWorkers=true;
        city->specialistRoles.erase(city->specialistRoles.lower_bound(city->population-city->workers.size()),city->specialistRoles.end());
        message="notice.workers_changed";return true;
    }
    auto it = std::find_if(units_.begin(), units_.end(), [&](const Unit& u) { return u.id == command.unit; });
    if (it == units_.end() || it->owner!=0) return fail("notice.no_unit");
    if (command.order==Order::Activate) {
        if (command.city) {
            const auto* city=cityAt(it->x,it->y);
            if (!city || city->id!=command.city || city->owner!=it->owner) return fail("notice.unknown_city");
            if (it->activity==Activity::Sentry || it->activity==Activity::Fortified) it->moves=rules_.units[size_t(it->type)].movement;
        }
        if (it->activity==Activity::Working) it->moves=rules_.units[it->type].movement;
        cancelWork(*it);it->goTo.reset();it->returningToBase=false;message="notice.unit_active";return true;
    }
    if (it->activity!=Activity::Active) return fail("notice.unit_inactive");
    if (command.order==Order::Unload) return specialOrder(command,message);
    if (it->moves <= 0) return fail("notice.no_movement");
    switch (command.order) {
    case Order::Trade: case Order::HelpWonder: case Order::Embassy: case Order::Investigate:
    case Order::Sabotage: case Order::StealTechnology: case Order::Bribe: case Order::Incite: {
        Game next=*this;
        try { if (!next.fieldMission(command,message)) return false; }
        catch (const std::runtime_error&) { return fail("notice.mission_overflow"); }
        *this=std::move(next);return true;
    }
    default: break;
    }
    if (command.order==Order::Embark) {
        if (std::abs(int64_t(command.dx))>1 || std::abs(int64_t(command.dy))>1 ||
            (!command.dx && !command.dy) || rules_.units[it->type].domain!=Domain::Land)
            return fail("notice.needs_ship");
        const auto* to=tile(wrap(int64_t(it->x)+command.dx),it->y+command.dy);
        if (!to || rules_.terrains[to->terrain].land) return fail("notice.needs_ship");
        Command boarding=command;boarding.order=Order::Move;
        return apply(boarding,message);
    }
    if (command.order==Order::Wait) {message="notice.wait_order";return true;}
    if (command.order==Order::Move && command.name=="war") {
        const int owner=orderTreatyOpponent(*it,command);
        if (owner && atPeace(0,owner)) {
            if (government()=="republic" || government()=="democracy") return fail("notice.senate_veto");
            Game next=*this;
            next.setRivalAccord(0,owner,false);
            next.hostilities_[{owner,0}].grudge=true;
            if (!next.apply(command,message)) return false;
            *this=std::move(next);return true;
        }
    }
    if (command.order==Order::HomeCity) {
        const auto* city=cityAt(it->x,it->y);
        if (!city || city->owner!=it->owner) return fail("notice.home_city_required");
        it->home=city->id;it->goTo.reset();
        noticeArguments_.emplace_back("city",city->name);
        message="notice.home_changed";return true;
    }
    if (command.order==Order::Disband) {
        removeUnits({it->id});
        updateVision();
        message="notice.unit_disbanded";return true;
    }
    const bool strike=command.order==Order::AirStrike || (command.order==Order::GoTo && fliesSorties(*it) &&
        airTarget(*it,command.dx,command.dy));
    if (strike || command.order==Order::ReturnToBase) {
        if (!fliesSorties(*it)) return fail("notice.aircraft_required");
        Game next=*this;next.worldActions_.clear();
        if (!(strike ? next.flyAirStrike(it->id,command.dx,command.dy,message) : next.returnToBase(it->id,message))) return false;
        next.finishUnitMovement(command.unit,message);
        *this=std::move(next);return true;
    }
    if (it->returningToBase) {
        Game next=*this;next.units_[size_t(it-units_.begin())].returningToBase=false;
        if (!next.apply(command,message)) return false;
        *this=std::move(next);return true;
    }
    if (command.order==Order::GoTo) {
        if (it->transport || command.dx<0 || command.dx>=rules_.width || command.dy<0 || command.dy>=rules_.height)
            return fail("notice.goto_unreachable");
        if (command.dx==it->x && command.dy==it->y) {worldActions_.clear();it->goTo.reset();message="notice.goto_arrived";return true;}
        auto previousActions=std::move(worldActions_);worldActions_.clear();
        const auto previous=it->goTo;
        it->goTo=std::make_pair(command.dx,command.dy);
        if (followGoTo(it->id,message)) {finishUnitMovement(command.unit,message);return true;}
        if (message!="notice.zone_of_control") it->goTo=previous;
        worldActions_=std::move(previousActions);
        return false;
    }
    if (it->goTo) {
        Game next=*this;
        next.units_[size_t(it-units_.begin())].goTo.reset();
        if (!next.apply(command,message)) return false;
        *this=std::move(next);return true;
    }
    if (command.order==Order::Sentry || command.order==Order::Fortify) {
        if (fliesSorties(*it)) worldActions_.clear();
        if (command.order==Order::Fortify && (rules_.units[it->type].domain!=Domain::Land || rules_.units[it->type].workPerTurn))
            return fail("notice.cannot_fortify");
        it->activity=command.order==Order::Sentry ? Activity::Sentry : Activity::Fortifying;
        it->moves=0; message="notice.unit_waiting"; finishUnitMovement(command.unit,message);return true;
    }
    if (command.order == Order::Skip) {
        if (fliesSorties(*it)) worldActions_.clear();
        it->moves=0;message="notice.skipped";finishUnitMovement(command.unit,message);return true;
    }
    if (command.order==Order::Pillage) {
        if (!rules_.units[size_t(it->type)].canPillage || it->transport) return fail("notice.cannot_pillage");
        if (cityAt(it->x,it->y)) return fail("notice.pillage_city");
        const int owner=pillageOwner(*it);
        if (owner && atPeace(0,owner)) {
            if (command.name!="war") return fail("notice.pillage_treaty");
            if (government()=="republic" || government()=="democracy") return fail("notice.senate_veto");
        }
        auto& cell=tiles_[size_t(it->y)*rules_.width+it->x];
        Work destroyed=Work::None;
        for (const auto kind:rules_.improvements.pillagePriority) {
            bool& flag=kind==Work::Irrigation ? cell.irrigation : kind==Work::Mine ? cell.mine : kind==Work::Railroad ? cell.railroad : cell.road;
            if (!flag) continue;
            flag=false;destroyed=kind;
            if (kind==Work::Road) cell.railroad=false;
            break;
        }
        it->moves=0;
        for (auto& worker:units_) if (worker.x==it->x && worker.y==it->y && worker.activity==Activity::Working && obsoleteWork(worker)) {
            worker.moves=0;cancelWork(worker);
        }
        if (owner && participant(owner)) {
            if (atPeace(0,owner)) setRivalAccord(0,owner,false);
            const auto& policy=rules_.rivalMissions;
            if (policy.enabled && rules_.generation.native && rules_.rivalLand.enabled && campaignTurns_ && rules_.terrains[cell.terrain].land)
                insertLandMission(policy,rivalMissionRequests_[owner],{it->x,it->y,0,1,4,0,0,false,true});
        }
        noticeArguments_={{"job",workName(destroyed)}};
        message=destroyed==Work::None ? "notice.nothing_to_pillage" : "notice.pillaged";
        return true;
    }
    if (command.order==Order::Road || command.order==Order::Irrigate || command.order==Order::Mine || command.order==Order::CleanPollution || command.order==Order::Railroad || command.order==Order::Fortress) {
        const Work kind=command.order==Order::Road ? Work::Road : command.order==Order::Irrigate ? Work::Irrigation : command.order==Order::Mine ? Work::Mine : command.order==Order::Railroad ? Work::Railroad : command.order==Order::Fortress ? Work::Fortress : Work::Pollution;
        noticeArguments_={{"job",workName(kind)}};
        if (!rules_.units[size_t(it->type)].workPerTurn) return fail("notice.not_worker");
        const auto& cell=*tile(it->x,it->y);
        const auto technology=workTechnology(kind,cell.terrain);
        if (!technology.empty() && !knows(technology)) {noticeArguments_.emplace_back("technology",technology);return fail("notice.work_technology");}
        if (!rules_.terrains[size_t(cell.terrain)].land) return fail("notice.work_unavailable");
        WorkRule spec;
        try {spec=workRule(kind,cell.terrain);} catch (const std::exception&) {return fail("notice.work_overflow");}
        if (kind!=Work::Pollution && cityAt(it->x,it->y)) return fail("notice.work_city");
        if (!spec.turns) return fail("notice.work_unavailable");
        if (kind==Work::Pollution && !cell.pollution) return fail("notice.no_pollution");
        if (kind==Work::Railroad && !cell.road) return fail("notice.railroad_needs_road");
        if ((kind==Work::Road && cell.road) || (kind==Work::Railroad && cell.railroad) || (kind==Work::Fortress && cell.fortress) || (kind==Work::Irrigation && cell.irrigation) || (kind==Work::Mine && cell.mine))
            return fail("notice.work_exists");
        if (kind==Work::Irrigation && spec.result<0 && !irrigationWater(it->x,it->y)) return fail("notice.no_water");
        it->activity=Activity::Working;it->work=kind;it->workTerrain=cell.terrain;it->workRemaining=spec.turns;
        workStep(*it,false);
        message=it->work==Work::None ? "notice.work_complete" : "notice.work_started";return true;
    }
    if (command.order==Order::Move && fliesSorties(*it)) {
        if (command.dx<-1 || command.dx>1 || command.dy<-1 || command.dy>1 || (!command.dx && !command.dy))
            return fail("notice.invalid_direction");
        const bool bombing=rules_.units[size_t(it->type)].attackExhaustsMovement &&
            strongestDefender(*it,wrap(int64_t(it->x)+command.dx),it->y+command.dy);
        auto previous=std::move(worldActions_);worldActions_.clear();
        if (!moveWithReplay(command.unit,command.dx,command.dy,message)) {worldActions_=std::move(previous);return false;}
        if (auto* survivor=editableUnit(command.unit);survivor && bombing && !airbaseAt(0,survivor->x,survivor->y))
            survivor->returningToBase=true;
        finishUnitMovement(command.unit,message);return true;
    }
    if (command.order==Order::Move) {
        const bool encounter=orderTreatyOpponent(*it,command)!=0;
        if (encounter) {
            auto previous=std::move(worldActions_);worldActions_.clear();
            if (!moveWithReplay(command.unit,command.dx,command.dy,message,command.name)) {worldActions_=std::move(previous);return false;}
        } else if (!moveUnit(command,message)) return false;
        finishUnitMovement(command.unit,message);return true;
    }
    if (command.order == Order::FoundCity) return foundCity(it->id,command.name,message);
    return fail("notice.unsupported_order");
}
bool Game::foundCity(EntityId id,const std::string& requestedName,std::string& message,bool tribe) {
    auto fail=[&](const char* reason){message=reason;return false;};
    auto it=std::find_if(units_.begin(),units_.end(),[&](const Unit& u){return u.id==id;});
    if (it==units_.end()) return fail("notice.no_unit");
    if (!tribe && !rules_.units[it->type].foundCity) return fail("notice.cannot_found");
    if (const auto* site=cityAt(it->x,it->y)) {
        if (tribe || site->owner!=it->owner || !requestedName.empty()) return fail("notice.city_exists");
        if ((rules_.economy.settlerJoinLimit && site->population>=rules_.economy.settlerJoinLimit) ||
            site->population==UINT64_MAX || !Limits::allows(limits_.population,site->population+1))
            return fail("notice.join_limit");
        auto& city=cities_[size_t(site-cities_.data())];
        ++city.population;
        noticeArguments_={{"city",city.name}};
        removeUnits({it->id});normalizeWorkers();updateVision();
        message="notice.joined_city";return true;
    }
    if (!rules_.terrains[tile(it->x, it->y)->terrain].land) return fail("notice.land_city");
    const auto cityName=nextCityName(namingNation(it->owner));
    const auto name=requestedName.empty() ? cityName.second : requestedName;
    if (!scrp::Utf8::valid(name) || !Limits::allows(limits_.cityNameBytes, name.size()) || std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; }))
        return fail("notice.invalid_name");
    if (!Limits::allows(limits_.cities, uint64_t(cities_.size()) + 1) || !Limits::allows(limits_.population, 1)) return fail("notice.city_limit");
    if (nextId_ == std::numeric_limits<EntityId>::max()) return fail("notice.id_overflow");
    City city; city.owner=it->owner; city.id=nextId_++; city.x=it->x; city.y=it->y; city.name=name; city.production=rules_.economy.defaultProduction;
    for (const auto& defender:rules_.economy.foundingDefenders) {
        const auto& required=rules_.units[size_t(rules_.unit(defender))].required;
        if (std::all_of(required.begin(),required.end(),[&](const std::string& tech){return knows(tech,city.owner);}))
            city.production=defender;
    }
    std::set<uint64_t> slots;for(const auto& c:cities_) slots.insert(c.planningSlot);
    city.planningSlot=0;while(slots.count(city.planningSlot)) ++city.planningSlot;
    if (std::none_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==it->owner;})) {
        city.buildings.insert("palace");if (!it->owner) capital_=city.id;
    }
    if (campaignTurns_ && city.owner) {
        const bool known=std::any_of(cities_.begin(),cities_.end(),[&](const City& c){
            const int dx=std::abs(c.x-city.x);
            return !c.owner && ((std::min(dx,rules_.wrapX ? rules_.width-dx : dx)<=2 && std::abs(c.y-city.y)<=2) || cityEffect(c,"reveal_cities"));
        });
        city.lastSeenPopulation=known ? city.population : 0;
        if (known) tiles_[size_t(city.y)*rules_.width+city.x].explored=true;
    }
    if (campaignTurns_) city.lastLocalTrade=0;
    cities_.push_back(std::move(city));allocatedNameSlots_.insert(cityName.first);
    recordCity(HistoryKind::Found,cities_.back());
    clearSettlementSites(it->owner,it->x,it->y,rules_.rivalMissions.settlementClearRadius);
    improveCityTile(it->x,it->y);
    for (auto& u:units_) if (u.activity==Activity::Working && u.x==it->x && u.y==it->y) cancelWork(u);
    chooseCityProduction(cities_.back()); // Native selection still sees the founding settler.
    huts_.erase(size_t(it->y)*rules_.width+it->x);
    reducedHutSites_.erase(size_t(it->y)*rules_.width+it->x);
    updateHutSites(it->x,it->y,true);
    if (!tribe) units_.erase(it);
    updateVision();normalizeWorkers();
    if (campaignTurns_) {
        auto& town=cities_.back();
        const auto output=inspectCityOutput(town.id);
        if (town.owner && !rules_.economy.workerScan.empty()) town.workers=output.worked;
    }
    noticeArguments_ = {{"city", name}}; message = "notice.city_founded"; return true;
}
std::string Game::namingNation(int owner) const {
    const auto* player=participant(owner);
    return player ? player->civilization : owner==0 ? civilization_ : std::string{};
}
std::pair<std::string,std::string> Game::nextCityName(const std::string& nation) const {
    const int civ=rules_.civilization(nation);
    const auto& names=civ<0 ? rules_.cityNames : rules_.civilizations[size_t(civ)].cityNames;
    auto first=[&](const std::string& pool,const std::vector<std::string>& list) {
        for (size_t i=0;i<list.size();++i) {
            const auto slot=pool+"/"+std::to_string(i);
            if (!allocatedNameSlots_.count(slot)) return std::make_pair(slot,list[i]);
        }
        return std::pair<std::string,std::string>{};
    };
    auto candidate=first(nation,names);
    if (!candidate.first.empty()) return candidate;
    candidate=first("common",rules_.economy.overflowNames);
    if (!candidate.first.empty()) return candidate;
    for (const auto& id:rules_.economy.nationNameOrder) {
        const int index=rules_.civilization(id);if (index<0) continue;
        candidate=first(id,rules_.civilizations[size_t(index)].cityNames);
        if (!candidate.first.empty()) return candidate;
    }
    auto suffix=allocatedNameSlots_.size()+1;
    for (;;) {
        const auto name=names.front()+" "+std::to_string(suffix++),slot="extended/"+name;
        if (!allocatedNameSlots_.count(slot) && std::none_of(cities_.begin(),cities_.end(),[&](const auto& c){return c.name==name;}))
            return {slot,name};
    }
}
void Game::cancelCityNaming(int owner) {allocatedNameSlots_.insert(nextCityName(namingNation(owner)).first);}
std::string Game::suggestedCityName(int owner) const {return nextCityName(namingNation(owner)).second;}
scrp::JsonValue Game::snapshot() const {
    auto root = object(); put(root, "schema_version", num(3)); put(root, "rules", rules_.source);
    put(root,"campaign_history",writeHistory());
    if (!allocatedNameSlots_.empty()) {
        auto names=array();for (const auto& name:allocatedNameSlots_) names.array.push_back(text(name));
        put(root,"allocated_city_name_slots",std::move(names));
    }
    put(root, "turn", scrp::Json::uint64Value(turn_)); put(root, "money", scrp::Json::uint64Value(money_));
    put(root,"research",scrp::Json::uint64Value(research_));
    put(root,"civilization",text(civilization_));
    auto setup=object();put(setup,"difficulty",num(difficulty_));put(setup,"leader",text(leader_));
    if (rules_.generation.native) put(setup,"campaign_turns",boolean(campaignTurns_));
    if (campaignTurns_ && nextHistorianTurn_) put(setup,"next_historian",scrp::Json::uint64Value(nextHistorianTurn_));
    if (!tribeName_.empty()) put(setup,"tribe",text(tribeName_));
    put(setup,"competition",num(competition_));auto players=array();
    for (const auto& player:participants_) {
        auto node=object();put(node,"owner",num(player.owner));put(node,"slot",num(player.slot));
        put(node,"civilization",text(player.civilization));put(node,"x",num(player.x));put(node,"y",num(player.y));
        players.array.push_back(std::move(node));
    }
    put(setup,"participants",std::move(players));
    if (!civilWars_.empty()) {
        auto history=array();
        for (const auto& war:civilWars_) {
            auto row=object();put(row,"parent",num(war.parent));put(row,"owner",num(war.owner));
            put(row,"turn",scrp::Json::uint64Value(war.turn));put(row,"previous",text(war.previous));
            put(row,"civilization",text(war.civilization));history.array.push_back(std::move(row));
        }
        put(root,"civil_wars",std::move(history));
    }
    if(!eliminations_.empty()) {
        auto losses=array();for(const auto& loss:eliminations_) {auto entry=object();put(entry,"owner",num(loss.owner));put(entry,"captor",loss.captor<0 ? J{} : num(loss.captor));put(entry,"turn",scrp::Json::uint64Value(loss.turn));if(!loss.reason.empty())put(entry,"reason",text(loss.reason));if(loss.generation)put(entry,"generation",scrp::Json::uint64Value(loss.generation));losses.array.push_back(std::move(entry));}
        put(root,"eliminations",std::move(losses));
    }
    if(pendingElimination_.owner) {auto pending=object();put(pending,"owner",num(pendingElimination_.owner));put(pending,"captor",num(pendingElimination_.captor));put(root,"pending_elimination",std::move(pending));}
    auto world=object();put(world,"width",num(rules_.width));put(world,"height",num(rules_.height));
    put(world,"land_mass",num(worldSettings_.landMass));put(world,"temperature",num(worldSettings_.temperature));
    put(world,"climate",num(worldSettings_.climate));put(world,"age",num(worldSettings_.age));
    if (worldSettings_.earth) put(world,"earth",boolean(true));
    put(setup,"world",std::move(world));put(root,"setup",std::move(setup));
    put(root,"government",text(government_));put(root,"year",year_<0 ? num(double(year_)) : scrp::Json::uint64Value(uint64_t(year_)));
    if (revolutionActive_) {
        auto transition=object();put(transition,"ready",boolean(governmentChoice_));
        if (overthrowDelay_) put(transition,"overthrow",boolean(true));
        put(root,"government_transition",std::move(transition));
    }
    if (mapMeridian_) put(root,"capital_meridian",num(*mapMeridian_));
    put(root,"capital",scrp::Json::uint64Value(capital_));put(root,"future_technologies",scrp::Json::uint64Value(futureTechnologies_));
    put(root,"free_advances",scrp::Json::uint64Value(freeAdvances_));
    if (!leaderTraits_.empty()) {
        J leaders;leaders.type=J::Type::Object;
        for (const auto& entry:leaderTraits_) {
            auto traits=array();for (int value:entry.second) traits.array.push_back(num(value));
            leaders.object.emplace_back(entry.first,std::move(traits));
        }
        put(root,"leader_traits",std::move(leaders));
    }
    put(root,"random_state",num(double(randomCounter_)));put(root,"research_catchup",num(researchCatchup_));
    if (climatePressure_ || warmingEvents_) {
        put(root,"climate_pressure",num(climatePressure_));put(root,"warming_events",scrp::Json::uint64Value(warmingEvents_));
    }
    auto unfitted=array();for (const auto n:unfittedParts_) unfitted.array.push_back(scrp::Json::uint64Value(n));put(root,"unfitted_ship_parts",std::move(unfitted));
    auto ship=array();for (const auto n:spaceship_) ship.array.push_back(scrp::Json::uint64Value(n));put(root,"spaceship",std::move(ship));
    if (!populationCensus_.empty()) {
        auto census=array();
        for (const auto& [owner,population]:populationCensus_) {
            auto row=array();row.array={num(owner),scrp::Json::uint64Value(population)};census.array.push_back(std::move(row));
        }
        put(root,"population_census",std::move(census));
    }
    if (campaignTurns_ && roundTreasury_!=money_) put(root,"round_treasury",scrp::Json::uint64Value(roundTreasury_));
    if (palaceHeights_!=initialPalace_) {
        auto sections=array();
        for (size_t i=0;i<palaceHeights_.size();++i) {
            auto part=object();put(part,"height",num(palaceHeights_[i]));put(part,"style",num(palaceStyles_[i]));
            sections.array.push_back(std::move(part));
        }
        put(root,"palace_sections",std::move(sections));
    }
    auto claims=array();
    for (size_t i=0;i<tiles_.size();++i) if (tiles_[i].landClaim>=0) {
        auto cell=array();cell.array={scrp::Json::uint64Value(i),num(tiles_[i].landClaim)};
        claims.array.push_back(std::move(cell));
    }
    if (claims.size()) put(root,"land_claims",std::move(claims));
    if (!combatLosses_.empty()) {
        auto losses=array();
        for (const auto& [key,count]:combatLosses_) {
            auto entry=object();
            put(entry,"owner",num(key.first));put(entry,"unit",text(rules_.units.at(size_t(key.second)).id));
            put(entry,"count",scrp::Json::uint64Value(count));losses.array.push_back(std::move(entry));
        }
        put(root,"military_losses",std::move(losses));
    }
    if (palaceAwards_) put(root,"palace_awards",scrp::Json::uint64Value(palaceAwards_));
    if (spaceshipLanding_) {
        auto landed=object();put(landed,"year",scrp::Json::uint64Value(uint64_t(spaceshipLanding_->year)));
        put(landed,"population",scrp::Json::uint64Value(spaceshipLanding_->population));put(landed,"success",num(spaceshipLanding_->success));
        put(root,"spaceship_landing",std::move(landed));
    }
    auto wonders=array();for (const auto& id:builtWonders_) wonders.array.push_back(text(id));put(root,"built_wonders",std::move(wonders));
    if (dosTribeFlags_) {
        put(root,"dos_tribe_flags",num(*dosTribeFlags_));
        put(root,"dos_barbarian_slot_active",boolean(barbarianSlotActive_));
    }
    if (dosTroopCensus_) {
        auto counts=array();
        for (auto value:*dosTroopCensus_) counts.array.push_back(scrp::Json::uint64Value(value));
        put(root,"dos_troop_census",std::move(counts));
    }
    if (dosMilitaryPower_) {
        auto power=array();
        for (auto value:*dosMilitaryPower_) power.array.push_back(scrp::Json::uint64Value(value));
        put(root,"dos_military_power",std::move(power));
    }
    if (!dosForceAdjustment_.empty()) {
        auto counts=array();
        for (const auto& [key,adjustment]:dosForceAdjustment_) {
            auto row=array();row.array={num(key.first),text(rules_.units[size_t(key.second)].id),num(adjustment)};
            counts.array.push_back(std::move(row));
        }
        put(root,"dos_force_adjustments",std::move(counts));
    }
    if (!dosResearchAdjustment_.empty()) {
        auto entries=array();
        for (const auto& [owner,adjustment]:dosResearchAdjustment_) {
            auto row=array();row.array={num(owner),num(adjustment)};entries.array.push_back(std::move(row));
        }
        put(root,"dos_discovery_counts",std::move(entries));
    }
    if (!technologySources_.empty()) {
        auto sources=array();
        for (const auto& nation:technologySources_) for (const auto& tech:nation.second) {
            auto row=object();put(row,"owner",num(nation.first));put(row,"technology",text(tech.first));
            put(row,"source",num(tech.second));sources.array.push_back(std::move(row));
        }
        put(root,"advance_sources",std::move(sources));
    }
    auto origins=array();for(const auto& p:discoveryOrigins_) {auto entry=object();put(entry,"technology",text(p.first));put(entry,"owner",p.second<0 ? J{} : num(p.second));origins.array.push_back(std::move(entry));}put(root,"discovery_origins",std::move(origins));
    auto foreign=array();for (const auto& p:foreignKnowledge_) {auto nation=object(),known=array();put(nation,"owner",num(p.first));for (const auto& id:p.second) known.array.push_back(text(id));put(nation,"known",std::move(known));foreign.array.push_back(std::move(nation));}put(root,"foreign_knowledge",std::move(foreign));
    auto starting=array();
    for (const auto& p:startingKnowledge_) {
        auto nation=object(),known=array();put(nation,"owner",num(p.first));
        for (const auto& id:p.second) known.array.push_back(text(id));
        put(nation,"known",std::move(known));starting.array.push_back(std::move(nation));
    }
    put(root,"starting_knowledge",std::move(starting));
    auto treasuries=array();
    for (const auto& p:foreignTreasuries_) {auto nation=object();put(nation,"owner",num(p.first));put(nation,"money",scrp::Json::uint64Value(p.second));treasuries.array.push_back(std::move(nation));}
    put(root,"foreign_treasuries",std::move(treasuries));put(root,"conquest_owner",num(conquestOwner_));
    auto economies=array();
    for (const auto& p:foreignEconomies_) {
        auto nation=object(),rates=array();put(nation,"owner",num(p.first));put(nation,"government",text(p.second.government));
        if (p.second.unrest) put(nation,"unrest",boolean(true));
        for (const auto rate:p.second.rates) rates.array.push_back(num(rate));
        put(nation,"trade_rates",std::move(rates));economies.array.push_back(std::move(nation));
    }
    put(root,"foreign_economies",std::move(economies));
    auto research=array();
    for (const auto& p:foreignResearch_) {
        auto nation=object();put(nation,"owner",num(p.first));
        put(nation,"progress",scrp::Json::uint64Value(p.second.progress));
        put(nation,"future_technologies",scrp::Json::uint64Value(p.second.future));research.array.push_back(std::move(nation));
    }
    put(root,"foreign_research",std::move(research));
    auto exploration=array();
    for (const auto& owner:rivalExploration_) {
        auto entry=object(),cells=array();put(entry,"owner",num(owner.first));
        for (const auto cell:owner.second) cells.array.push_back(scrp::Json::uint64Value(cell));
        put(entry,"cells",std::move(cells));exploration.array.push_back(std::move(entry));
    }
    put(root,"foreign_exploration",std::move(exploration));
    if (!settlementSites_.empty()) {
        auto owners=array();
        for (const auto& [owner,sites]:settlementSites_) {
            auto entry=object(),slots=array();
            for (const auto& site:sites) {
                auto cell=J{};
                if (site.state==SettlementSite::Active) {cell=array();cell.array={num(site.x),num(site.y)};}
                else if (site.state==SettlementSite::Cleared) cell=text("cleared");
                slots.array.push_back(std::move(cell));
            }
            put(entry,"owner",num(owner));put(entry,"slots",std::move(slots));
            owners.array.push_back(std::move(entry));
        }
        put(root,"settlement_sites",std::move(owners));
    }
    if (!landRouteField_.costs.empty()) {
        auto field=object(),costs=array();
        put(field,"x",num(landRouteField_.x));put(field,"y",num(landRouteField_.y));
        for (auto cost:landRouteField_.costs) costs.array.push_back(num(cost));
        put(field,"costs",std::move(costs));put(root,"land_route_field",std::move(field));
    }
    if (!rivalMissionRequests_.empty()) {
        auto requests=array();
        for (const auto& [owner,group]:rivalMissionRequests_) for (const auto& task:group) {
            if (task.sighting && task.role!=3) {
                auto entry=array();entry.array={num(owner),num(task.x),num(task.y),num(task.role),num(task.priority)};
                requests.array.push_back(std::move(entry));
            } else if (task.city && task.priority==rules_.rivalMissions.reinforcementPriority) {
                requests.array.push_back(scrp::Json::uint64Value(task.city));
            } else {
                auto entry=object();
                if (task.city) put(entry,"city",scrp::Json::uint64Value(task.city));
                else {put(entry,"owner",num(owner));put(entry,"x",num(task.x));put(entry,"y",num(task.y));}
                if (task.role==0 || task.role==3) put(entry,"role",num(task.role));
                if (task.sighting) put(entry,"sighting",boolean(true));
                put(entry,"priority",num(task.priority));
                requests.array.push_back(std::move(entry));
            }
        }
        put(root,"garrison_requests",std::move(requests));
    }
    if (!embassies_.empty()) {
        auto entries=array();for (const int owner:embassies_) entries.array.push_back(num(owner));
        put(root,"embassies",std::move(entries));
    }
    if (!hostilities_.empty()) {
        auto rows=array();
        for (const auto& entry:hostilities_) {
            auto row=array();row.array={num(entry.first.first),num(entry.first.second),boolean(entry.second.battle),boolean(entry.second.grudge)};
            rows.array.push_back(std::move(row));
        }
        put(root,"hostilities",std::move(rows));
    }
    if (!spacecraft_.empty()) {
        auto ships=array();
        for (const auto& [owner,ship]:spacecraft_) {
            auto s=object();put(s,"owner",num(owner));put(s,"launched",boolean(ship.launched));
            if (ship.arrival) put(s,"arrival",*ship.arrival<0 ? num(double(*ship.arrival)) : scrp::Json::uint64Value(uint64_t(*ship.arrival)));
            auto parts=array();for (const auto& [xy,type]:ship.parts) {
                auto row=array();row.array={num(xy.first),num(xy.second),num(type)};parts.array.push_back(std::move(row));
            }
            if (ship.departure) put(s,"departure",*ship.departure<0 ? num(double(*ship.departure)) : scrp::Json::uint64Value(uint64_t(*ship.departure)));
            put(s,"parts",std::move(parts));
            if (owner) ships.array.push_back(std::move(s));
            else put(root,"player_spacecraft",std::move(s));
        }
        if (ships.size()) put(root,"rival_spacecraft",std::move(ships));
    }
    if (spaceArrival_) {
        auto s=object();put(s,"owner",num(spaceArrival_->owner));
        put(s,"year",spaceArrival_->year<0 ? num(double(spaceArrival_->year)) : scrp::Json::uint64Value(uint64_t(spaceArrival_->year)));
        put(s,"pending",boolean(spaceArrival_->pending));put(s,"resume_owners",boolean(spaceArrival_->resumeOwners));
        put(s,"continued",boolean(continuedAfterLimit_));put(root,"space_arrival",std::move(s));
    }
    if (!surpriseAttacks_.empty()) {
        auto plans=array();
        for (const auto& [owner,ready]:surpriseAttacks_) {
            auto plan=array();plan.array={num(owner),boolean(ready)};plans.array.push_back(std::move(plan));
        }
        put(root,"surprise_attacks",std::move(plans));
    }
    if (!nuclearWarnings_.empty()) {
        auto owners=array();for (int owner:nuclearWarnings_) owners.array.push_back(num(owner));
        put(root,"nuclear_warnings",std::move(owners));
    }
    if (!dosRivalTreaties_.empty()) {
        auto rows=array();
        for (const auto& [owner,flags]:dosRivalTreaties_) {
            auto row=array();row.array={num(owner),num(flags)};rows.array.push_back(std::move(row));
        }
        put(root,"dos_rival_treaties",std::move(rows));
    }
    if (!pairContacts_.empty()) {
        auto rows=array();
        for (const auto& entry:pairContacts_) {
            auto row=array();row.array={num(entry.first.first),num(entry.first.second),boolean(entry.second.recent)};
            rows.array.push_back(std::move(row));
        }
        put(root,"rival_contacts",std::move(rows));
    }
    if (!contacts_.empty()) {
        auto contacts=array();for (const auto& entry:contacts_) {
            auto contact=object();put(contact,"owner",num(entry.first));
            put(contact,"turn",scrp::Json::uint64Value(entry.second.turn));put(contact,"received",boolean(entry.second.received));
            if(entry.second.defer) put(contact,"defer_turns",scrp::Json::uint64Value(entry.second.defer));
            contacts.array.push_back(std::move(contact));
        }
        put(root,"diplomatic_contacts",std::move(contacts));
    }
    if (audience_.owner>=0) {
        auto pending=object();put(pending,"owner",num(audience_.owner));put(pending,"received",boolean(audience_.received));
        if (audience_.diplomatVisit) put(pending,"diplomat_visit",boolean(true));
        if (audience_.exchangePayment) put(pending,"exchange_payment",text(*audience_.exchangePayment));
        if (audience_.offer=="cancel_pact" && audience_.pactDemand) put(pending,"pact_demand",boolean(true));
        if (audience_.waiveTribute) put(pending,"waive_tribute",boolean(*audience_.waiveTribute));
        if(!audience_.offer.empty()) put(pending,"offer",text(audience_.offer));
        if(audience_.target>=0) put(pending,"target",num(audience_.target));
        if(audience_.gold) put(pending,"gold",scrp::Json::uint64Value(audience_.gold));
        put(root,"audience",std::move(pending));
    }
    if(sightProbe_) put(root,"sight_probe",scrp::Json::uint64Value(sightProbe_));
    if(turnPending()) {
        auto phase=object();put(phase,"stage",num(int(pendingTurn_.stage)));put(phase,"cursor",scrp::Json::uint64Value(pendingTurn_.cursor));
        if (pendingTurn_.owner>=0) put(phase,"owner_slot",num(pendingTurn_.owner));
        if (pendingTurn_.part!=RoundPart::Legacy)
            put(phase,"round_part",text(pendingTurn_.part==RoundPart::BeforeInput ? "before_input" : "after_input"));
        put(phase,"started",boolean(pendingTurn_.started));put(phase,"threat",boolean(pendingTurn_.threat));auto order=array(),visited=array(),postures=array(),events=array();
        for(const auto id:pendingTurn_.order) order.array.push_back(scrp::Json::uint64Value(id));
        for(const auto cell:pendingTurn_.visited) visited.array.push_back(scrp::Json::uint64Value(cell));
        for(const auto& entry:pendingTurn_.postures) {
            auto row=array();row.array={num(entry.first.first),scrp::Json::uint64Value(entry.first.second),num(entry.second)};postures.array.push_back(std::move(row));
        }
        for (const auto& event:turnEvents_) events.array.push_back(encodeEvent(event));
        put(phase,"order",std::move(order));put(phase,"visited",std::move(visited));put(phase,"postures",std::move(postures));put(phase,"events",std::move(events));
        put(root,"pending_turn",std::move(phase));
    }
    if (!peaceTreaties_.empty()) {
        auto treaties=array();
        for (const auto& [pair,alliance]:peaceTreaties_) {
            auto entry=array();entry.array={num(pair.first),num(pair.second)};
            if (alliance) entry.array.push_back(boolean(true));
            treaties.array.push_back(std::move(entry));
        }
        put(root,"peace_treaties",std::move(treaties));
    }
    auto knowledge=object(),known=array(),rates=array();
    if (researchDecision_) put(knowledge,"choice_pending",boolean(true));
    if (scienceResumeSlot_) {
        auto phase=object(),grown=array();
        put(phase,"next_slot",scrp::Json::uint64Value(*scienceResumeSlot_));
        put(phase,"advice",text(scienceRecommendation_));
        for (const auto id:growingDuringResearch_) grown.array.push_back(scrp::Json::uint64Value(id));
        put(phase,"grown",std::move(grown));put(knowledge,"city_phase",std::move(phase));
    }
    for (const auto& id:known_) known.array.push_back(text(id));
    for (const auto rate:tradeRates_) rates.array.push_back(num(rate));
    put(knowledge,"known",std::move(known));put(knowledge,"target",text(researchTarget_));put(root,"knowledge",std::move(knowledge));put(root,"trade_rates",std::move(rates));
    put(root, "seed", num(seed_)); put(root, "next_id", scrp::Json::uint64Value(nextId_));
    auto tiles = array();
    for (const auto& t : tiles_) {
        auto node=array();node.array={text(rules_.terrains[t.terrain].id),num(t.explored ? 1 : 0),
            num(t.road ? 1 : 0),num(t.irrigation ? 1 : 0),num(t.mine ? 1 : 0),num(t.pollution ? 1 : 0),num(t.railroad ? 1 : 0),num(t.fortress ? 1 : 0)};
        if (campaignTurns_ && t.explored && !t.visible && t.lastSeenImprovements!=t.improvementFlags())
            node.array.push_back(num(t.lastSeenImprovements));
        tiles.array.push_back(std::move(node));
    }
    put(root, "tiles", std::move(tiles));
    auto bends=array();
    for (size_t i=0;i<tiles_.size();++i) if (tiles_[i].alternateRiver) bends.array.push_back(num(i));
    if (!bends.array.empty()) put(root,"river_bends",std::move(bends));
    auto units = array();
    if (!huts_.empty()) {
        auto huts=array();for (size_t i:huts_) huts.array.push_back(scrp::Json::uint64Value(i));
        put(root,"tribal_huts",std::move(huts));
        auto reduced=array();for (size_t i:reducedHutSites_) reduced.array.push_back(scrp::Json::uint64Value(i));
        put(root,"reduced_hut_sites",std::move(reduced));
    }
    if (pendingTribe_) put(root,"pending_tribe",scrp::Json::uint64Value(pendingTribe_));
    for (const auto& u : units_) {
        auto node = object(); put(node, "id", scrp::Json::uint64Value(u.id)); put(node, "type", text(rules_.units[u.type].id));
        put(node,"roster_slot",scrp::Json::uint64Value(u.rosterSlot));
        if (u.stackOrder) put(node,"stack_order",scrp::Json::uint64Value(u.stackOrder));
        if (u.cityReserve && u.activity==Activity::Fortified) put(node,"city_reserve",num(1));
        put(node, "x", num(u.x)); put(node, "y", num(u.y)); put(node, "moves", num(u.moves));
        put(node,"veteran",num(u.veteran ? 1 : 0));put(node,"fuel",num(u.fuel));put(node,"owner",num(u.owner));put(node,"transport",scrp::Json::uint64Value(u.transport));
        if (u.settlementHeading>=0) put(node,"settlement_heading",num(u.settlementHeading));
        if (u.landHeading>=0) put(node,"land_heading",num(u.landHeading));
        if(u.landTargetX>=0) {
            auto target=object();put(target,"x",num(u.landTargetX));put(target,"y",num(u.landTargetY));
            if (u.landTargetOwner>=0) put(target,"owner",num(u.landTargetOwner));
            if (u.landFieldTarget) put(target,"field",boolean(true));
            if (u.portTarget) put(target,"embark",boolean(true));
            put(node,"land_destination",std::move(target));
        }
        if (u.voyage) {
            auto order=object();const auto& v=*u.voyage;
            put(order,"stage",text(v.stage==VoyageStage::Pickup ? "pickup" : v.stage==VoyageStage::Crossing ? "crossing" : "landing"));
            put(order,"x",num(v.x));put(order,"y",num(v.y));
            if (v.requestPosture) put(order,"request_posture",num(*v.requestPosture));
            put(node,"voyage",std::move(order));
        }
        if (u.navalStation) {
            auto station=object();put(station,"x",num(u.navalStation->first));put(station,"y",num(u.navalStation->second));
            put(node,"naval_station",std::move(station));
        }
        if (u.followingReport) put(node,"following_report",boolean(true));
        if (u.patrolStation) {
            auto station=object();put(station,"x",num(u.patrolStation->first));put(station,"y",num(u.patrolStation->second));
            put(node,"patrol_station",std::move(station));
        }
        if (u.patrolHeading>=0) put(node,"patrol_heading",num(u.patrolHeading));
        if (rules_.coastalSight.enabled) {
            auto observers=array();for (int owner:u.seenBy) observers.array.push_back(num(owner));
            put(node,"seen_by",std::move(observers));
        }
        if (u.goTo) {auto target=object();put(target,"x",num(u.goTo->first));put(target,"y",num(u.goTo->second));put(node,"goto_destination",std::move(target));}
        if (u.returningToBase) put(node,"return_to_base",boolean(true));
        if (u.fuelCharged) put(node,"flight_fuel_charged",boolean(true));
        if (u.triremeChecked) put(node,"trireme_checked",boolean(true));
        put(node, "activity", text(u.activity == Activity::Sentry ? "sentry" : u.activity == Activity::Fortified ? "fortified" : u.activity==Activity::Fortifying ? "fortifying" : u.activity==Activity::Working ? "working" : "active"));
        if (u.activity==Activity::Working) {
            auto task=object();put(task,"kind",text(workName(u.work)));put(task,"remaining",scrp::Json::uint64Value(u.workRemaining));
            put(task,"terrain",text(rules_.terrains[size_t(u.workTerrain)].id));put(node,"work",std::move(task));
        }
        units.array.push_back(std::move(node));
        put(units.array.back(),"home",scrp::Json::uint64Value(u.home));
    }
    put(root, "units", std::move(units)); auto cities = array();
    for (const auto& c : cities_) {
        auto node = object(); put(node, "id", scrp::Json::uint64Value(c.id)); put(node, "x", num(c.x)); put(node, "y", num(c.y));
        put(node, "population", scrp::Json::uint64Value(c.population)); put(node, "name", text(c.name));
        put(node,"planning_slot",scrp::Json::uint64Value(c.planningSlot));
        J walls; walls.type = J::Type::Bool; walls.boolean = c.walls; put(node, "walls", walls); cities.array.push_back(std::move(node));
        auto& saved = cities.array.back();
        put(saved,"food",scrp::Json::uint64Value(c.food)); put(saved,"shields",scrp::Json::uint64Value(c.shields)); put(saved,"production",text(c.production));
        put(saved,"food_deficit",scrp::Json::uint64Value(c.foodDeficit));
        if (c.autoProduction) {J automatic;automatic.type=J::Type::Bool;automatic.boolean=true;put(saved,"auto_production",std::move(automatic));}
        J inherited;inherited.type=J::Type::Bool;inherited.boolean=c.inheritedProduction;put(saved,"inherited_production",inherited);
        put(saved,"owner",num(c.owner));put(saved,"sold_turn",scrp::Json::uint64Value(c.soldTurn));put(saved,"disorder_turns",scrp::Json::uint64Value(c.disorderTurns));
        if (c.lastSeenPopulation) put(saved,"last_seen_population",scrp::Json::uint64Value(*c.lastSeenPopulation));
        if (c.technologyStolen) put(saved,"technology_stolen",boolean(true));
        if (c.lastLocalTrade) put(saved,"local_trade",scrp::Json::uint64Value(*c.lastLocalTrade));
        if (!c.tradeRoutes.empty()) {
            auto routes=array();for (const auto id:c.tradeRoutes) routes.array.push_back(scrp::Json::uint64Value(id));
            put(saved,"trade_routes",std::move(routes));
        }
        J sale; sale.type=J::Type::Bool;sale.boolean=c.hasSoldBuilding;put(saved,"has_sold_building",sale);
        auto buildings=array();for (const auto& id:c.buildings) buildings.array.push_back(text(id));put(saved,"buildings",std::move(buildings));
        if (c.celebrating) put(saved,"celebrating",boolean(true));
        auto labor=object(),workers=array(),specialists=array();put(labor,"mode",text(c.manualWorkers ? "manual" : "automatic"));
        for (const auto& p:c.workers) if (workable(c,p.first,p.second)) { auto coordinate=array();coordinate.array={num(p.first),num(p.second)};workers.array.push_back(std::move(coordinate)); }
        for (const auto& p:c.specialistRoles) { auto entry=object();put(entry,"index",scrp::Json::uint64Value(p.first));put(entry,"type",text(specialistName(p.second)));specialists.array.push_back(std::move(entry)); }
        if (!c.manualWorkers && workers.size()) {put(labor,"retained_tiles",std::move(workers));workers=array();}
        put(labor,"tiles",std::move(workers));put(labor,"specialists",std::move(specialists));put(saved,"labor",std::move(labor));
    }
    put(root, "cities", std::move(cities));writeReplacementState(root);
    if (yearLimitTurn_) {
        auto boundary=object();put(boundary,"turn",scrp::Json::uint64Value(*yearLimitTurn_));
        if (deadlinePending_) put(boundary,"pending",boolean(true));
        if (deadlineResumeOwners_) put(boundary,"resume_owners",boolean(true));
        put(boundary,"continued",boolean(continuedAfterLimit_));put(root,"year_limit",std::move(boundary));
    }
    if (rules_.civilizationScore.enabled) {
        put(root,"peace_turns",scrp::Json::uint64Value(peaceTurns_));
        if (recordedScore_) {
            const auto& s=*recordedScore_;auto saved=object();
            put(saved,"citizens",scrp::Json::uint64Value(s.citizens));put(saved,"wonders",scrp::Json::uint64Value(s.wonders));
            put(saved,"pollution",scrp::Json::uint64Value(s.pollution));put(saved,"future",scrp::Json::uint64Value(s.future));
            put(saved,"peace_turns",scrp::Json::uint64Value(s.peaceTurns));
            put(saved,"ship_population",scrp::Json::uint64Value(s.shipPopulation));put(saved,"ship_success",num(s.shipSuccess));
            put(root,"civilization_score",std::move(saved));
        } else if (continuedAfterLimit_) {
            // An already continued pre-score save has no recoverable first result.
            put(root,"civilization_score",J{});
        }
    }
    if(gameOver()) {auto result=object();put(result,"kind",text(outcomeName()));put(result,"turn",scrp::Json::uint64Value(turn_));put(root,"outcome",std::move(result));}
    if (rules_.powerStandings.enabled && rules_.generation.native) {
        auto ranks = array();
        for (int rank : powerRankings_) ranks.array.push_back(num(rank));
        put(root, "power_rankings", std::move(ranks));
        auto samples=array();
        for (const auto& [index,values]:powerHistory_) {
            auto row=array();
            row.array.push_back(num(index));
            for (auto value:values) row.array.push_back(num(value));
            samples.array.push_back(std::move(row));
        }
        put(root,"power_history",std::move(samples));
    }
    return root;
}
std::optional<int64_t> Game::savedYear(const scrp::JsonValue& value) {
    if (value.type==J::Type::Number && value.number>=INT32_MIN && value.number<0 && std::floor(value.number)==value.number)
        return int64_t(value.number);
    uint64_t year=0;
    if (scrp::Json::readUInt64(value,year) && year && year<=INT64_MAX) return int64_t(year);
    return {};
}

bool Game::restore(const scrp::JsonValue& root, std::string& error) {
    try {
        Game next(rules_, limits_);
        if (root.contains("palace_awards") && !scrp::Json::readUInt64(root["palace_awards"],next.palaceAwards_))
            throw std::runtime_error("Invalid saved palace awards");
        if (root.contains("fame_id")) {
            next.fameId_=root["fame_id"].asString();
            if (!validFameId(next.fameId_)) throw std::runtime_error("Invalid saved Hall of Fame campaign");
        } else next.fameId_=fameId_.empty() ? newFameId() : fameId_;
        const int saveVersion=integer(root,"schema_version",1,3);
        if (saveVersion>=2 && !root.contains("setup")) throw std::runtime_error("Missing saved setup");
        auto savedRules=root["rules"];
        auto inheritAfter=[](J& saved,const J& installed,const char* key,const char* predecessor) {
            if (saved.contains(key) || !installed.contains(key)) return;
            const auto at=std::find_if(saved.object.begin(),saved.object.end(),[&](const auto& p){return p.first==predecessor;});
            if (at!=saved.object.end()) saved.object.emplace(std::next(at),key,installed[key]);
        };
        for (auto& item:savedRules.object) {
            if (item.first=="cities") for (auto& section:item.second.object) if (section.first=="economy")
                inheritAfter(section.second,rules_.source["cities"]["economy"],"productive_specialist_slots","population_per_step");
            if (item.first=="civilizations") for (auto& civ:item.second.array) {
                const auto i=rules_.civilization(civ["id"].str);
                if (i>=0) inheritAfter(civ,rules_.source["civilizations"].at(size_t(i)),"personality","leader");
            }
            if (item.first=="generator") for (auto& mode:item.second.object) if (mode.first=="civ1")
                for (auto& section:mode.second.object) if (section.first=="finalization")
                    inheritAfter(section.second,rules_.source["generator"]["civ1"]["finalization"],"ranked_land_regions","search_attempts");
            if (item.first=="special_missions") {
                inheritAfter(item.second,rules_.source["special_missions"],"sabotage_targets","sabotage_rolls");
                inheritAfter(item.second,rules_.source["special_missions"],"goods","delivery_divisor");
            }
            if (item.first=="buildings" && !root["rules"]["special_missions"].contains("sabotage_targets"))
                for (auto& building:item.second.array) if (building["id"].str=="lighthouse")
                    for (auto& entry:building.object) if (entry.first=="effects")
                        for (auto& value:entry.second.object) if (value.first=="safe_triremes" && value.second.asInt()==1) {
                            const auto i=rules_.building("lighthouse");
                            if (i>=0 && rules_.source["buildings"].at(size_t(i))["effects"]["safe_triremes"].asInt()==0) value.second=num(0);
                        }
            if (item.first=="tribal_huts" && !item.second.contains("site_influence_radius") && rules_.source["tribal_huts"].contains("site_influence_radius"))
                put(item.second,"site_influence_radius",rules_.source["tribal_huts"]["site_influence_radius"]);
            if (item.first=="cities") for (auto& section:item.second.object)
                if (section.first=="economy") for (const auto* key:{"founding_defenders","settler_join_limit"})
                    if (!section.second.contains(key) && rules_.source["cities"]["economy"].contains(key))
                        put(section.second,key,rules_.source["cities"]["economy"][key]);
            if (item.first=="rival_expansion" && !item.second.contains("engineering") && rules_.source["rival_expansion"].contains("engineering"))
                put(item.second,"engineering",rules_.source["rival_expansion"]["engineering"]);
            if (item.first=="terrains") for (auto& terrain:item.second.array) {
                const int index=rules_.terrain(terrain["id"].asString());
                if (index<0) continue;
                const auto& installed=rules_.source["terrains"].at(size_t(index));
                if (!root["rules"]["world"].contains("resource_pattern") && !terrain.contains("resource") && installed.contains("resource")) {
                    if (terrain.contains("special_shields") && !sameRules(terrain["special_shields"],installed["resource"]["yield"]["shields"]))
                        throw std::runtime_error("Incompatible saved resource yield");
                    eraseField(terrain,"special_shields");put(terrain,"resource",installed["resource"]);
                }
                for (const char* key:{"special_shields","shield_mask_excludes"})
                    if (!terrain.contains(key) && installed.contains(key)) put(terrain,key,installed[key]);
            }
        }
        for (auto& field:savedRules.object) if (field.first=="movement") {
            const auto& installed=rules_.source["movement"];
            for (const char* key:{"improved_human_routes","improved_rival_routes","dos_improved_rival_routes"})
                if (!field.second.contains(key) && installed.contains(key)) put(field.second,key,installed[key]);
        }
        for (auto& field:savedRules.object) if (field.first=="buildings") for (auto& building:field.second.array) {
            const auto id=building["id"].asString();const auto index=rules_.building(id);
            if ((id=="temple" || id=="cathedral") && !building.contains("content_requires_knowledge") && index>=0 &&
                rules_.source["buildings"].at(size_t(index)).contains("content_requires_knowledge")) {
                J required;required.type=J::Type::Bool;required.boolean=true;put(building,"content_requires_knowledge",std::move(required));
            }
        }
        for (auto& field:savedRules.object) if (field.first=="policies" && !field.second.contains("rival_initial_content") && rules_.source["policies"].contains("rival_initial_content"))
            put(field.second,"rival_initial_content",num(3));
        if (!savedRules.contains("competition") && rules_.source.contains("competition"))
            savedRules.object.emplace_back("competition",rules_.source["competition"]);
        if (!savedRules.contains("starting_bonuses") && rules_.source.contains("starting_bonuses"))
            savedRules.object.emplace_back("starting_bonuses",rules_.source["starting_bonuses"]);
        if (!savedRules.contains("rival_opening") && rules_.source.contains("rival_opening"))
            savedRules.object.emplace_back("rival_opening",rules_.source["rival_opening"]);
        if (!savedRules.contains("city_growth") && rules_.source.contains("city_growth"))
            savedRules.object.emplace_back("city_growth",rules_.source["city_growth"]);
        if (!savedRules.contains("rival_production") && rules_.source.contains("rival_production"))
            savedRules.object.emplace_back("rival_production",rules_.source["rival_production"]);
        if (!savedRules.contains("rival_selection") && rules_.source.contains("rival_selection"))
            savedRules.object.emplace_back("rival_selection",rules_.source["rival_selection"]);
        if (!savedRules.contains("rival_strategy") && rules_.source.contains("rival_strategy"))
            savedRules.object.emplace_back("rival_strategy",rules_.source["rival_strategy"]);
        if (!savedRules.contains("rival_extended_selection") && rules_.source.contains("rival_extended_selection"))
            savedRules.object.emplace_back("rival_extended_selection",rules_.source["rival_extended_selection"]);
        if (!savedRules.contains("rival_finances") && rules_.source.contains("rival_finances"))
            savedRules.object.emplace_back("rival_finances",rules_.source["rival_finances"]);
        if (!savedRules.contains("production_purchase") && rules_.source.contains("production_purchase"))
            savedRules.object.emplace_back("production_purchase",rules_.source["production_purchase"]);
        if (!savedRules.contains("finance_policy") && rules_.source.contains("finance_policy"))
            savedRules.object.emplace_back("finance_policy",rules_.source["finance_policy"]);
        for (auto& field:savedRules.object) if (field.first=="finance_policy") {
            const auto& policy=rules_.source["finance_policy"];
            if (policy.contains("legacy_science_bias") && !field.second.contains("legacy_science_bias")) {
                // Repair only the identified old table; never replace custom policy values.
                if (sameRules(field.second["science_bias"],policy["legacy_science_bias"]))
                    for (auto& option:field.second.object) if (option.first=="science_bias") option.second=policy["science_bias"];
                field.second.object.emplace_back("legacy_science_bias",policy["legacy_science_bias"]);
            }
        }
        if (!savedRules.contains("rival_research") && rules_.source.contains("rival_research"))
            savedRules.object.emplace_back("rival_research",rules_.source["rival_research"]);
        if (!savedRules.contains("building_sale") && rules_.source.contains("building_sale"))
            savedRules.object.emplace_back("building_sale",rules_.source["building_sale"]);
        if (!savedRules.contains("rival_expansion") && rules_.source.contains("rival_expansion"))
            savedRules.object.emplace_back("rival_expansion",rules_.source["rival_expansion"]);
        if (!savedRules.contains("rival_land") && rules_.source.contains("rival_land"))
            savedRules.object.emplace_back("rival_land",rules_.source["rival_land"]);
        if (rules_.source["rival_land"].contains("palace_reduction"))
            for (auto& section:savedRules.object) if (section.first=="rival_land" && !section.second.contains("palace_reduction"))
                for (auto& key:section.second.object) if (key.first=="walls_reduction") key.first="palace_reduction";
        if(savedRules["rival_land"].isObject() && !savedRules["rival_land"].contains("local_navigation") && rules_.source["rival_land"].contains("local_navigation"))
            for(auto& item:savedRules.object) if(item.first=="rival_land") item.second.object.emplace_back("local_navigation",rules_.source["rival_land"]["local_navigation"]);
        if(rules_.source["rival_land"]["local_navigation"].contains("stack_weight"))
            for(auto& item:savedRules.object) if(item.first=="rival_land") for(auto& nav:item.second.object) if(nav.first=="local_navigation" && !nav.second.contains("stack_weight"))
                for(auto& weight:nav.second.object) if(weight.first=="defense_weight") weight.first="stack_weight";
        for (auto& block:savedRules.object) if (block.first=="rival_land")
            for (auto& nav:block.second.object) if (nav.first=="local_navigation")
                for (const char* key:{"sector_size","sector_link_budget","sector_entry_budget"}) {
                    const auto& installed=rules_.source["rival_land"]["local_navigation"];
                    if (!nav.second.contains(key) && installed.contains(key)) put(nav.second,key,installed[key]);
                }
        if (!savedRules.contains("rival_attacks") && rules_.source.contains("rival_attacks"))
            savedRules.object.emplace_back("rival_attacks",rules_.source["rival_attacks"]);
        if (!savedRules.contains("diplomacy") && rules_.source.contains("diplomacy"))
            savedRules.object.emplace_back("diplomacy",rules_.source["diplomacy"]);
        if (!savedRules.contains("government_transition") && rules_.source.contains("government_transition"))
            savedRules.object.emplace_back("government_transition",rules_.source["government_transition"]);
        if (!savedRules.contains("peace_meetings") && rules_.source.contains("peace_meetings"))
            savedRules.object.emplace_back("peace_meetings",rules_.source["peace_meetings"]);
        if (!savedRules.contains("contact_scheduling") && rules_.source.contains("contact_scheduling"))
            savedRules.object.emplace_back("contact_scheduling",rules_.source["contact_scheduling"]);
        if (!savedRules.contains("rival_occupation") && rules_.source.contains("rival_occupation"))
            savedRules.object.emplace_back("rival_occupation",rules_.source["rival_occupation"]);
        if(!savedRules.contains("rival_missions") && rules_.source.contains("rival_missions")) savedRules.object.emplace_back("rival_missions",rules_.source["rival_missions"]);
        for (auto& section:savedRules.object) if (section.first=="rival_missions") {
            const auto& installed=rules_.source["rival_missions"];
            auto& saved=section.second.object;
            for (const auto& setting:installed.object) {
                if (section.second.contains(setting.first.c_str()) || (setting.first!="reinforcement_priority" && setting.first!="escort_distance" &&
                    setting.first!="escort_priority" && setting.first!="lone_city_priority" && setting.first!="settlement_sites")) continue;
                // The save signature preserves JSON member order, including in modded rules.
                auto place=saved.begin();
                for (const auto& earlier:installed.object) {
                    if (earlier.first==setting.first) break;
                    if (place!=saved.end() && earlier.first==place->first) ++place;
                }
                saved.insert(place,setting);
            }
        }
        if(!savedRules.contains("rival_elimination") && rules_.source.contains("rival_elimination")) savedRules.object.emplace_back("rival_elimination",rules_.source["rival_elimination"]);
        if(!savedRules.contains("replacement_knowledge") && rules_.source.contains("replacement_knowledge")) savedRules.object.emplace_back("replacement_knowledge",rules_.source["replacement_knowledge"]);
        if(!savedRules.contains("replacement_search") && rules_.source.contains("replacement_search")) savedRules.object.emplace_back("replacement_search",rules_.source["replacement_search"]);
        if(!savedRules.contains("civilization_lifecycle") && rules_.source.contains("civilization_lifecycle")) savedRules.object.emplace_back("civilization_lifecycle",rules_.source["civilization_lifecycle"]);
        if(!savedRules.contains("power_standings") && rules_.source.contains("power_standings")) savedRules.object.emplace_back("power_standings",rules_.source["power_standings"]);
        for (auto& field:savedRules.object) {
            if (field.first=="power_standings" && field.second.isObject() && !field.second.contains("graph") &&
                rules_.source["power_standings"].contains("graph"))
                field.second.object.emplace_back("graph",rules_.source["power_standings"]["graph"]);
        }
        if(!savedRules.contains("civil_war_planning") && rules_.source.contains("civil_war_planning")) savedRules.object.emplace_back("civil_war_planning",rules_.source["civil_war_planning"]);
        if (!savedRules.contains("city_management") && rules_.source.contains("city_management")) {
            put(savedRules,"city_management",rules_.source["city_management"]);
            for (auto& prop:savedRules.object) if (prop.first=="buildings") for (auto& b:prop.second.array) {
                const auto index=rules_.building(b["id"].asString());if (index<0) continue;
                const auto& updated=rules_.source["buildings"].at(size_t(index));
                if (updated.contains("prerequisites_require_knowledge") && !b.contains("prerequisites_require_knowledge"))
                    put(b,"prerequisites_require_knowledge",updated["prerequisites_require_knowledge"]);
                if (b["category"].str=="spaceship" && b["enabled"].type==J::Type::Bool && !b["enabled"].boolean)
                    for (auto& field:b.object) if (field.first=="enabled") field.second=updated["enabled"];
                if (updated.contains("blocked_by_buildings") && !b.contains("blocked_by_buildings"))
                    put(b,"blocked_by_buildings",updated["blocked_by_buildings"]);
                if (b["id"].asString()=="power_plant" && b["requires_buildings"].isArray() && !b["requires_buildings"].size())
                    for (auto& field:b.object) if (field.first=="requires_buildings") field.second=updated["requires_buildings"];
            }
        }
        if(!savedRules.contains("civil_war") && rules_.source.contains("civil_war")) savedRules.object.emplace_back("civil_war",rules_.source["civil_war"]);
        if(!savedRules.contains("conquest_victory") && rules_.source.contains("conquest_victory")) savedRules.object.emplace_back("conquest_victory",rules_.source["conquest_victory"]);
        if(!savedRules.contains("retirement") && rules_.source.contains("retirement")) savedRules.object.emplace_back("retirement",rules_.source["retirement"]);
        if(!savedRules.contains("civilization_score") && rules_.source.contains("civilization_score")) savedRules.object.emplace_back("civilization_score",rules_.source["civilization_score"]);
        if(!savedRules.contains("rival_transport") && rules_.source.contains("rival_transport")) savedRules.object.emplace_back("rival_transport",rules_.source["rival_transport"]);
        if(!savedRules.contains("rival_fleet") && rules_.source.contains("rival_fleet")) savedRules.object.emplace_back("rival_fleet",rules_.source["rival_fleet"]);
        if(!savedRules.contains("air_campaign") && rules_.source.contains("air_campaign")) savedRules.object.emplace_back("air_campaign",rules_.source["air_campaign"]);
        if(!savedRules.contains("naval_patrol") && rules_.source.contains("naval_patrol")) savedRules.object.emplace_back("naval_patrol",rules_.source["naval_patrol"]);
        if(!savedRules.contains("coastal_sight") && rules_.source.contains("coastal_sight")) savedRules.object.emplace_back("coastal_sight",rules_.source["coastal_sight"]);
        if(!savedRules.contains("special_missions") && rules_.source.contains("special_missions")) put(savedRules,"special_missions",rules_.source["special_missions"]);
        if(!savedRules.contains("campaign_difficulty") && rules_.source.contains("campaign_difficulty")) put(savedRules,"campaign_difficulty",rules_.source["campaign_difficulty"]);
        if(!savedRules.contains("climate_events") && rules_.source.contains("climate_events")) put(savedRules,"climate_events",rules_.source["climate_events"]);
        if(!savedRules.contains("tribal_huts") && rules_.source.contains("tribal_huts")) put(savedRules,"tribal_huts",rules_.source["tribal_huts"]);
        if(!savedRules.contains("barbarian_raids") && rules_.source.contains("barbarian_raids")) put(savedRules,"barbarian_raids",rules_.source["barbarian_raids"]);
        for (auto& entry:savedRules.object) if (entry.first=="coastal_sight" && entry.second.isObject() &&
            !entry.second.contains("stack_visit_limit") && rules_.source["coastal_sight"].contains("stack_visit_limit"))
            entry.second.object.emplace_back("stack_visit_limit",rules_.source["coastal_sight"]["stack_visit_limit"]);
        if (!savedRules.contains("rival_space_program") && rules_.source.contains("rival_space_program"))
            put(savedRules,"rival_space_program",rules_.source["rival_space_program"]);
        if (!savedRules.contains("city_disasters") && rules_.source.contains("city_disasters")) put(savedRules,"city_disasters",rules_.source["city_disasters"]);
        if (!savedRules.contains("rival_council") && rules_.source.contains("rival_council"))
            put(savedRules,"rival_council",rules_.source["rival_council"]);
        if (!savedRules["barbarian_raids"].contains("sack_attack_max") && rules_.source["barbarian_raids"].contains("sack_attack_max")) {
            auto previous=rules_.source["barbarian_raids"];eraseField(previous,"sack_attack_max");
            if (sameRules(savedRules["barbarian_raids"],previous))
                for (auto& field:savedRules.object) if (field.first=="barbarian_raids") field.second=rules_.source["barbarian_raids"];
        }
        // Finalization changes new worlds only; older saved tiles and RNG remain authoritative.
        if (!savedRules["generator"]["civ1"].contains("finalization")) {
            auto previous=rules_.source["generator"];
            for (auto& f:previous.object) if (f.first=="civ1") eraseField(f.second,"finalization");
            if (sameRules(savedRules["generator"],previous))
                for (auto& f:savedRules.object) if (f.first=="generator") f.second=rules_.source["generator"];
        }
        if (!savedRules["generator"].contains("algorithm") &&
            sameRules(savedRules["generator"],beforeWorldGeneration(rules_.source)["generator"])) {
            for (auto& field:savedRules.object) if (field.first=="generator") field.second=rules_.source["generator"];
        }
        for (auto& section:savedRules.object) {
            const auto& installed=rules_.source["world"];
            if (section.first=="world" && !section.second.contains("resource_pattern") && installed.contains("resource_pattern"))
                put(section.second,"resource_pattern",installed["resource_pattern"]);
            if (section.first=="cities") for (auto& cityField:section.second.object) if (cityField.first=="economy") {
                auto& econ=cityField.second;const auto& current=rules_.source["cities"]["economy"];
                if (!econ.contains("celebration") && current.contains("celebration")) {
                    for (auto& v:econ.object) if (v.first=="center_minimum" &&
                        v.second["food"].asInt()==2 && v.second["shields"].asInt()==1 && v.second["trade"].asInt()==1 &&
                        current["center_minimum"]["food"].asInt()==0 && current["center_minimum"]["shields"].asInt()==0 && current["center_minimum"]["trade"].asInt()==0)
                        v.second=current["center_minimum"];
                    put(econ,"celebration",current["celebration"]);
                }
            }
        }
        bool legacy=false,oldWorkers=false,oldResearch=false;
        if (!sameRules(savedRules,rules_.source)) {
            const auto preResearch=beforeResearch(rules_.source);
            const auto oldRules=beforeWorkers(preResearch);
            oldResearch=!root["rules"].contains("technologies") && sameRules(savedRules,preResearch);
            legacy=!root["rules"].contains("improvements") && sameRules(savedRules,beforeImprovements(oldRules));
            oldWorkers=!root["rules"]["cities"]["economy"].contains("specialists") && sameRules(savedRules,oldRules);
            const bool oldCombat=!root["rules"].contains("combat") && sameRules(savedRules,beforeCombat(rules_.source));
            const bool oldCapture=!root["rules"].contains("capture") && sameRules(savedRules,beforeCapture(rules_.source));
            const bool oldEngineering=!root["rules"]["improvements"].contains("bridge_terrains") && sameRules(savedRules,beforeEngineering(rules_.source));
            const bool oldPillage=!root["rules"]["improvements"].contains("pillage_priority") && sameRules(savedRules,beforePillage(rules_.source));
            const bool oldWorkSpeed=sameRules(savedRules,beforeWorkSpeed(rules_.source));
            const bool oldRoadContinuation=sameRules(savedRules,beforeRoadContinuation(rules_.source));
            const bool oldWorkRetarget=sameRules(savedRules,beforeWorkRetarget(rules_.source));
            if (!legacy && !oldWorkers && !oldResearch && !oldCombat && !oldCapture && !oldEngineering && !oldPillage && !oldWorkSpeed && !oldRoadContinuation && !oldWorkRetarget) throw std::runtime_error("Save uses a different ruleset");
        }
        next.known_={rules_.research.starting.begin(),rules_.research.starting.end()};next.tradeRates_=rules_.economy.tradeRates;
        next.civilization_=rules_.defaultCivilization;
        next.difficulty_=rules_.research.difficulty;
        next.government_=rules_.defaultGovernment;next.year_=rules_.startingYear;
        if (!legacy && !oldWorkers && !oldResearch) {
            if (root["civilization"].type!=J::Type::String || rules_.civilization(root["civilization"].str)<0) throw std::runtime_error("Invalid saved civilization");
            next.civilization_=root["civilization"].str;
            const auto& knowledge=root["knowledge"];
            if (!knowledge.isObject() || !knowledge["known"].isArray() || knowledge["target"].type!=J::Type::String)
                throw std::runtime_error("Invalid saved technology state");
            next.known_.clear();
            for (const auto& id:knowledge["known"].array)
                if (id.type!=J::Type::String || rules_.technology(id.str)<0 || !next.known_.insert(id.str).second)
                    throw std::runtime_error("Unknown or repeated saved technology");
            // Acquired advances need not include their research prerequisites.
            next.researchTarget_=knowledge["target"].str;
            if (knowledge.contains("choice_pending")) {
                if (knowledge["choice_pending"].type!=J::Type::Bool ||
                    (knowledge["choice_pending"].boolean && !next.researchTarget_.empty()))
                    throw std::runtime_error("Invalid research decision");
                next.researchDecision_=knowledge["choice_pending"].boolean;
            }
            if (!next.researchTarget_.empty() && !next.canResearch(next.researchTarget_)) throw std::runtime_error("Invalid saved research target");
            next.tradeRates_=savedTradeRates(root["trade_rates"]);
        } else if (root.contains("knowledge") || root.contains("trade_rates")) throw std::runtime_error("Technology state in a legacy save");
        next.leader_=rules_.civilizations[size_t(rules_.civilization(next.civilization_))].leader;
        if (root.contains("setup")) {
            const auto& setup=root["setup"];
            if (!setup.isObject() || setup["leader"].type!=J::Type::String) throw std::runtime_error("Invalid saved setup");
            next.difficulty_=integer(setup,"difficulty",0,4);
            next.leader_=setup["leader"].str;
            if (setup.contains("tribe")) {
                next.tribeName_=setup["tribe"].asString();
                if (!validTribeName(next.tribeName_)) throw std::runtime_error("Invalid saved tribe name");
            }
        }
        next.worldSettings_=rules_.generation.defaults;
        if (root["setup"].contains("world")) {
            const auto& world=root["setup"]["world"];
            auto& settings=next.worldSettings_;
            settings.width=integer(world,"width",8,INT32_MAX);settings.height=integer(world,"height",8,INT32_MAX);
            settings.landMass=integer(world,"land_mass",0,2);settings.temperature=integer(world,"temperature",0,2);
            settings.climate=integer(world,"climate",0,2);settings.age=integer(world,"age",0,2);
            if (world.contains("earth")) {
                if (world["earth"].type!=J::Type::Bool) throw std::runtime_error("Invalid saved Earth mode");
                settings.earth=world["earth"].boolean;
            }
        }
        worldDimensions(next.rules_,next.worldSettings_,limits_);
        next.competition_=1;next.participants_.clear();
        if (root["setup"].contains("competition") || root["setup"].contains("participants")) {
            const auto& setup=root["setup"];
            next.competition_=integer(setup,"competition",1,std::max(1,int(rules_.competition.slots.size())));
            if (!setup["participants"].isArray() || setup["participants"].size()>rules_.competition.slots.size())
                throw std::runtime_error("Invalid saved participants");
            std::set<int> owners,slots;std::set<std::string> civilizations;
            for (const auto& entry:setup["participants"].array) {
                StartingCivilization player;
                player.owner=integer(entry,"owner",0,int(rules_.civilizations.size())-1);
                player.slot=integer(entry,"slot",1,int(rules_.competition.slots.size()));
                player.x=integer(entry,"x",0,next.rules_.width-1);player.y=integer(entry,"y",0,next.rules_.height-1);
                player.civilization=entry["civilization"].asString();
                if (entry["civilization"].type!=J::Type::String || rules_.competition.slot(player.civilization)!=player.slot ||
                    (player.owner!=0 && player.owner!=player.slot) ||
                    (player.owner==0 && player.civilization!=next.civilization_) ||
                    !owners.insert(player.owner).second || !slots.insert(player.slot).second ||
                    !civilizations.insert(player.civilization).second)
                    throw std::runtime_error("Invalid saved civilization identity");
                next.participants_.push_back(std::move(player));
            }
            if ((!next.participants_.empty() && !owners.count(0)) || (next.competition_>1 && next.participants_.empty()))
                throw std::runtime_error("Missing human participant");
        }
        if (root["setup"].contains("campaign_turns")) {
            const auto& mode=root["setup"]["campaign_turns"];
            if (mode.type!=J::Type::Bool || !rules_.generation.native)
                throw std::runtime_error("Invalid saved campaign turn sequence");
            next.campaignTurns_=mode.boolean;
        } else next.campaignTurns_=next.rules_.generation.native && next.participant(0);
        if (!validLeaderName(next.leader_,limits_)) throw std::runtime_error("Invalid saved leader name");
        if (!scrp::Json::readUInt64(root["turn"], next.turn_) || !Limits::allows(limits_.turns, next.turn_) ||
            !scrp::Json::readUInt64(root["money"], next.money_) || !Limits::allows(limits_.money, next.money_) ||
            !scrp::Json::readUInt64(root["next_id"], next.nextId_) || next.nextId_ == 0)
            throw std::runtime_error("Invalid save counters or limits exceeded");
        next.populationCensus_.clear();
        if (root.contains("population_census")) {
            const auto& census=root["population_census"];
            if (!census.isArray()) throw std::runtime_error("Invalid population census");
            for (const auto& row:census.array) {
                uint64_t owner=0,population=0;
                if (!row.isArray() || row.size()!=2 || !scrp::Json::readUInt64(row.at(0),owner) || owner>=uint64_t(next.barbarianOwner()) ||
                    !scrp::Json::readUInt64(row.at(1),population) || !next.populationCensus_.emplace(int(owner),population).second)
                    throw std::runtime_error("Invalid population census entry");
            }
        }
        next.roundTreasury_=next.money_;
        if (root.contains("round_treasury") && !scrp::Json::readUInt64(root["round_treasury"],next.roundTreasury_))
            throw std::runtime_error("Invalid opening treasury");
        if (root.contains("military_losses")) {
            const auto& losses=root["military_losses"];
            if (!losses.isArray()) throw std::runtime_error("Invalid military losses");
            for (const auto& entry:losses.array) {
                int owner=integer(entry,"owner",0,next.barbarianOwner());
                int type=next.rules_.unit(entry["unit"].asString());
                uint64_t count;
                if (type<0 || !scrp::Json::readUInt64(entry["count"],count) || !count ||
                    !next.combatLosses_.emplace(std::make_pair(owner,type),count).second)
                    throw std::runtime_error("Invalid military loss counter");
            }
        }
        if (root.contains("palace_sections")) {
            const auto& sections=root["palace_sections"];
            if (!sections.isArray() || sections.size()!=initialPalace_.size()) throw std::runtime_error("Invalid palace sections");
            unsigned spent=0;
            for (size_t i=0;i<sections.size();++i) {
                const int top=i==0 || i==8 ? -1 : i<9 ? 4 : 3;
                const auto& part=sections.at(i);
                const int height=integer(part,"height",initialPalace_[i],top);
                if (initialPalace_[i]<0 && !height) throw std::runtime_error("Invalid unbuilt palace wing");
                next.palaceHeights_[i]=height;
                next.palaceStyles_[i]=integer(part,"style",0,i>=9 || height<=0 ? 0 : 2);
                spent+=unsigned(std::max(0,height));
            }
            if (spent>next.palaceAwards_) throw std::runtime_error("More palace extensions than awards");
        }
        if (root.contains("dos_tribe_flags")) {
            if (!next.campaignTurns_ || !rules_.generation.native) throw std::runtime_error("Invalid DOS roster");
            next.dosTribeFlags_=integer(root,"dos_tribe_flags",0,255);
        }
        if (root.contains("dos_barbarian_slot_active")) {
            const auto& bit=root["dos_barbarian_slot_active"];
            if (!next.dosTribeFlags_ || bit.type!=J::Type::Bool) throw std::runtime_error("Invalid DOS barbarian slot flag");
            next.barbarianSlotActive_=bit.boolean;
        }
        next.readCivilWars(root);
        if (root.contains("research") && !scrp::Json::readUInt64(root["research"],next.research_)) throw std::runtime_error("Invalid saved research counter");
        if (!Limits::allows(limits_.research,next.research_)) throw std::runtime_error("Saved research exceeds limits.json");
        const auto& seed = root["seed"];
        if (seed.type != J::Type::Number || !std::isfinite(seed.number) || std::floor(seed.number) != seed.number || seed.number < 0 || seed.number > UINT32_MAX)
            throw std::runtime_error("Invalid saved seed");
        next.seed_ = uint32_t(seed.number);
        next.randomCounter_=next.seed_;
        if (root.contains("climate_pressure")) next.climatePressure_=integer(root,"climate_pressure",0,99);
        if (root.contains("warming_events") && !scrp::Json::readUInt64(root["warming_events"],next.warmingEvents_)) throw std::runtime_error("Invalid saved warming count");
        if (root.contains("government")) {
            if (root["government"].type!=J::Type::String || rules_.government(root["government"].str)<0) throw std::runtime_error("Invalid saved government");
            next.government_=root["government"].str;
        }
        if (root.contains("government_transition")) {
            const auto& transition=root["government_transition"];
            const auto extra=transition.contains("overthrow");
            if (!transition.isObject() || transition.object.size()!=size_t(1+extra) ||
                (extra && (transition["overthrow"].type!=J::Type::Bool || transition["ready"].boolean)) ||
                transition["ready"].type!=J::Type::Bool || !rules_.governmentTransition.enabled || next.government_!=rules_.governmentTransition.anarchy)
                throw std::runtime_error("Invalid saved government transition");
            next.revolutionActive_=true;next.governmentChoice_=transition["ready"].boolean;
            next.overthrowDelay_=extra && transition["overthrow"].boolean;
        }
        if (root.contains("year")) {
            const auto year=savedYear(root["year"]);
            if (!year) throw std::runtime_error("Invalid saved year");
            next.year_=*year;
        }
        if (root.contains("random_state")) {uint64_t n;if (!scrp::Json::readUInt64(root["random_state"],n) || n>UINT32_MAX) throw std::runtime_error("Invalid saved random state");next.randomCounter_=n;}
        if (root.contains("research_catchup")) next.researchCatchup_=integer(root,"research_catchup",0,6);
        if (root.contains("capital_meridian")) next.mapMeridian_=integer(root,"capital_meridian",0,next.rules_.width-1);
        if (root.contains("capital") && !scrp::Json::readUInt64(root["capital"],next.capital_)) throw std::runtime_error("Invalid saved capital");
        if (root.contains("future_technologies") && !scrp::Json::readUInt64(root["future_technologies"],next.futureTechnologies_)) throw std::runtime_error("Invalid saved future technology count");
        if (root.contains("free_advances") && !scrp::Json::readUInt64(root["free_advances"],next.freeAdvances_)) throw std::runtime_error("Invalid saved free advances");
        if (next.futureTechnologies_ && !next.knows("future_tech")) throw std::runtime_error("Future technology count without knowledge");
        if (root.contains("spaceship")) {
            const auto& ship=root["spaceship"];if (!ship.isArray() || ship.size()!=6) throw std::runtime_error("Invalid saved spaceship");
            for (size_t i=0;i<6;++i) if (!scrp::Json::readUInt64(ship.at(i),next.spaceship_[i])) throw std::runtime_error("Invalid saved spaceship counter");
        }
        if (root.contains("unfitted_ship_parts")) {
            const auto& parts=root["unfitted_ship_parts"];
            if (!parts.isArray() || parts.size()!=3) throw std::runtime_error("Invalid unfitted spacecraft inventory");
            for (size_t i=0;i<3;++i) if (!scrp::Json::readUInt64(parts.at(i),next.unfittedParts_[i])) throw std::runtime_error("Invalid unfitted spacecraft part");
        }
        if (root.contains("spaceship_landing")) {
            const auto& value=root["spaceship_landing"];
            SpaceshipLanding landing;uint64_t landingYear=0;
            if (!value.isObject() || value.size()!=3 || !scrp::Json::readUInt64(value["year"],landingYear) ||
                !landingYear || next.year_<1 || landingYear>uint64_t(next.year_) ||
                !scrp::Json::readUInt64(value["population"],landing.population) || landing.population>next.spaceship_[3])
                throw std::runtime_error("Invalid saved spaceship landing");
            landing.year=int64_t(landingYear);landing.success=unsigned(integer(value,"success",0,100));
            next.spaceshipLanding_=landing;
        }
        if (root.contains("built_wonders")) {
            if (!root["built_wonders"].isArray()) throw std::runtime_error("Invalid saved wonder history");
            for (const auto& id:root["built_wonders"].array) {const int b=rules_.building(id.asString());if (id.type!=J::Type::String || b<0 || rules_.buildings[size_t(b)].category!="wonder" || !next.builtWonders_.insert(id.str).second) throw std::runtime_error("Invalid saved wonder history");}
        }
        if (root.contains("foreign_knowledge")) {
            if (!root["foreign_knowledge"].isArray()) throw std::runtime_error("Invalid saved foreign knowledge");
            for (const auto& nation:root["foreign_knowledge"].array) {
                const int owner=integer(nation,"owner",1,int(rules_.civilizations.size())-1);
                if (!nation["known"].isArray() || next.foreignKnowledge_.count(owner)) throw std::runtime_error("Invalid saved foreign civilization");
                auto& known=next.foreignKnowledge_[owner];
                for (const auto& id:nation["known"].array) if (id.type!=J::Type::String || rules_.technology(id.str)<0 || !known.insert(id.str).second) throw std::runtime_error("Invalid saved foreign technology");
            }
        }
        if (saveVersion>=3 || root.contains("starting_knowledge")) {
            if (!root["starting_knowledge"].isArray()) throw std::runtime_error("Invalid saved starting knowledge");
            for (const auto& nation:root["starting_knowledge"].array) {
                const int owner=integer(nation,"owner",0,int(rules_.civilizations.size())-1);
                if (!nation["known"].isArray() || next.startingKnowledge_.count(owner)) throw std::runtime_error("Invalid starting knowledge owner");
                auto& initial=next.startingKnowledge_[owner];
                const auto foreign=next.foreignKnowledge_.find(owner);
                const auto* known=owner==0 ? &next.known_ : foreign==next.foreignKnowledge_.end() ? nullptr : &foreign->second;
                for (const auto& id:nation["known"].array) {
                    const int tech=rules_.technology(id.asString());
                    if (id.type!=J::Type::String || tech<0 || !known || !known->count(id.str) ||
                        rules_.technologies[size_t(tech)].repeatable || !initial.insert(id.str).second)
                        throw std::runtime_error("Invalid starting technology");
                }
            }
        }
        if (root.contains("dos_troop_census")) {
            const auto& counts=root["dos_troop_census"];
            if (!next.dosTribeFlags_ || !counts.isArray() || counts.size()!=8) throw std::runtime_error("Invalid DOS troop census");
            auto& census=next.dosTroopCensus_.emplace();
            for (size_t i=0;i<census.size();++i)
                if (!scrp::Json::readUInt64(counts.at(i),census[i])) throw std::runtime_error("Invalid DOS troop count");
        }
        if (root.contains("dos_military_power")) {
            const auto& power=root["dos_military_power"];
            if (!next.dosTribeFlags_ || !power.isArray() || power.size()!=8) throw std::runtime_error("Invalid DOS military census");
            auto& values=next.dosMilitaryPower_.emplace();
            for (size_t i=0;i<values.size();++i)
                if (!scrp::Json::readUInt64(power.at(i),values[i]) || values[i]>uint64_t(INT64_MAX)/2)
                    throw std::runtime_error("Invalid DOS military strength");
        }
        if (root.contains("dos_force_adjustments")) {
            const auto& counts=root["dos_force_adjustments"];
            auto loadCount=[&](int owner,const std::string& id,const J& delta) {
                const int type=rules_.unit(id);
                // A signed DOS word minus at most 127 field units and two reserves in each of 128 cities.
                const int adjustment=delta.asInt(0);
                if (type<0 || (owner!=next.barbarianOwner() && !next.participant(owner)) ||
                    !adjustment || delta.asNumber(0)!=adjustment || adjustment < -32768-127-2*128 || adjustment>32767 ||
                    !next.dosForceAdjustment_.emplace(std::make_pair(owner,type),adjustment).second)
                    throw std::runtime_error("Invalid DOS force counter");
            };
            if (counts.isObject()) { // Earlier saves stored only the player's counters.
                for (const auto& entry:counts.object) loadCount(0,entry.first,entry.second);
            } else if (counts.isArray()) {
                for (const auto& row:counts.array) {
                    if (!row.isArray() || row.size()!=3) throw std::runtime_error("Invalid DOS force counter");
                    const int owner=row.at(0).asInt(-1);
                    if (row.at(0).asNumber(-1)!=owner)
                        throw std::runtime_error("Invalid DOS force counter");
                    loadCount(owner,row.at(1).asString(),row.at(2));
                }
            } else throw std::runtime_error("Invalid DOS force counters");
        }
        if (root.contains("dos_discovery_counts")) {
            const auto& entries=root["dos_discovery_counts"];
            if (!entries.isArray() || entries.size()>7) throw std::runtime_error("Invalid DOS discovery counts");
            for (const auto& row:entries.array) {
                if (!row.isArray() || row.size()!=2) throw std::runtime_error("Invalid DOS discovery count");
                const int owner=row.at(0).asInt(-1),adjustment=row.at(1).asInt(0);
                if (row.at(0).asNumber(-1)!=owner || !next.participant(owner) || !adjustment ||
                    row.at(1).asNumber(0)!=adjustment || adjustment < -32768 || adjustment>32767 ||
                    !next.dosResearchAdjustment_.emplace(owner,adjustment).second) throw std::runtime_error("Invalid DOS discovery count");
            }
        }
        if (root.contains("advance_sources")) {
            const auto& rows=root["advance_sources"];
            if (!rows.isArray()) throw std::runtime_error("Invalid saved advance sources");
            for (const auto& row:rows.array) {
                const int owner=integer(row,"owner",0,next.barbarianOwner());
                const int source=integer(row,"source",GreatLibrary,next.barbarianOwner());
                const auto id=row["technology"].asString();const int tech=rules_.technology(id);
                if (tech<0 || rules_.technologies[size_t(tech)].repeatable || !next.knows(id,owner) ||
                    !next.technologySources_[owner].emplace(id,source).second)
                    throw std::runtime_error("Invalid saved advance source");
            }
        }
        if(root.contains("discovery_origins")) {
            const auto& origins=root["discovery_origins"];
            if(!origins.isArray() || origins.size()>rules_.technologies.size()) throw std::runtime_error("Invalid saved discovery origins");
            for(const auto& row:origins.array) {
                if(!row.isObject() || row.object.size()!=2 || row["technology"].type!=J::Type::String || !row.contains("owner") || rules_.technology(row["technology"].str)<0)
                    throw std::runtime_error("Invalid saved discovery origin");
                const int owner=row["owner"].isNull() ? -1 : integer(row,"owner",0,int(rules_.civilizations.size())-1);
                if(!next.discoveryOrigins_.emplace(row["technology"].str,owner).second) throw std::runtime_error("Duplicate saved discovery origin");
            }
        } else if(next.turn_) {
            // Old saves cannot identify the first discoverer. Preserve that uncertainty.
            auto remember=[&](int owner,const auto& known) {
                const auto starting=next.startingKnowledge_.find(owner);
                for(const auto& id:known) if(starting==next.startingKnowledge_.end() || !starting->second.count(id)) next.discoveryOrigins_.emplace(id,-1);
            };
            remember(0,next.known_);for(const auto& nation:next.foreignKnowledge_) remember(nation.first,nation.second);
        }
        if (root.contains("foreign_treasuries")) {
            if (!root["foreign_treasuries"].isArray()) throw std::runtime_error("Invalid saved foreign treasuries");
            for (const auto& nation:root["foreign_treasuries"].array) {
                const int owner=integer(nation,"owner",1,next.barbarianOwner());
                uint64_t money=0;
                if (!scrp::Json::readUInt64(nation["money"],money) || !Limits::allows(limits_.money,money) ||
                    !next.foreignTreasuries_.emplace(owner,money).second) throw std::runtime_error("Invalid saved foreign treasury");
            }
        }
        if (root.contains("foreign_economies")) {
            if (!root["foreign_economies"].isArray()) throw std::runtime_error("Invalid saved foreign economies");
            for (const auto& nation:root["foreign_economies"].array) {
                std::set<std::string> fields;
                if (!nation.isObject()) throw std::runtime_error("Invalid saved foreign economy");
                for (const auto& p:nation.object) if (!fields.insert(p.first).second ||
                    (p.first!="owner" && p.first!="government" && p.first!="trade_rates" && p.first!="unrest"))
                    throw std::runtime_error("Unknown or duplicate foreign economy field");
                const int owner=integer(nation,"owner",1,int(rules_.civilizations.size())-1);
                const auto& government=nation["government"];
                if (government.type!=J::Type::String || rules_.government(government.str)<0 ||
                    (nation.contains("unrest") && nation["unrest"].type!=J::Type::Bool) ||
                    !next.foreignEconomies_.emplace(owner,EconomyState{government.str,savedTradeRates(nation["trade_rates"]),nation["unrest"].boolean}).second)
                    throw std::runtime_error("Invalid saved foreign economy");
            }
        }
        if (root.contains("foreign_research")) {
            if (!root["foreign_research"].isArray()) throw std::runtime_error("Invalid saved foreign research");
            for (const auto& nation:root["foreign_research"].array) {
                std::set<std::string> fields;
                if (!nation.isObject()) throw std::runtime_error("Invalid saved foreign research entry");
                for (const auto& p:nation.object) if (!fields.insert(p.first).second ||
                    (p.first!="owner" && p.first!="progress" && p.first!="future_technologies"))
                    throw std::runtime_error("Unknown or duplicate foreign research field");
                const int owner=integer(nation,"owner",1,int(rules_.civilizations.size())-1);
                ResearchState state;
                if (!scrp::Json::readUInt64(nation["progress"],state.progress) ||
                    !scrp::Json::readUInt64(nation["future_technologies"],state.future) ||
                    !Limits::allows(limits_.research,state.progress) || !next.foreignResearch_.emplace(owner,state).second)
                    throw std::runtime_error("Invalid saved foreign research counters");
                // Include the future count in checked arithmetic before accepting a save.
                next.researchAdvanceCount(owner);
            }
        }
        if (root.contains("conquest_owner")) {
            next.conquestOwner_=integer(root,"conquest_owner",-1,int(rules_.civilizations.size())-1);
            if (next.conquestOwner_==0 || (next.conquestChoice() &&
                std::none_of(rules_.technologies.begin(),rules_.technologies.end(),[&](const TechnologyRule& t){return next.canTakeTechnology(t.id);})))
                throw std::runtime_error("Invalid saved conquest choice");
        }
        const auto& tiles = root["tiles"];
        if (!tiles.isArray() || tiles.size() != size_t(next.rules_.width) * next.rules_.height) throw std::runtime_error("Invalid saved map dimensions");
        if (root.contains("land_route_field")) {
            const auto& field=root["land_route_field"];
            const int side=2*next.rules_.rivalLand.navigation.radius+1;
            if ((next.improvedRivalRoutes() && next.rules_.improvedHumanRoutes) || !field.isObject() || field.size()!=3 ||
                !field["costs"].isArray() || field["costs"].size()!=size_t(side)*side)
                throw std::runtime_error("Invalid saved land route field");
            next.landRouteField_.x=integer(field,"x",0,next.rules_.width-1);
            next.landRouteField_.y=integer(field,"y",0,next.rules_.height-1);
            for (const auto& cost:field["costs"].array) {
                if (cost.type!=J::Type::Number || !(cost.number>=-128 && cost.number<=127) || std::floor(cost.number)!=cost.number)
                    throw std::runtime_error("Invalid saved land route cost");
                next.landRouteField_.costs.push_back(int8_t(cost.number));
            }
        }
        for (const auto& node : tiles.array) {
            if (!node.isArray() || (node.size()!=2 && node.size()!=5 && node.size()!=6 && node.size()!=8 && node.size()!=9) || (legacy && node.size()!=2) || node.at(0).type != J::Type::String || node.at(1).type != J::Type::Number ||
                (node.at(1).number != 0 && node.at(1).number != 1)) throw std::runtime_error("Invalid saved tile");
            const int type = rules_.terrain(node.at(0).str); if (type < 0) throw std::runtime_error("Unknown saved terrain");
            Tile saved{type,node.at(1).number==1,false};
            if (node.size()>=5) {
                bool* flags[]={&saved.road,&saved.irrigation,&saved.mine,&saved.pollution,&saved.railroad,&saved.fortress};
                for (size_t i=0;i<std::min<size_t>(6,node.size()-2);++i) {
                    const auto& flag=node.at(i+2);
                    if (flag.type!=J::Type::Number || (flag.number!=0 && flag.number!=1)) throw std::runtime_error("Invalid saved improvement flag");
                    *flags[i]=flag.number==1;
                }
                const auto& terrain=rules_.terrains[size_t(type)];
                if ((!terrain.land && (saved.road || saved.irrigation || saved.mine || saved.pollution || saved.railroad || saved.fortress)) || (saved.railroad && !saved.road) || (saved.irrigation && saved.mine) ||
                    (saved.irrigation && (!terrain.work[1].turns || terrain.work[1].result>=0)) ||
                    (saved.mine && (!terrain.work[2].turns || terrain.work[2].result>=0))) throw std::runtime_error("Invalid saved terrain improvements");
            }
            saved.lastSeenImprovements=saved.improvementFlags();
            if (node.size()==9) {
                uint64_t flags=0;
                if (!saved.explored || !scrp::Json::readUInt64(node.at(8),flags) || flags>63 ||
                    ((flags&16) && !(flags&1)) || (flags&6)==6) throw std::runtime_error("Invalid last observed tile improvements");
                saved.lastSeenImprovements=uint8_t(flags);
            }
            next.tiles_.push_back(saved);
        }
        if (root.contains("leader_traits")) {
            const auto& saved=root["leader_traits"];
            if (!saved.isObject()) throw std::runtime_error("Invalid saved leader traits");
            for (const auto& entry:saved.object) {
                if (rules_.civilization(entry.first)<0 || !entry.second.isArray() || entry.second.size()!=3)
                    throw std::runtime_error("Invalid saved leader");
                std::array<int,3> traits{};
                for (size_t i=0;i<traits.size();++i) {
                    const auto& n=entry.second.at(i);
                    const int value=n.asInt(2);
                    if (n.type!=J::Type::Number || value!=n.number || value < -1 || value>1)
                        throw std::runtime_error("Invalid saved leader trait");
                    traits[i]=value;
                }
                next.leaderTraits_.emplace(entry.first,traits);
            }
        }
        if (root.contains("river_bends")) {
            const auto& bends=root["river_bends"];
            if (!bends.isArray()) throw std::runtime_error("Invalid saved river bends");
            for (const auto& cell:bends.array) {
                uint64_t i=0;
                if (!scrp::Json::readUInt64(cell,i) || i>=next.tiles_.size() || next.tiles_[size_t(i)].alternateRiver)
                    throw std::runtime_error("Invalid saved river bend");
                next.tiles_[size_t(i)].alternateRiver=true;
            }
        }
        if (root.contains("tribal_huts")) {
            const auto& sites=root["tribal_huts"];
            if (!sites.isArray()) throw std::runtime_error("Invalid tribal hut list");
            for (const auto& value:sites.array) {
                uint64_t index=0;
                if (!scrp::Json::readUInt64(value,index) || index>=next.tiles_.size() ||
                    !next.rules_.terrains[size_t(next.tiles_[size_t(index)].terrain)].land ||
                    !next.huts_.insert(size_t(index)).second) throw std::runtime_error("Invalid tribal hut location");
            }
        }
        if (!Limits::allows(limits_.mapWidth, next.rules_.width) || !Limits::allows(limits_.mapHeight, next.rules_.height) ||
            !Limits::allows(limits_.mapTiles, tiles.size()) || !root["units"].isArray() || !Limits::allows(limits_.units, root["units"].size()) ||
            !root["cities"].isArray() || !Limits::allows(limits_.cities, root["cities"].size()))
            throw std::runtime_error("Invalid saved entities");
        std::unordered_set<EntityId> ids;
        auto position = [&](const J& node, EntityId& id, int& x, int& y) {
            if (!scrp::Json::readUInt64(node["id"], id) || id == 0 || id >= next.nextId_) throw std::runtime_error("Invalid saved entity id");
            x = integer(node, "x", 0, next.rules_.width - 1); y = integer(node, "y", 0, next.rules_.height - 1);
            if (!ids.insert(id).second) throw std::runtime_error("Invalid entity id");
        };
        std::map<int,std::set<uint64_t>> rosterSlots;
        std::vector<size_t> missingSlots;
        std::map<EntityId,std::set<int>> savedSight;
        for (const auto& node : root["units"].array) {
            Unit u; position(node, u.id, u.x, u.y);
            if (node["type"].type != J::Type::String || (u.type = rules_.unit(node["type"].str)) < 0) throw std::runtime_error("Unknown saved unit");
            const auto activity = node["activity"].asString();
            if (activity != "active" && activity != "sentry" && activity != "fortified" && activity!="fortifying" && activity!="working") throw std::runtime_error("Invalid saved unit activity");
            u.activity = activity == "sentry" ? Activity::Sentry : activity == "fortified" ? Activity::Fortified : activity=="fortifying" ? Activity::Fortifying : activity=="working" ? Activity::Working : Activity::Active;
            u.moves = integer(node, "moves", 0, INT32_MAX);
            if (node.contains("city_reserve")) u.cityReserve=integer(node,"city_reserve",0,1)!=0;
            if (node.contains("veteran")) u.veteran=integer(node,"veteran",0,1)!=0;
            u.fuel=node.contains("fuel") ? integer(node,"fuel",0,rules_.units[size_t(u.type)].fuel) : rules_.units[size_t(u.type)].fuel;
            if (node.contains("owner")) u.owner=integer(node,"owner",0,next.barbarianOwner());
            if (node.contains("seen_by")) {
                const auto& list=node["seen_by"];
                if (!rules_.coastalSight.enabled || !list.isArray()) throw std::runtime_error("Invalid saved unit observers");
                for (const auto& value:list.array) {
                    uint64_t owner=0;
                    if (!scrp::Json::readUInt64(value,owner) || owner>size_t(next.barbarianOwner()) || int(owner)==u.owner ||
                        !u.seenBy.insert(int(owner)).second) throw std::runtime_error("Invalid saved unit observer");
                }
                savedSight.emplace(u.id,u.seenBy);
            }
            if (node.contains("roster_slot")) {
                if (!scrp::Json::readUInt64(node["roster_slot"],u.rosterSlot) || !rosterSlots[u.owner].insert(u.rosterSlot).second)
                    throw std::runtime_error("Invalid or duplicate unit roster slot");
            } else missingSlots.push_back(next.units_.size());
            if (node.contains("stack_order") && !scrp::Json::readUInt64(node["stack_order"],u.stackOrder))
                throw std::runtime_error("Invalid saved stack order");
            if (node.contains("settlement_heading")) u.settlementHeading=integer(node,"settlement_heading",0,7);
            if (node.contains("land_heading")) u.landHeading=integer(node,"land_heading",0,7);
            if (node.contains("transport") && !scrp::Json::readUInt64(node["transport"],u.transport)) throw std::runtime_error("Invalid saved transport");
            if (node.contains("voyage")) {
                const auto& v=node["voyage"];const auto stage=v["stage"].asString();
                if (!next.rivalTransport(u) || u.transport || !v.isObject() || v.size()!=3u+v.contains("request_posture") ||
                    (stage!="pickup" && stage!="crossing" && stage!="landing")) throw std::runtime_error("Invalid saved voyage");
                Voyage order{stage=="pickup" ? VoyageStage::Pickup : stage=="crossing" ? VoyageStage::Crossing : VoyageStage::Landing,
                    integer(v,"x",0,next.rules_.width-1),integer(v,"y",0,next.rules_.height-1)};
                if (!rules_.terrains[size_t(next.tile(order.x,order.y)->terrain)].land) throw std::runtime_error("Invalid voyage destination");
                if (v.contains("request_posture")) {
                    const int posture=integer(v,"request_posture",0,std::max(5,rules_.rivalSelection.strategy));
                    if (order.stage!=VoyageStage::Pickup || (rules_.rivalStrategy.enabled ? (posture>2 && posture!=5) : posture!=rules_.rivalSelection.strategy))
                        throw std::runtime_error("Invalid saved port signal");
                    order.requestPosture=posture;
                }
                if (order.stage==VoyageStage::Landing && (rules_.terrains[size_t(next.tile(u.x,u.y)->terrain)].land ||
                    civilWarDistance(next.rules_,u.x,u.y,order.x,order.y)>1)) throw std::runtime_error("Invalid saved landing berth");
                u.voyage=order;
            }
            if (node.contains("naval_station")) {
                const auto& station=node["naval_station"];
                if (!next.rivalWarship(u) || !rules_.rivalMissions.enabled || u.transport || u.activity!=Activity::Active ||
                    !station.isObject() || station.size()!=2) throw std::runtime_error("Invalid saved naval station");
                const int x=integer(station,"x",0,next.rules_.width-1),y=integer(station,"y",0,next.rules_.height-1);
                if (rules_.terrains[size_t(next.tile(x,y)->terrain)].land) throw std::runtime_error("Invalid naval station terrain");
                u.navalStation=std::make_pair(x,y);
            }
            if (node.contains("following_report")) {
                const auto& flag=node["following_report"];
                if (!u.navalStation || !rules_.coastalSight.enabled || flag.type!=J::Type::Bool || !flag.boolean)
                    throw std::runtime_error("Invalid saved sighting order");
                u.followingReport=true;
            }
            if (node.contains("patrol_station") || node.contains("patrol_heading")) {
                if (!next.rivalWarship(u) || !rules_.navalPatrol.enabled || u.transport)
                    throw std::runtime_error("Invalid patrol ship");
                if (node.contains("patrol_heading")) u.patrolHeading=integer(node,"patrol_heading",0,7);
                if (node.contains("patrol_station")) {
                    const auto& station=node["patrol_station"];
                    if ((u.navalStation && !u.followingReport) || u.activity!=Activity::Active || !station.isObject() || station.size()!=2)
                        throw std::runtime_error("Invalid patrol station");
                    const int x=integer(station,"x",0,next.rules_.width-1),y=integer(station,"y",0,next.rules_.height-1);
                    if (!next.dosTribeFlags_ && rules_.terrains[size_t(next.tile(x,y)->terrain)].land) throw std::runtime_error("Invalid patrol coast");
                    u.patrolStation=std::make_pair(x,y);
                }
            }
            if(node.contains("land_destination")) {
                const auto& destination=node["land_destination"];const auto& spec=rules_.units[size_t(u.type)];const auto role=rules_.rivalSelection.roles.find(spec.id);
                const bool defensive=role!=rules_.rivalSelection.roles.end() && role->second==2;
                u.landFieldTarget=destination.contains("field");u.portTarget=destination.contains("embark");
                if (u.portTarget && (!rules_.rivalTransport.enabled || next.transportRole(u)<0 || u.landFieldTarget ||
                    destination["embark"].type!=J::Type::Bool || !destination["embark"].boolean)) throw std::runtime_error("Invalid saved port order");
                if(!rules_.rivalMissions.enabled || !rules_.rivalLand.enabled || !rules_.generation.native || !u.owner || u.transport || spec.domain!=Domain::Land ||
                   role==rules_.rivalSelection.roles.end() || (role->second!=1 && !defensive && !u.portTarget &&
                    !(role->second==0 && spec.foundCity && u.landFieldTarget && rules_.rivalMissions.settlementSitePriority)) || (u.activity!=Activity::Active && u.activity!=Activity::Fortified) ||
                   !destination.isObject() || destination.size()!=2u+(defensive || u.portTarget)+u.landFieldTarget+u.portTarget || !destination.contains("x") || !destination.contains("y"))
                    throw std::runtime_error("Invalid saved land destination");
                if (defensive || u.portTarget) u.landTargetOwner=integer(destination,"owner",0,int(rules_.civilizations.size())-1);
                if (u.portTarget && u.landTargetOwner!=u.owner) throw std::runtime_error("Invalid saved port allegiance");
                if (u.landFieldTarget && ((defensive && (!rules_.rivalMissions.escortPriority || u.landTargetOwner!=u.owner)) ||
                    destination["field"].type!=J::Type::Bool || !destination["field"].boolean))
                    throw std::runtime_error("Invalid saved escort destination");
                u.landTargetX=integer(destination,"x",0,next.rules_.width-1);u.landTargetY=integer(destination,"y",0,next.rules_.height-1);
                if(!rules_.terrains[size_t(next.tile(u.landTargetX,u.landTargetY)->terrain)].land) throw std::runtime_error("Land destination is on water");
            }
            if (node.contains("goto_destination")) {
                const auto& goal=node["goto_destination"];
                const bool pirate=next.rules_.raids.enabled && u.owner==next.barbarianOwner() &&
                    (u.type==next.rules_.raids.ship[0] || u.type==next.rules_.raids.ship[1]);
                const bool envoy=u.owner && next.participant(u.owner) && next.rules_.rivalCouncil.enabled &&
                    rules_.units[size_t(u.type)].ability=="diplomat";
                const auto& aircraft=next.rules_.units[size_t(u.type)];
                const bool bomber=u.owner && next.participant(u.owner) && next.campaignCouncil() &&
                    aircraft.domain==Domain::Air && aircraft.attackExhaustsMovement;
                if ((u.owner && !pirate && !envoy && !bomber) || u.transport || u.activity!=Activity::Active || !goal.isObject() || goal.size()!=2)
                    throw std::runtime_error("Invalid saved GoTo order");
                u.goTo=std::make_pair(integer(goal,"x",0,next.rules_.width-1),integer(goal,"y",0,next.rules_.height-1));
                if (*u.goTo==std::make_pair(u.x,u.y)) throw std::runtime_error("Completed saved GoTo order");
            }
            if (node.contains("return_to_base")) {
                const auto& order=node["return_to_base"];
                if (order.type!=J::Type::Bool || !order.boolean || u.goTo || !next.fliesSorties(u) ||
                    u.transport || u.activity!=Activity::Active) throw std::runtime_error("Invalid saved aircraft return order");
                u.returningToBase=true;
            }
            if (node.contains("trireme_checked")) {
                const auto& checked=node["trireme_checked"];
                if (checked.type!=J::Type::Bool || !checked.boolean || u.owner || u.moves || !rules_.units[size_t(u.type)].trireme)
                    throw std::runtime_error("Invalid saved trireme hazard check");
                u.triremeChecked=true;
            }
            if (node.contains("flight_fuel_charged")) {
                const auto& charged=node["flight_fuel_charged"];
                const auto& type=rules_.units[size_t(u.type)];
                if (charged.type!=J::Type::Bool || !charged.boolean || type.domain!=Domain::Air || u.moves ||
                    !u.fuel || u.fuel>=type.fuel) throw std::runtime_error("Invalid saved flight fuel charge");
                u.fuelCharged=true;
            }
            if (u.activity==Activity::Working) {
                const auto& task=node["work"];u.work=workKind(task["kind"].asString());
                u.workTerrain=rules_.terrain(task["terrain"].asString());
                if (legacy || !task.isObject() || task["kind"].type!=J::Type::String || task["terrain"].type!=J::Type::String ||
                    u.work==Work::None || u.workTerrain<0 ||
                    !scrp::Json::readUInt64(task["remaining"],u.workRemaining) || !u.workRemaining || (!u.owner && u.moves) || !rules_.units[u.type].workPerTurn)
                    throw std::runtime_error("Invalid saved worker task");
                const auto& spec=next.workRule(u.work,u.workTerrain);
                const auto& cell=*next.tile(u.x,u.y);
                if (u.workRemaining>spec.turns ||
                    (u.work==Work::Irrigation && cell.irrigation) || (u.work==Work::Mine && cell.mine) || (u.work==Work::Pollution && !cell.pollution)) throw std::runtime_error("Invalid saved worker progress");
            } else if (node.contains("work")) throw std::runtime_error("Task on a non-working unit");
            if (node.contains("home") && !scrp::Json::readUInt64(node["home"],u.home)) throw std::runtime_error("Invalid saved home city");
            next.units_.push_back(u);
        }
        // Older saves used entity IDs to order units within each owner's pass.
        std::sort(missingSlots.begin(),missingSlots.end(),[&](size_t a,size_t b){return next.units_[a].id<next.units_[b].id;});
        std::map<int,uint64_t> firstFree;
        for (size_t index:missingSlots) {
            auto& u=next.units_[index];auto& slot=firstFree[u.owner];auto& used=rosterSlots[u.owner];
            while (used.count(slot)) ++slot;
            u.rosterSlot=slot++;
        }
        std::set<uint64_t> planningSlots;
        for(const auto& node:root["cities"].array) if(node.contains("planning_slot")) {
            uint64_t slot=0;if(!scrp::Json::readUInt64(node["planning_slot"],slot) || slot==UINT64_MAX || !planningSlots.insert(slot).second) throw std::runtime_error("Invalid saved city planning slot");
        }
        for (const auto& node : root["cities"].array) {
            City c; position(node, c.id, c.x, c.y);
            if(node.contains("planning_slot")) scrp::Json::readUInt64(node["planning_slot"],c.planningSlot);
            else {c.planningSlot=0;while(planningSlots.count(c.planningSlot)) ++c.planningSlot;planningSlots.insert(c.planningSlot);}
            if (!rules_.terrains[size_t(next.tile(c.x,c.y)->terrain)].land) throw std::runtime_error("City is not on land");
            if (node.contains("owner")) c.owner=integer(node,"owner",0,next.barbarianOwner());
            if (node.contains("sold_turn") && !scrp::Json::readUInt64(node["sold_turn"],c.soldTurn)) throw std::runtime_error("Invalid saved building sale turn");
            c.hasSoldBuilding=c.soldTurn!=UINT64_MAX;
            if (node.contains("has_sold_building")) {
                if (node["has_sold_building"].type!=J::Type::Bool) throw std::runtime_error("Invalid saved building sale flag");
                c.hasSoldBuilding=node["has_sold_building"].boolean;
            }
            if ((c.hasSoldBuilding && c.soldTurn>next.turn_) || (!c.hasSoldBuilding && c.soldTurn!=UINT64_MAX))
                throw std::runtime_error("Invalid saved building sale turn");
            if (node.contains("disorder_turns") && !scrp::Json::readUInt64(node["disorder_turns"],c.disorderTurns)) throw std::runtime_error("Invalid saved disorder counter");
            if (node.contains("celebrating")) {
                if (!rules_.celebration.minimumPopulation || node["celebrating"].type!=J::Type::Bool)
                    throw std::runtime_error("Invalid saved celebration");
                c.celebrating=node["celebrating"].boolean;
            }
            if (!scrp::Json::readUInt64(node["population"], c.population) || c.population == 0 || !Limits::allows(limits_.population, c.population))
                throw std::runtime_error("Invalid saved population");
            if (node.contains("last_seen_population")) {
                uint64_t seen;
                if (!scrp::Json::readUInt64(node["last_seen_population"],seen)) throw std::runtime_error("Invalid last observed city size");
                c.lastSeenPopulation=seen;
            }
            if (node["name"].type != J::Type::String || node["name"].str.empty() || !scrp::Utf8::valid(node["name"].str) || !Limits::allows(limits_.cityNameBytes, node["name"].str.size()) ||
                std::any_of(node["name"].str.begin(), node["name"].str.end(), [](unsigned char ch) { return ch < 32 || ch == 127; }) || next.cityAt(c.x, c.y))
                throw std::runtime_error("Invalid saved city");
            if (node["walls"].type != J::Type::Bool) throw std::runtime_error("Invalid saved walls flag");
            c.name = node["name"].str; c.walls = node["walls"].boolean;
            if (node.contains("auto_production")) {
                if (node["auto_production"].type!=J::Type::Bool) throw std::runtime_error("Invalid automatic city production");
                c.autoProduction=node["auto_production"].boolean;
            }
            if (node.contains("inherited_production")) {
                if (node["inherited_production"].type!=J::Type::Bool || (node["inherited_production"].boolean && c.owner!=0 &&
                    (!rules_.civilWar.enabled || node["production"].asString()!="palace")))
                    throw std::runtime_error("Invalid saved inherited production");
                c.inheritedProduction=node["inherited_production"].boolean;
            }
            c.production = rules_.economy.defaultProduction;
            if ((node.contains("food") && !scrp::Json::readUInt64(node["food"],c.food)) ||
                (node.contains("shields") && !scrp::Json::readUInt64(node["shields"],c.shields))) throw std::runtime_error("Invalid saved city stores");
            if (node.contains("local_trade")) {
                uint64_t value=0;
                if (!scrp::Json::readUInt64(node["local_trade"],value)) throw std::runtime_error("Invalid saved local city trade");
                c.lastLocalTrade=value;
            }
            if (node.contains("food_deficit") && (!scrp::Json::readUInt64(node["food_deficit"],c.foodDeficit) ||
                (c.foodDeficit && (c.food || !rules_.cityGrowth.enabled)))) throw std::runtime_error("Invalid saved food deficit");
            if (node.contains("production")) {
                if (node["production"].type!=J::Type::String || !rules_.product(node["production"].str)) throw std::runtime_error("Invalid saved production");
                c.production=node["production"].str;
            }
            if (!legacy && !oldWorkers && !oldResearch) {
                if (!node["buildings"].isArray()) throw std::runtime_error("Invalid saved buildings");
                for (const auto& id:node["buildings"].array) {
                    const int b=rules_.building(id.asString());
                    if (id.type!=J::Type::String || b<0 || !c.buildings.insert(id.str).second) throw std::runtime_error("Unknown or repeated saved building");
                    const auto& spec=rules_.buildings[size_t(b)];
                    if (spec.walls && !c.walls) throw std::runtime_error("Saved wall building has no wall layer");
                    // Buildings can be inherited through conquest, or granted with the first palace.
                    if (spec.category=="spaceship") throw std::runtime_error("Spaceship part in city building roster");
                    if (spec.category=="wonder") next.builtWonders_.insert(spec.id);
                }
            } else if (node.contains("buildings")) throw std::runtime_error("Building roster in a legacy save");
            if (node.contains("labor")) {
                const auto& labor=node["labor"];
                if (labor.contains("retained_tiles") && (labor["mode"].str!="automatic" || !labor["tiles"].isArray() || labor["tiles"].size()))
                    throw std::runtime_error("Invalid retained city assignment");
                const auto& coordinates=labor.contains("retained_tiles") ? labor["retained_tiles"] : labor["tiles"];
                if (legacy || oldWorkers || !labor.isObject() || labor["mode"].type!=J::Type::String ||
                    (labor["mode"].str!="automatic" && labor["mode"].str!="manual") || !coordinates.isArray() ||
                    coordinates.size()>rules_.economy.radius.size() || coordinates.size()>c.population)
                    throw std::runtime_error("Invalid saved city labor");
                c.manualWorkers=labor["mode"].str=="manual";
                if (!c.manualWorkers && !labor.contains("retained_tiles") && !coordinates.array.empty()) throw std::runtime_error("Explicit workers in an automatic city");
                for (const auto& coordinate:coordinates.array) {
                    if (!coordinate.isArray() || coordinate.size()!=2) throw std::runtime_error("Invalid saved worker coordinate");
                    int xy[2];
                    for (size_t i=0;i<2;++i) {
                        const auto& n=coordinate.at(i);const int maximum=i ? next.rules_.height-1 : next.rules_.width-1;
                        if (n.type!=J::Type::Number || !std::isfinite(n.number) || std::floor(n.number)!=n.number || n.number<0 || n.number>maximum)
                            throw std::runtime_error("Invalid saved worker position");
                        xy[i]=n.asInt();
                    }
                    c.workers.emplace_back(xy[0],xy[1]);
                }
                const auto& specialists=labor["specialists"];
                if (!specialists.isArray() || (!c.manualWorkers && specialists.size())) throw std::runtime_error("Invalid saved specialists");
                for (const auto& entry:specialists.array) {
                    uint64_t index;const int role=specialistKind(entry["type"].asString());
                    if (!entry.isObject() || entry["type"].type!=J::Type::String || role<=0 ||
                        !scrp::Json::readUInt64(entry["index"],index) || index>=c.population-c.workers.size() ||
                        c.population<rules_.economy.specialists[size_t(role)].minimumPopulation ||
                        !c.specialistRoles.emplace(index,Specialist(role)).second) throw std::runtime_error("Invalid saved specialist role/index");
                }
            }
            if (node.contains("technology_stolen")) {
                if (node["technology_stolen"].type!=J::Type::Bool) throw std::runtime_error("Invalid saved city espionage flag");
                c.technologyStolen=node["technology_stolen"].boolean;
            }
            if (node.contains("trade_routes")) {
                const auto& routes=node["trade_routes"];
                if (!routes.isArray() || routes.size()>size_t(rules_.specialMissions.routeLimit)) throw std::runtime_error("Invalid saved trade routes");
                for (const auto& value:routes.array) {
                    uint64_t id=0;
                    if (!scrp::Json::readUInt64(value,id) || !id || id==c.id || std::find(c.tradeRoutes.begin(),c.tradeRoutes.end(),id)!=c.tradeRoutes.end())
                        throw std::runtime_error("Invalid saved trade destination");
                    c.tradeRoutes.push_back(id);
                }
            }
            next.cities_.push_back(c);
        }
        for (const auto& c:next.cities_) for (const auto id:c.tradeRoutes)
            if (std::none_of(next.cities_.begin(),next.cities_.end(),[&](const City& other){return other.id==id;}))
                throw std::runtime_error("Unknown saved trade destination");
        std::map<std::pair<int,int>,int> occupied;
        for (const auto& c:next.cities_) occupied.emplace(std::make_pair(c.x,c.y),c.owner);
        for (const auto& u : next.units_) {
            if (u.cityReserve) {
                const auto* home=next.cityAt(u.x,u.y);
                if (u.activity!=Activity::Fortified || !home || home->id!=u.home)
                    throw std::runtime_error("Invalid saved city reserve");
            }
            if (u.home && std::none_of(next.cities_.begin(),next.cities_.end(),[&](const City& c){return c.id==u.home && c.owner==u.owner;}))
                throw std::runtime_error("Unknown or foreign saved home city");
            const auto positionOwner=occupied.emplace(std::make_pair(u.x,u.y),u.owner);
            if (!positionOwner.second && positionOwner.first->second!=u.owner) throw std::runtime_error("Conflicting saved tile owners");
            if (u.activity==Activity::Working) {
                const auto technology=next.workTechnology(u.work,u.workTerrain);
                if (next.obsoleteWork(u) || (!u.owner && !technology.empty() && !next.knows(technology))) throw std::runtime_error("Unavailable saved worker task");
            }
            const auto& spec=rules_.units[size_t(u.type)];
            if (u.moves>next.unitMovement(u)) throw std::runtime_error("Invalid saved movement allowance");
            const bool land=rules_.terrains[size_t(next.tile(u.x,u.y)->terrain)].land;
            if (spec.domain==Domain::Land && !land && !u.transport) throw std::runtime_error("Land unit at sea without transport");
            if (spec.domain==Domain::Sea && land && !next.cityAt(u.x,u.y)) throw std::runtime_error("Ship outside a coastal city");
            if (u.transport) {const auto* carrier=next.unit(u.transport);if (!carrier || carrier->id==u.id || carrier->transport || carrier->owner!=u.owner || carrier->x!=u.x || carrier->y!=u.y || !rules_.units[size_t(carrier->type)].capacity || spec.domain!=Domain::Land) throw std::runtime_error("Invalid saved cargo relationship");}
        }
        for (const auto& u:next.units_) if (rules_.units[size_t(u.type)].capacity) {
            const auto cargo=std::count_if(next.units_.begin(),next.units_.end(),[&](const Unit& other){return other.transport==u.id;});
            if (cargo>rules_.units[size_t(u.type)].capacity) throw std::runtime_error("Saved cargo exceeds capacity");
        }
        std::set<std::string> wonders;
        for (const auto& c:next.cities_) {
            if (c.owner==0 && !c.inheritedProduction && !next.needsProductionChoice(c.id) && !next.canProduce(c.id,c.production)) throw std::runtime_error("Unavailable saved production");
            for (const auto& id:c.buildings) if (rules_.buildings[size_t(rules_.building(id))].category=="wonder" && !wonders.insert(id).second) throw std::runtime_error("Duplicate world wonder");
        }
        if (next.capital_ && std::none_of(next.cities_.begin(),next.cities_.end(),[&](const City& c){return c.id==next.capital_ && c.owner==0 && next.cityEffect(c,"capital");})) throw std::runtime_error("Invalid saved capital city");
        if (legacy) for (const auto& c:next.cities_) next.improveCityTile(c.x,c.y);
        if (root.contains("garrison_requests")) {
            const auto& requests=root["garrison_requests"];
            if (!rules_.rivalMissions.enabled || !rules_.rivalLand.enabled || !rules_.generation.native ||
                !requests.isArray()) throw std::runtime_error("Invalid saved garrison requests");
            const auto& policy=rules_.rivalMissions;
            std::map<EntityId,const City*> towns;
            for (const auto& c:next.cities_) if (c.owner) towns.emplace(c.id,&c);
            std::map<int,std::set<std::tuple<int,int,int,int>>> seen;
            for (const auto& entry:requests.array) {
                LandMission task;task.role=2;
                int owner;
                if (entry.isArray()) {
                    std::array<uint64_t,5> values{};
                    if (entry.size()!=values.size()) throw std::runtime_error("Invalid saved field report");
                    for (size_t i=0;i<values.size();++i) if (!scrp::Json::readUInt64(entry.at(i),values[i]) || values[i]>INT32_MAX)
                        throw std::runtime_error("Invalid saved field report value");
                    owner=int(values[0]);task.x=int(values[1]);task.y=int(values[2]);task.role=int(values[3]);task.priority=int(values[4]);
                    const auto* cell=next.tile(task.x,task.y);
                    if (!owner || !next.participant(owner) || !cell || task.x>=next.rules_.width ||
                        !rules_.terrains[size_t(cell->terrain)].land || task.role<1 || task.role>2 ||
                        task.priority<1 || task.priority>127) throw std::runtime_error("Invalid saved land sighting");
                    task.sighting=true;
                } else if (entry.isObject() && !entry.contains("city")) {
                    owner=integer(entry,"owner",1,int(rules_.civilizations.size())-1);
                    task.x=integer(entry,"x",0,next.rules_.width-1);task.y=integer(entry,"y",0,next.rules_.height-1);
                    task.priority=integer(entry,"priority",1,127);
                    const bool land=rules_.terrains[size_t(next.tile(task.x,task.y)->terrain)].land;
                    if (!next.participant(owner)) throw std::runtime_error("Invalid saved escort owner");
                    if (entry.contains("role") && integer(entry,"role",0,3)==0) {
                        task.role=0;
                        if (entry.size()!=5 || !policy.settlementSitePriority || task.priority!=policy.settlementSitePriority)
                            throw std::runtime_error("Invalid saved settlement request");
                    } else if (entry.contains("role")) {
                        task.role=integer(entry,"role",3,3);
                        if (entry.contains("sighting")) {
                            const auto& value=entry["sighting"];
                            if (!rules_.coastalSight.enabled || value.type!=J::Type::Bool || !value.boolean || task.priority!=rules_.coastalSight.reportPriority)
                                throw std::runtime_error("Invalid saved fleet sighting");
                            task.sighting=true;
                        }
                        if (entry.size()!=(task.sighting ? 6u : 5u) || land || !rules_.rivalFleet.enabled ||
                            (!task.sighting && task.priority!=rules_.rivalFleet.passagePriority && task.priority!=rules_.rivalFleet.landingPriority))
                            throw std::runtime_error("Invalid saved naval escort request");
                    } else if (entry.size()!=4 || !land || task.priority!=policy.escortPriority)
                        throw std::runtime_error("Invalid saved escort request");
                } else {
                    if (!scrp::Json::readUInt64(entry.isObject() ? entry["city"] : entry,task.city) || !towns.count(task.city))
                        throw std::runtime_error("Invalid saved garrison city");
                    const auto& town=*towns.at(task.city);
                    owner=town.owner;task.x=town.x;task.y=town.y;task.priority=policy.reinforcementPriority;
                    if (entry.isObject()) {
                        task.priority=integer(entry,"priority",1,127);
                        if (entry.size()!=2 || task.priority!=policy.loneCityPriority) throw std::runtime_error("Invalid saved city defense request");
                    }
                }
                auto& group=next.rivalMissionRequests_[owner];
                if ((policy.taskLimit && group.size()>=size_t(policy.taskLimit)) || (!group.empty() && group.back().priority<task.priority) ||
                    !seen[owner].emplace(task.x,task.y,task.role,task.priority).second) throw std::runtime_error("Invalid saved defense queue");
                group.push_back(task);
            }
        }
        if (root.contains("foreign_exploration")) {
            if (!root["foreign_exploration"].isArray()) throw std::runtime_error("Invalid saved rival exploration");
            for (const auto& entry:root["foreign_exploration"].array) {
                std::set<std::string> fields;
                for (const auto& p:entry.object) if ((p.first!="owner" && p.first!="cells") || !fields.insert(p.first).second) throw std::runtime_error("Unknown or duplicate saved exploration field");
                const int owner=integer(entry,"owner",1,int(rules_.civilizations.size())-1);
                if (!entry["cells"].isArray() || next.rivalExploration_.count(owner)) throw std::runtime_error("Invalid saved rival exploration owner");
                auto& cells=next.rivalExploration_[owner];
                for (const auto& value:entry["cells"].array) {
                    uint64_t index=0;if (!scrp::Json::readUInt64(value,index) || index>=next.tiles_.size() || !cells.insert(size_t(index)).second)
                        throw std::runtime_error("Invalid saved rival exploration cell");
                }
            }
        }
        if (root.contains("settlement_sites")) {
            const auto& owners=root["settlement_sites"];
            if (!owners.isArray() || !rules_.rivalMissions.settlementSitePriority) throw std::runtime_error("Invalid saved settlement sites");
            for (const auto& entry:owners.array) {
                const int owner=integer(entry,"owner",1,int(rules_.civilizations.size())-1);
                const auto& slots=entry["slots"];
                if (!entry.isObject() || entry.size()!=2 || !next.participant(owner) || !slots.isArray() || slots.array.empty() ||
                    (rules_.rivalMissions.settlementSiteLimit && slots.size()>size_t(rules_.rivalMissions.settlementSiteLimit)) ||
                    next.settlementSites_.count(owner)) throw std::runtime_error("Invalid saved settlement site slots");
                auto& sites=next.settlementSites_[owner];
                for (const auto& cell:slots.array) {
                    if (cell.type==J::Type::Null) {sites.emplace_back();continue;}
                    if (cell.type==J::Type::String && cell.str=="cleared") {sites.push_back({SettlementSite::Cleared});continue;}
                    uint64_t x=0,y=0;
                    if (!cell.isArray() || cell.size()!=2 || cell.at(0).type!=J::Type::Number || cell.at(1).type!=J::Type::Number ||
                        !scrp::Json::readUInt64(cell.at(0),x) || !scrp::Json::readUInt64(cell.at(1),y) ||
                        x>=uint64_t(next.rules_.width) || y>=uint64_t(next.rules_.height)) throw std::runtime_error("Invalid saved settlement site");
                    sites.push_back({SettlementSite::Active,int(x),int(y)});
                }
                if (sites.back().state==SettlementSite::Unused) throw std::runtime_error("Invalid empty settlement site suffix");
            }
        }
        if (root.contains("embassies")) {
            if (!root["embassies"].isArray()) throw std::runtime_error("Invalid saved embassies");
            for (const auto& entry:root["embassies"].array) {
                uint64_t owner=0;
                if (!scrp::Json::readUInt64(entry,owner) || !owner || owner>=rules_.civilizations.size() || !next.embassies_.insert(int(owner)).second)
                    throw std::runtime_error("Invalid saved embassy owner");
            }
        }
        if (root.contains("peace_treaties")) {
            const auto& treaties=root["peace_treaties"];if (!treaties.isArray()) throw std::runtime_error("Invalid saved peace treaties");
            for (const auto& pair:treaties.array) {
                uint64_t first=0,second=0;
                if (!pair.isArray() || (pair.size()!=2 && (pair.size()!=3 || pair.at(2).type!=J::Type::Bool)) ||
                    !scrp::Json::readUInt64(pair.at(0),first) || !scrp::Json::readUInt64(pair.at(1),second) ||
                    first>=second || second>=rules_.civilizations.size() ||
                    !next.peaceTreaties_.emplace(std::make_pair(int(first),int(second)),pair.size()==3 && pair.at(2).boolean).second)
                    throw std::runtime_error("Invalid saved peace treaty");
            }
        }
        if (root.contains("hostilities")) {
            const auto& rows=root["hostilities"];
            if (!rows.isArray()) throw std::runtime_error("Invalid saved hostilities");
            for (const auto& row:rows.array) {
                uint64_t observer=0,other=0;
                if (!row.isArray() || row.size()!=4 || !scrp::Json::readUInt64(row.at(0),observer) ||
                    !scrp::Json::readUInt64(row.at(1),other) || observer==other || observer>=rules_.civilizations.size() ||
                    other>=rules_.civilizations.size() || !next.participant(int(observer)) || !next.participant(int(other)) ||
                    row.at(2).type!=J::Type::Bool || row.at(3).type!=J::Type::Bool || (!row.at(2).boolean && !row.at(3).boolean) ||
                    !next.hostilities_.emplace(std::make_pair(int(observer),int(other)),Hostility{row.at(2).boolean,row.at(3).boolean}).second)
                    throw std::runtime_error("Invalid saved hostility");
            }
        }
        auto shipYear=[&](const J& item,const char* key) -> int64_t {
            const auto& v=item[key];uint64_t n=0;
            if (v.type==J::Type::Number && v.number<0) return integer(item,key,INT32_MIN,-1);
            if (scrp::Json::readUInt64(v,n) && n<=INT64_MAX) return int64_t(n);
            throw std::runtime_error("Invalid spacecraft year");
        };
        auto loadShip=[&](const J& item,int owner) {
            if ((owner && !next.participant(owner)) || next.spacecraft_.count(owner) || !item["parts"].isArray() ||
                item["launched"].type!=J::Type::Bool) throw std::runtime_error("Invalid saved spacecraft owner");
            auto& ship=next.spacecraft_[owner];ship.launched=item["launched"].boolean;
            for (const auto& p:item["parts"].array) {
                if (!p.isArray() || p.size()!=3) throw std::runtime_error("Invalid saved spacecraft part");
                std::array<int,3> part{};
                for (size_t i=0;i<part.size();++i) {
                    uint64_t n=0;if (!scrp::Json::readUInt64(p.at(i),n) || n>31) throw std::runtime_error("Invalid spacecraft part coordinates");
                    part[i]=int(n);
                }
                if (std::find(rules_.rivalShipLayout.begin(),rules_.rivalShipLayout.end(),part)==rules_.rivalShipLayout.end() ||
                    !ship.parts.emplace(std::make_pair(part[0],part[1]),part[2]).second)
                    throw std::runtime_error("Unknown or duplicate spacecraft mounting point");
            }
            if (item.contains("arrival")) ship.arrival=shipYear(item,"arrival");
            if (item.contains("departure")) ship.departure=shipYear(item,"departure");
            if (((ship.launched || !ship.parts.empty()) && !ship.arrival) ||
                (ship.departure && (!ship.launched || *ship.departure>*ship.arrival || *ship.departure>next.year_)))
                throw std::runtime_error("Invalid spacecraft flight");
        };
        if (root.contains("rival_spacecraft")) {
            const auto& fleet=root["rival_spacecraft"];
            if (!fleet.isArray()) throw std::runtime_error("Invalid saved rival spacecraft list");
            for (const auto& item:fleet.array) loadShip(item,integer(item,"owner",1,int(rules_.civilizations.size())-1));
        }
        if (root.contains("player_spacecraft")) {
            const auto& item=root["player_spacecraft"];integer(item,"owner",0,0);loadShip(item,0);
            std::array<uint64_t,6> counts{};
            for (const auto& entry:next.spacecraft_.at(0).parts) {
                const int t=entry.second;++counts[t<3 ? 0 : t<5 ? t-2 : t-3];
            }
            for (int i=0;i<6;++i) if (counts[i]!=next.spaceship_[i] &&
                (counts[i]>next.spaceship_[i] || next.nextShipFitting(next.spacecraft_.at(0),i)))
                throw std::runtime_error("Inconsistent spacecraft inventory");
        } else if (std::any_of(next.spaceship_.begin(),next.spaceship_.end(),[](auto n){return n!=0;}) || next.spaceshipLanding_) {
            // Version 0.77 stored fitted counts but did not record physical mounts.
            auto& ship=next.spacecraft_[0];
            for (int i=0;i<6;++i) for (uint64_t n=0;n<next.spaceship_[i];++n) {
                const auto* p=next.nextShipFitting(ship,i);if (!p) break;
                ship.parts.emplace(std::make_pair((*p)[0],(*p)[1]),(*p)[2]);
            }
            ship.launched=next.spaceshipLanding_.has_value();
            const int years=next.shipStatistics().flightTenths/10;
            ship.arrival=ship.launched ? next.spaceshipLanding_->year : next.year_>INT64_MAX-years ? INT64_MAX : next.year_+years;
        }
        if (root.contains("space_arrival")) {
            const auto& item=root["space_arrival"];SpaceArrival arrival;
            arrival.owner=integer(item,"owner",0,int(rules_.civilizations.size())-1);arrival.year=shipYear(item,"year");
            if ((arrival.owner && !next.participant(arrival.owner)) || arrival.year>next.year_ ||
                item["pending"].type!=J::Type::Bool || item["resume_owners"].type!=J::Type::Bool || item["continued"].type!=J::Type::Bool)
                throw std::runtime_error("Invalid saved space arrival");
            arrival.pending=item["pending"].boolean;arrival.resumeOwners=item["resume_owners"].boolean;
            if ((arrival.pending && arrival.year!=next.year_) || (arrival.resumeOwners && !arrival.pending))
                throw std::runtime_error("Invalid saved arrival decision");
            if (arrival.pending) {
                const auto* ship=next.spacecraft(arrival.owner);
                if (!ship || !ship->launched || ship->arrival!=arrival.year)
                    throw std::runtime_error("Missing spacecraft for pending arrival");
            }
            next.spaceArrival_=arrival;next.continuedAfterLimit_=item["continued"].boolean;
        }
        if (root.contains("surprise_attacks")) {
            const auto& plans=root["surprise_attacks"];
            if (!plans.isArray()) throw std::runtime_error("Invalid saved surprise attack plans");
            for (const auto& plan:plans.array) {
                uint64_t owner=0;
                if (!plan.isArray() || plan.size()!=2 || !scrp::Json::readUInt64(plan.at(0),owner) ||
                    !owner || owner>=rules_.civilizations.size() || !next.participant(int(owner)) ||
                    !next.atPeace(0,int(owner)) || plan.at(1).type!=J::Type::Bool ||
                    !next.surpriseAttacks_.emplace(int(owner),plan.at(1).boolean).second)
                    throw std::runtime_error("Invalid saved surprise attack");
            }
        }
        if (root.contains("nuclear_warnings")) {
            const auto& owners=root["nuclear_warnings"];
            if (!owners.isArray()) throw std::runtime_error("Invalid saved nuclear warnings");
            for (const auto& v:owners.array) {
                uint64_t owner;
                if (!scrp::Json::readUInt64(v,owner) || !owner || owner>=rules_.civilizations.size() ||
                    !next.participant(int(owner)) || !next.nuclearWarnings_.insert(int(owner)).second)
                    throw std::runtime_error("Invalid saved nuclear warning owner");
            }
        }
        if (root.contains("rival_contacts")) {
            const auto& rows=root["rival_contacts"];
            if (!rows.isArray()) throw std::runtime_error("Invalid rival contacts");
            for (const auto& row:rows.array) {
                uint64_t a=0,b=0;
                if (!row.isArray() || row.size()!=3 || !scrp::Json::readUInt64(row.at(0),a) ||
                    !scrp::Json::readUInt64(row.at(1),b) || !a || a>=b || b>=rules_.civilizations.size() ||
                    row.at(2).type!=J::Type::Bool || !next.participant(int(a)) || !next.participant(int(b)) ||
                    next.eliminated(int(a)) || next.eliminated(int(b)) ||
                    !next.pairContacts_.emplace(std::make_pair(int(a),int(b)),PairContact{row.at(2).asBool()}).second)
                    throw std::runtime_error("Invalid saved rival contact");
            }
        }
        if (root.contains("dos_rival_treaties")) {
            const auto& rows=root["dos_rival_treaties"];
            if (!next.dosTribeFlags_ || !rows.isArray()) throw std::runtime_error("Invalid DOS treaty table");
            for (const auto& row:rows.array) {
                uint64_t owner=0,flags=0;
                if (!row.isArray() || row.size()!=2 || !scrp::Json::readUInt64(row.at(0),owner) || !owner || owner>=8 ||
                    !next.participant(int(owner)) || next.eliminated(int(owner)) ||
                    !scrp::Json::readUInt64(row.at(1),flags) || (flags&~uint64_t(0x17)) ||
                    !next.dosRivalTreaties_.emplace(int(owner),int(flags)).second)
                    throw std::runtime_error("Invalid DOS treaty");
            }
        }
        if (root.contains("diplomatic_contacts")) {
            const auto& contacts=root["diplomatic_contacts"];
            if (!contacts.isArray()) throw std::runtime_error("Invalid saved diplomatic contacts");
            for (const auto& entry:contacts.array) {
                std::set<std::string> fields;
                if (!entry.isObject()) throw std::runtime_error("Invalid saved diplomatic contact");
                for (const auto& field:entry.object)
                    if ((field.first!="owner" && field.first!="turn" && field.first!="received" && field.first!="defer_turns") || !fields.insert(field.first).second)
                        throw std::runtime_error("Unknown or duplicate saved contact field");
                const int owner=integer(entry,"owner",1,int(rules_.civilizations.size())-1);uint64_t turn=0;
                if (!scrp::Json::readUInt64(entry["turn"],turn) || turn>next.turn_ || entry["received"].type!=J::Type::Bool ||
                    !next.contacts_.emplace(owner,DiplomaticContact{turn,entry["received"].boolean}).second)
                    throw std::runtime_error("Invalid saved diplomatic contact");
                if(entry.contains("defer_turns")) {
                    uint64_t delay=0;if(!entry["received"].boolean || !scrp::Json::readUInt64(entry["defer_turns"],delay)) throw std::runtime_error("Invalid saved contact deferral");
                    next.contacts_[owner].defer=delay;
                }
            }
        }
        next.powerRankings_.assign(rules_.competition.slots.size(), 0);
        if (root.contains("power_rankings")) {
            const auto& ranks = root["power_rankings"];
            const auto count = next.powerRankings_.size();
            if (!rules_.powerStandings.enabled || !rules_.generation.native || !ranks.isArray() || ranks.size() != count)
                throw std::runtime_error("Invalid saved power rankings");
            std::set<int> assigned;
            for (size_t i = 0; i < count; ++i) {
                const auto& value = ranks.at(i);
                uint64_t rank = 0;
                if (value.type != J::Type::Number || !scrp::Json::readUInt64(value, rank) || rank > count)
                    throw std::runtime_error("Invalid saved power rank");
                next.powerRankings_[i] = int(rank);
                if (rank && !assigned.insert(int(rank)).second && !next.dosTribeFlags_)
                    throw std::runtime_error("Duplicate saved power rank");
            }
            if (!next.dosTribeFlags_ && !assigned.empty() && assigned.size() != count)
                throw std::runtime_error("Inconsistent saved power rankings");
            // Pre-roster saves cannot associate a valid physical rank with an owner.
            if (next.participants_.empty()) std::fill(next.powerRankings_.begin(), next.powerRankings_.end(), 0);
        }
        next.readReplacementState(root);
        if (root.contains("power_history")) {
            const auto& samples=root["power_history"];
            const auto& p=rules_.powerStandings;
            if (!samples.isArray() || !p.enabled || !rules_.generation.native || samples.size()>size_t(p.graphSamples))
                throw std::runtime_error("Invalid saved power history");
            for (const auto& row:samples.array) {
                uint64_t index=0;
                if (!row.isArray() || row.size()!=1+rules_.competition.slots.size() ||
                    !scrp::Json::readUInt64(row.at(0),index) || index>=uint64_t(p.graphSamples) ||
                    index>next.turn_/p.turnsPerSample || (!next.powerHistory_.empty() && index<=next.powerHistory_.rbegin()->first))
                    throw std::runtime_error("Invalid saved power sample");
                auto& values=next.powerHistory_[unsigned(index)];
                for (size_t i=1;i<row.size();++i) {
                    uint64_t value=0;
                    if (!scrp::Json::readUInt64(row.at(i),value) || value>255) throw std::runtime_error("Invalid saved graph value");
                    values.push_back(uint8_t(value));
                }
            }
        }
        for (const auto& player:next.participants_) {
            const auto generations=next.generation(player.owner);
            for (size_t i=1;i<=generations;++i) {
                const auto* end=next.succession(player.owner,i+1);
                const auto& after=end ? end->previous : player.civilization;
                if (next.succession(player.owner,i)->civilization!=after &&
                    std::none_of(next.replacements_.begin(),next.replacements_.end(),[&](const auto& r){return r.owner==player.owner && r.generation==i;}))
                    throw std::runtime_error("Inconsistent saved successor identity");
            }
        }
        if(root.contains("eliminations")) {
            if(!rules_.rivalElimination.enabled || !rules_.generation.native || !root["eliminations"].isArray() || root["eliminations"].size()>next.participants_.size()+next.civilWars_.size()) throw std::runtime_error("Invalid saved eliminations");
            std::set<std::pair<int,size_t>> losses;
            for(const auto& row:root["eliminations"].array) {
                CivilizationLoss loss;
                if(!row.isObject() || row.object.size()!=3u+row.contains("reason")+row.contains("generation")) throw std::runtime_error("Invalid saved elimination entry");
                loss.owner=integer(row,"owner",1,int(rules_.civilizations.size())-1);
                uint64_t index=0;
                if(row.contains("generation") && (!scrp::Json::readUInt64(row["generation"],index) || index>next.generation(loss.owner))) throw std::runtime_error("Invalid saved loss generation");
                loss.generation=size_t(index);
                loss.captor=row.contains("captor") && row["captor"].type==J::Type::Null ? -1 : integer(row,"captor",0,int(rules_.civilizations.size())-1);
                if(loss.captor<0 && !rules_.civilizationLifecycle.nonMilitaryLoss) throw std::runtime_error("Unavailable saved unattributed loss");
                if(row.contains("reason")) {
                    loss.reason=row["reason"].asString();
                    const bool imported=loss.reason=="dos" && next.dosTribeFlags_ && !loss.generation;
                    if(!rules_.replacementSearch.enabled || (!imported && loss.reason!="no_site" && loss.reason!="variant_used")) throw std::runtime_error("Invalid saved elimination reason");
                }
                const auto* end=next.succession(loss.owner,loss.generation+1);
                if(!scrp::Json::readUInt64(row["turn"],loss.turn) || loss.turn>next.turn_ || (!next.eliminations_.empty() && loss.turn<next.eliminations_.back().turn) || loss.owner==loss.captor || !next.participant(loss.owner) || (loss.captor>=0 && !next.participant(loss.captor)) || !losses.emplace(loss.owner,loss.generation).second || next.eliminated(loss.captor) ||
                   !next.withinGeneration(loss.owner,loss.generation,loss.turn) ||
                   (loss.reason=="variant_used" && !next.replacementVariantUsed(loss.owner,loss.generation,end ? end->previous : next.participant(loss.owner)->civilization)) ||
                   (loss.reason.empty() && !permanentRivalLoss(rules_.rivalElimination,loss.turn,next.difficulty_,false,false,false)) ||
                   std::any_of(next.replacements_.begin(),next.replacements_.end(),[&](const auto& r){return r.owner==loss.owner && r.generation==loss.generation && r.turn>loss.turn;}))
                    throw std::runtime_error("Invalid saved elimination history");
                next.eliminations_.push_back(loss);
                if(end) continue;
                if(std::any_of(next.units_.begin(),next.units_.end(),[&](const Unit& u){return u.owner==loss.owner;}) ||
                   std::any_of(next.cities_.begin(),next.cities_.end(),[&](const City& c){return c.owner==loss.owner;}) ||
                   next.foreignTreasuries_.count(loss.owner) || next.foreignEconomies_.count(loss.owner) || next.foreignResearch_.count(loss.owner) ||
                   next.startingKnowledge_.count(loss.owner) || next.rivalExploration_.count(loss.owner) || next.rivalMissionRequests_.count(loss.owner) ||
                   next.embassies_.count(loss.owner) || next.contacts_.count(loss.owner) || next.conquestOwner_==loss.owner ||
                   std::any_of(next.peaceTreaties_.begin(),next.peaceTreaties_.end(),[&](const auto& pair){return pair.first.first==loss.owner || pair.first.second==loss.owner;}))
                    throw std::runtime_error("Inconsistent saved eliminated civilization");
                const auto borrowed=next.foreignKnowledge_.find(loss.owner);
                if(borrowed!=next.foreignKnowledge_.end() && (!rules_.replacementKnowledge.enabled || borrowed->second.empty() ||
                   std::any_of(borrowed->second.begin(),borrowed->second.end(),[&](const auto& id){return !next.replacementKnowledgeEligible(id);})))
                    throw std::runtime_error("Inconsistent saved replacement knowledge");
                (void)next.researchAdvanceCount(loss.owner);
            }
        }
        if(root.contains("pending_elimination")) {
            const auto& row=root["pending_elimination"];auto& pending=next.pendingElimination_;
            if(!row.isObject() || row.object.size()!=2) throw std::runtime_error("Invalid saved pending elimination");
            pending.owner=integer(row,"owner",1,int(rules_.civilizations.size())-1);pending.captor=integer(row,"captor",0,0);
            if(!rules_.rivalElimination.enabled || !rules_.generation.native || !next.participant(pending.owner) || next.eliminated(pending.owner) ||
               next.conquestOwner_!=pending.owner || !next.conquestChoice() ||
               std::any_of(next.cities_.begin(),next.cities_.end(),[&](const City& c){return c.owner==pending.owner;}) ||
               (!rules_.replacementSearch.enabled && !permanentRivalLoss(rules_.rivalElimination,next.turn_,next.difficulty_,false,false,false)))
                throw std::runtime_error("Unavailable saved pending elimination");
        }
        if (root.contains("audience")) {
            const auto& pending=root["audience"];std::set<std::string> fields;
            if (!pending.isObject()) throw std::runtime_error("Invalid saved audience");
            for (const auto& field:pending.object)
                if ((field.first!="owner" && field.first!="received" && field.first!="offer" && field.first!="target" && field.first!="gold" && field.first!="waive_tribute" && field.first!="diplomat_visit" && field.first!="pact_demand" && field.first!="exchange_payment") || !fields.insert(field.first).second)
                    throw std::runtime_error("Unknown or duplicate saved audience field");
            if (!rules_.diplomacy.enabled || pending["received"].type!=J::Type::Bool) throw std::runtime_error("Invalid saved audience");
            next.audience_={integer(pending,"owner",1,int(rules_.civilizations.size())-1),pending["received"].boolean};
            if (pending.contains("diplomat_visit")) {
                if (!next.audience_.received || pending["diplomat_visit"].type!=J::Type::Bool) throw std::runtime_error("Invalid saved diplomat visit");
                next.audience_.diplomatVisit=pending["diplomat_visit"].boolean;
            }
            if (pending.contains("waive_tribute")) {
                if (!next.audience_.received || pending["waive_tribute"].type!=J::Type::Bool) throw std::runtime_error("Invalid treaty assessment");
                next.audience_.waiveTribute=pending["waive_tribute"].boolean;
            }
            const bool intervention=pending["offer"].str=="aid" || pending["offer"].str=="crusade";
            const bool breakPact=pending["offer"].str=="cancel_pact",hire=pending["offer"].str=="hire_quote";
            if (intervention || breakPact || hire) {
                next.audience_.target=integer(pending,"target",1,int(rules_.civilizations.size())-1);
                if ((intervention && !root.contains("pending_turn")) || !next.campaignCouncil() || !next.participant(next.audience_.target) ||
                    next.audience_.target==next.audience_.owner || !next.atPeace(hire ? next.audience_.owner : 0,next.audience_.target))
                    throw std::runtime_error("Invalid saved intervention");
            } else if (pending.contains("target")) throw std::runtime_error("Unexpected diplomatic target");
            if(pending.contains("offer")) {
                if(!rules_.peaceMeeting.enabled || (!next.audience_.received && !intervention) || pending["offer"].type!=J::Type::String ||
                    !std::set<std::string>{"peace","tribute","refused","provoked","existing","signed","senate","exchange","advances","aid","crusade","cancel_pact","demand_advance","gift_advance","gift_cash","surrender","settled","terms","partners","hire_quote"}.count(pending["offer"].str)) throw std::runtime_error("Invalid saved peace offer");
                next.audience_.offer=pending["offer"].str;
            }
            if (pending.contains("pact_demand")) {
                if (next.audience_.offer!="cancel_pact" || pending["pact_demand"].type!=J::Type::Bool)
                    throw std::runtime_error("Invalid saved diplomatic demand");
                next.audience_.pactDemand=pending["pact_demand"].boolean;
            }
            if(pending.contains("gold") && !scrp::Json::readUInt64(pending["gold"],next.audience_.gold)) throw std::runtime_error("Invalid saved tribute");
            const bool signedTreaty=next.audience_.offer=="signed" || next.audience_.offer=="senate";
            const auto& offer=next.audience_.offer;
            const bool settled=offer=="settled" || offer=="terms" || offer=="partners" || hire;
            const bool technology=offer=="demand_advance" || offer=="gift_advance";
            const bool cash=offer=="gift_cash" || offer=="surrender";
            if ((hire && (next.audience_.gold<100 || next.audience_.gold>499950 || next.audience_.gold%50)) || ((technology || cash || settled) && !next.campaignCouncil()) ||
                (technology && next.audienceTechnology()<0) ||
                (cash && next.audience_.gold>next.money(next.audience_.owner)) ||
                (offer=="gift_cash" && (!next.audience_.gold || next.audience_.gold%50)) ||
                (offer=="surrender" && next.audience_.gold!=next.money(next.audience_.owner)))
                throw std::runtime_error("Invalid saved diplomatic concession");
            const bool existing=offer=="existing";
            const bool trading=next.audience_.offer=="exchange" || next.audience_.offer=="advances";
            if (pending.contains("exchange_payment")) {
                const auto& payment=pending["exchange_payment"];
                if (offer!="advances" || payment.type!=J::Type::String || (!payment.str.empty() &&
                    (rules_.technology(payment.str)<0 || !next.knows(payment.str) || next.knows(payment.str,next.audience_.owner))))
                    throw std::runtime_error("Invalid saved diplomatic exchange payment");
                next.audience_.exchangePayment=payment.str;
            }
            if (trading && (!next.rules_.rivalCouncil.enabled || next.audienceAdvances().empty()))
                throw std::runtime_error("Unavailable saved technology exchange");
            const auto history=next.contacts_.find(next.audience_.owner);
            if((signedTreaty && (history==next.contacts_.end() || !history->second.received || history->second.turn!=next.turn_ || history->second.defer!=rules_.peaceMeeting.treatyDelay)) ||
                (next.audience_.offer=="senate" && !rules_.peaceMeeting.senate.count(next.government_)) ||
                ((!next.audience_.offer.empty() && !signedTreaty && !existing && !trading && !intervention && !breakPact && offer!="demand_advance" && offer!="tribute" && !(offer=="peace" && next.audience_.diplomatVisit) && !settled) && next.atPeace(0,next.audience_.owner)))
                throw std::runtime_error("Inconsistent saved peace proposal");
            if((next.audience_.offer=="tribute" ? !next.audience_.gold || next.audience_.gold>=next.money_ : next.audience_.offer=="aid" ? next.audience_.gold!=std::clamp<uint64_t>(next.money(next.audience_.owner)/100,1,10)*50 : !cash && !hire && next.audience_.gold!=0) ||
                ((signedTreaty || existing || settled) && !next.atPeace(0,next.audience_.owner)) ||
                ((!signedTreaty && !intervention && !settled && !next.audience_.diplomatVisit && !next.contactDue(next.audience_.owner)) || next.conquestChoice())) throw std::runtime_error("Unavailable saved audience");
        }
        if(root.contains("sight_probe")) {
            if(!rules_.contactScheduling || !scrp::Json::readUInt64(root["sight_probe"],next.sightProbe_) || !next.sightProbe_ || next.audience_.owner<0)
                throw std::runtime_error("Invalid saved sight contact");
            const auto* probe=next.unit(next.sightProbe_);
            if(!probe || probe->transport || rules_.units[size_t(probe->type)].domain!=Domain::Land || !rules_.terrains[size_t(next.tile(probe->x,probe->y)->terrain)].land ||
                (probe->owner && probe->owner!=next.audience_.owner)) throw std::runtime_error("Invalid saved contact unit");
            bool neighbor=false;
            for(const auto& other:next.units_) {
                if(other.owner==(probe->owner ? 0 : next.audience_.owner) && !other.transport &&
                    sightContactEligible(Domain::Land,rules_.units[size_t(other.type)].domain,true,rules_.terrains[size_t(next.tile(other.x,other.y)->terrain)].land))
                    for(const auto& d:rules_.rivalOpening.directions)
                        if(next.wrap(int64_t(probe->x)+d.first)==other.x && probe->y+d.second==other.y) neighbor=true;
            }
            if(!neighbor) throw std::runtime_error("Unavailable saved contact neighbor");
        }
        if(root.contains("pending_turn")) {
            const auto& phase=root["pending_turn"];auto& p=next.pendingTurn_;std::set<std::string> names;
            std::set<std::string> fields={"stage","cursor","started","threat","order","visited","postures","events"};
            if (phase.contains("owner_slot")) {
                fields.insert("owner_slot");
                p.owner=integer(phase,"owner_slot",1,int(rules_.competition.slots.size()));
                if (!next.participant(p.owner) || next.eliminated(p.owner) || next.audience_.owner!=p.owner)
                    throw std::runtime_error("Inconsistent saved turn owner");
            }
            if (phase.contains("round_part")) {
                fields.insert("round_part");
                const auto* human=next.participant(0);
                if (!human || p.owner<0 || phase["stage"].asInt()!=int(UnitPass::Roster))
                    throw std::runtime_error("Invalid human turn boundary");
                p.part=p.owner<human->slot ? RoundPart::BeforeInput : RoundPart::AfterInput;
                if (phase["round_part"].asString()!=(p.part==RoundPart::BeforeInput ? "before_input" : "after_input"))
                    throw std::runtime_error("Inconsistent saved round part");
            }
            const bool intervention=next.audience_.target>=0;
            if(!rules_.contactScheduling || !phase.isObject() || (!intervention && !next.sightProbe_) || next.audience_.owner<0 ||
               (p.part!=RoundPart::BeforeInput && (next.turn_==UINT64_MAX || !Limits::allows(limits_.turns,next.turn_+1))))
                throw std::runtime_error("Unavailable saved turn continuation");
            for(const auto& field:phase.object) if(!fields.count(field.first) || !names.insert(field.first).second) throw std::runtime_error("Unknown or duplicate turn field");
            if(names!=fields || phase["started"].type!=J::Type::Bool || phase["threat"].type!=J::Type::Bool || !phase["order"].isArray() || !phase["visited"].isArray() || !phase["postures"].isArray() || !phase["events"].isArray())
                throw std::runtime_error("Invalid saved turn continuation");
            p.stage=UnitPass(integer(phase,"stage",int(UnitPass::Settlers),int(UnitPass::Roster)));p.started=phase["started"].boolean;p.threat=phase["threat"].boolean;std::set<EntityId> unique;
            if (p.stage==UnitPass::Roster && p.owner<0) throw std::runtime_error("Missing owner for saved unit roster");
            std::optional<uint64_t> previousSlot;
            for(const auto& row:phase["order"].array) {
                EntityId id=0;if(!scrp::Json::readUInt64(row,id) || !id || id>=next.nextId_ || !unique.insert(id).second) throw std::runtime_error("Invalid saved unit order");
                if(const auto* queued=next.unit(id)) {
                    if (p.stage==UnitPass::Roster) {
                        if (next.unitPass(*queued)==UnitPass::None || (previousSlot && queued->rosterSlot<=*previousSlot))
                            throw std::runtime_error("Invalid saved roster order");
                        previousSlot=queued->rosterSlot;
                    }
                    const auto role=rules_.rivalSelection.roles.find(rules_.units[size_t(queued->type)].id);
                    if(!queued->owner || (p.owner>=0 && queued->owner!=p.owner) || !next.participant(queued->owner) || (p.stage!=UnitPass::Roster && queued->transport) ||
                        (p.stage==UnitPass::Settlers && !rules_.units[size_t(queued->type)].foundCity) ||
                        (p.stage==UnitPass::Military && (rules_.units[size_t(queued->type)].domain!=Domain::Land || role==rules_.rivalSelection.roles.end() || (role->second!=1 && role->second!=2))))
                        throw std::runtime_error("Invalid saved rival unit queue");
                }
                p.order.push_back(id);
            }
            if (!rules_.generation.native || (p.stage==UnitPass::Settlers && !rules_.rivalOpening.enabled) || (p.stage==UnitPass::Military && !rules_.rivalLand.enabled))
                throw std::runtime_error("Disabled saved rival phase");
            if (intervention) {
                uint64_t cursor=0;
                if (next.sightProbe_ || p.stage!=UnitPass::Roster || p.started || p.threat || !p.order.empty() ||
                    !scrp::Json::readUInt64(phase["cursor"],cursor) || cursor || phase["visited"].size() || phase["postures"].size())
                    throw std::runtime_error("Invalid saved pre-roster audience");
            } else {
                uint64_t cursor=0;if(!scrp::Json::readUInt64(phase["cursor"],cursor) || cursor>=p.order.size()) throw std::runtime_error("Invalid saved turn cursor");p.cursor=size_t(cursor);
                if(p.order[p.cursor]!=next.sightProbe_) throw std::runtime_error("Inconsistent saved turn contact");
                const auto* active=next.unit(next.sightProbe_);
                if(!active || !active->owner || !next.participant(active->owner) || (p.stage==UnitPass::Settlers && !rules_.units[size_t(active->type)].foundCity) ||
                    (p.stage==UnitPass::Military && rules_.units[size_t(active->type)].domain!=Domain::Land)) throw std::runtime_error("Invalid saved active rival");
            }
            for(const auto& row:phase["visited"].array) {
                uint64_t cell=0;if(!scrp::Json::readUInt64(row,cell) || cell>=next.tiles_.size() || !p.visited.insert(size_t(cell)).second) throw std::runtime_error("Invalid saved movement path");
            }
            if(!p.started && !p.visited.empty()) throw std::runtime_error("Unstarted saved movement path");
            for(const auto& row:phase["postures"].array) {
                uint64_t owner=0,region=0,value=0;
                if(p.stage==UnitPass::Settlers || !row.isArray() || row.size()!=3 || !scrp::Json::readUInt64(row.at(0),owner) || !owner || owner>=rules_.civilizations.size() || (p.owner>=0 && int(owner)!=p.owner) || next.eliminated(int(owner)) ||
                    !scrp::Json::readUInt64(row.at(1),region) || region>=next.tiles_.size() || !scrp::Json::readUInt64(row.at(2),value) || (value>3 && value!=5) ||
                    !p.postures.emplace(std::make_pair(int(owner),size_t(region)),int(value)).second) throw std::runtime_error("Invalid saved regional posture");
            }
            for (const auto& row:phase["events"].array) next.turnEvents_.push_back(decodeEvent(row,next.rules_));
        } else if(next.sightProbe_ && next.unit(next.sightProbe_)->owner) throw std::runtime_error("Missing saved rival phase");
        const bool conquered=rules_.conquestVictory.enabled && rules_.generation.native && next.conquestReady();
        for (const auto& u:next.units_) if (u.activity==Activity::Working && u.moves>0) {
            const auto& phase=next.pendingTurn_;
            if (phase.stage!=UnitPass::Roster || !next.canActInRoster(u,next.unitPass(u)) ||
                phase.owner!=u.owner || u.moves!=next.unitMovement(u) ||
                std::find(phase.order.begin()+phase.cursor,phase.order.end(),u.id)==phase.order.end())
                throw std::runtime_error("Invalid saved worker movement");
        }
        if (root.contains("year_limit")) {
            const auto& boundary=root["year_limit"];uint64_t decision=0;
            const int last=rules_.retirement.finalYear(next.difficulty_);
            const bool pending=boundary.contains("pending");
            const bool resumeOwners=boundary.contains("resume_owners");
            if (!rules_.retirement.yearLimit || !boundary.isObject() || boundary.size()!=2u+pending+resumeOwners ||
                (resumeOwners && (boundary["resume_owners"].type!=J::Type::Bool || !boundary["resume_owners"].boolean ||
                    !next.campaignTurns_ || !next.participant(0) || (boundary["continued"].boolean && !pending))) ||
                (pending && (boundary["pending"].type!=J::Type::Bool || !boundary["pending"].boolean || !boundary["continued"].boolean || !next.spaceArrival_)) ||
                !scrp::Json::readUInt64(boundary["turn"],decision) || !decision || decision>next.turn_ ||
                boundary["continued"].type!=J::Type::Bool || next.year_<last ||
                (decision==next.turn_ && next.year_!=last) ||
                ((pending || !boundary["continued"].boolean) && (decision!=next.turn_ || next.turnPending() ||
                 next.audience_.owner>=0 || next.conquestChoice())))
                throw std::runtime_error("Invalid saved year-limit decision");
            if (!boundary["continued"].boolean && rules_.generation.native && rules_.civilizationLifecycle.humanDefeat && next.humanDefeatReady())
                throw std::runtime_error("Unavailable saved year-limit decision");
            next.yearLimitTurn_=decision;next.continuedAfterLimit_=boundary["continued"].boolean;next.deadlinePending_=pending;
            next.deadlineResumeOwners_=resumeOwners;
        }
        if(root.contains("outcome")) {
            const auto& result=root["outcome"];uint64_t ended=0;
            if(!result.isObject() || result.object.size()!=2 || !scrp::Json::readUInt64(result["turn"],ended) ||
               ended!=next.turn_ || next.turnPending() || next.audience_.owner>=0 || next.conquestChoice())
                throw std::runtime_error("Invalid saved game outcome");
            const auto kind=result["kind"].asString();
            if (next.awaitingYearLimitChoice() && kind!="year_limit" && kind!="space_victory" && kind!="space_loss") throw std::runtime_error("Unresolved year-limit decision");
            if (kind=="defeat" && ended && rules_.civilizationLifecycle.humanDefeat && rules_.generation.native && next.humanDefeatReady())
                next.outcome_=GameOutcome::Defeat;
            else if (kind=="conquest" && ended && conquered && (ended>next.eliminations_.back().turn ||
                     ended==UINT64_MAX || !Limits::allows(limits_.turns,ended+1))) next.outcome_=GameOutcome::Conquest;
            else if (kind=="retired" && !conquered && next.canRetire()) next.outcome_=GameOutcome::Retired;
            else if ((kind=="space_victory" || kind=="space_loss") && !conquered && next.spaceArrival_ &&
                    !next.spaceArrival_->pending && next.spaceArrival_->year==next.year_ && (kind=="space_loss")==bool(next.spaceArrival_->owner))
                next.outcome_=next.spaceArrival_->owner ? GameOutcome::SpaceLoss : GameOutcome::SpaceVictory;
            else if (kind=="year_limit" && !conquered && next.yearLimitTurn_==ended &&
                    next.year_==rules_.retirement.finalYear(next.difficulty_) && !(next.spaceArrival_ && next.spaceArrival_->pending))
                next.outcome_=GameOutcome::YearLimit;
            else throw std::runtime_error("Unavailable saved game outcome");
        } else if (conquered) {
            if (root["rules"].contains("conquest_victory") || next.turnPending() || next.audience_.owner>=0 || next.conquestChoice())
                throw std::runtime_error("Missing saved conquest outcome");
            // Older campaigns could keep playing after their final recorded loss.
            next.outcome_=GameOutcome::Conquest;
            if (next.turn_==next.eliminations_.back().turn) next.finishConquestRound();
        }
        const auto& knowledge=root["knowledge"];
        if (next.campaignTurns_) {
            if (root["setup"].contains("next_historian")) {
                if (!scrp::Json::readUInt64(root["setup"]["next_historian"],next.nextHistorianTurn_) || !next.nextHistorianTurn_)
                    throw std::runtime_error("Invalid saved historian schedule");
            } else next.nextHistorianTurn_=std::max(next.turn_,uint64_t(next.rules_.campaignDifficulty.historianStart));
        } else next.nextHistorianTurn_=0;
        if (knowledge.contains("city_phase")) {
            const auto& phase=knowledge["city_phase"];uint64_t slot;
            if (!next.campaignTurns_ || !next.researchDecision_ || !next.participant(0) || next.turnPending() ||
                next.gameOver() || next.awaitingYearLimitChoice() || next.audience_.owner>=0 || !phase.isObject() ||
                !scrp::Json::readUInt64(phase["next_slot"],slot) || !phase["grown"].isArray() ||
                phase["advice"].type!=J::Type::String) throw std::runtime_error("Invalid saved city research phase");
            if (std::none_of(next.cities_.begin(),next.cities_.end(),[&](const City& c) {
                return !c.owner && (c.planningSlot>=slot || (slot && c.planningSlot==slot-1));
            })) throw std::runtime_error("Saved research phase is outside the human city slots");
            next.scienceResumeSlot_=slot;next.scienceRecommendation_=phase["advice"].str;
            if (!next.scienceRecommendation_.empty() && rules_.technology(next.scienceRecommendation_)<0)
                throw std::runtime_error("Unknown saved science advice");
            std::set<EntityId> distinct;
            for (const auto& value:phase["grown"].array) {
                uint64_t id;
                if (!scrp::Json::readUInt64(value,id) || !distinct.insert(id).second ||
                    std::none_of(next.cities_.begin(),next.cities_.end(),[&](const City& c){return c.id==id && !c.owner && c.planningSlot<slot;}))
                    throw std::runtime_error("Invalid growing city in saved research phase");
                next.growingDuringResearch_.push_back(id);
            }
        }
        if (root.contains("reduced_hut_sites")) {
            const auto& sites=root["reduced_hut_sites"];
            if (!sites.isArray()) throw std::runtime_error("Invalid village fertility list");
            for (const auto& value:sites.array) {
                uint64_t index=0;
                if (!scrp::Json::readUInt64(value,index) || index>=next.tiles_.size() || !next.huts_.count(size_t(index)) ||
                    !next.reducedHutSites_.insert(size_t(index)).second) throw std::runtime_error("Invalid village fertility site");
            }
        } else for (const auto& c:next.cities_) next.updateHutSites(c.x,c.y,true);
        if (root.contains("pending_tribe")) {
            if (!scrp::Json::readUInt64(root["pending_tribe"],next.pendingTribe_) || !next.pendingTribe_)
                throw std::runtime_error("Invalid tribal settlement choice");
            const auto* explorer=next.unit(next.pendingTribe_);
            if (!explorer || explorer->owner || explorer->transport || next.rules_.units[size_t(explorer->type)].domain==Domain::Air ||
                next.gameOver() || next.cityAt(explorer->x,explorer->y) || next.hasHut(explorer->x,explorer->y) ||
                !next.rules_.terrains[size_t(next.tile(explorer->x,explorer->y)->terrain)].land)
                throw std::runtime_error("Invalid tribal settlement explorer");
        }
        if (!root.contains("land_claims")) for (const auto& unit:next.units_)
            next.tiles_[size_t(unit.y)*next.rules_.width+unit.x].landClaim=unit.owner;
        if (root.contains("land_claims")) {
            const auto& claims=root["land_claims"];
            if (!claims.isArray()) throw std::runtime_error("Invalid land claims");
            std::set<size_t> seen;
            for (const auto& cell:claims.array) {
                uint64_t at=0,owner=0;
                if (!cell.isArray() || cell.size()!=2 || !scrp::Json::readUInt64(cell.at(0),at) ||
                    at>=next.tiles_.size() || !scrp::Json::readUInt64(cell.at(1),owner) ||
                    owner>uint64_t(next.barbarianOwner()) || !seen.insert(size_t(at)).second)
                    throw std::runtime_error("Invalid claimed tile");
                next.tiles_[size_t(at)].landClaim=int(owner);
            }
        }
        next.updateVision();
        if (next.campaignTurns_) for (auto& c:next.cities_) if (c.owner && !c.lastSeenPopulation)
            c.lastSeenPopulation=next.tile(c.x,c.y)->explored ? c.population : 0;
        if (rules_.coastalSight.enabled && savedSight.size()!=next.units_.size()) {
            next.scanCoast(0,false);
            for (auto& u:next.units_) if (auto it=savedSight.find(u.id);it!=savedSight.end()) u.seenBy=std::move(it->second);
        }
        const auto& scoreRules=rules_.civilizationScore;
        const bool hadScoringRules=root["rules"].contains("civilization_score");
        auto validPeaceDuration=[&](uint64_t count,uint64_t turn,bool pending) {
            // Repeated DOS loads can advance the saved 16-bit peace clock without advancing the turn.
            const uint64_t allowance=(next.dosTribeFlags_ ? uint64_t(UINT16_MAX) : 0)+(pending ? 1 : 0);
            return count<=turn || count-turn<=allowance;
        };
        if (root.contains("peace_turns")) {
            if (!scoreRules.enabled || !scrp::Json::readUInt64(root["peace_turns"],next.peaceTurns_) ||
                !validPeaceDuration(next.peaceTurns_,next.turn_,next.turnPending()))
                throw std::runtime_error("Invalid saved peace duration");
        } else if (scoreRules.enabled && hadScoringRules) throw std::runtime_error("Missing saved peace duration");
        const bool ordinaryResult=next.yearLimitTurn_.has_value() || next.spaceArrival_.has_value() || next.outcome_==GameOutcome::Retired;
        if (root.contains("civilization_score")) {
            const auto& value=root["civilization_score"];
            // DOS retains the scored flag even if the winning ship no longer exists.
            if (!ordinaryResult && next.dosTribeFlags_ && value.type==J::Type::Null) next.continuedAfterLimit_=true;
            if (!scoreRules.enabled || (!ordinaryResult && !next.continuedAfterLimit_)) throw std::runtime_error("Unexpected saved civilization score");
            if (value.type==J::Type::Null) {
                if (!next.continuedAfterLimit_) throw std::runtime_error("Missing original civilization score");
            } else {
                CivilizationScore s;
                if (!value.isObject() || value.size()!=7 ||
                    !scrp::Json::readUInt64(value["citizens"],s.citizens) || !scrp::Json::readUInt64(value["wonders"],s.wonders) ||
                    !scrp::Json::readUInt64(value["pollution"],s.pollution) || !scrp::Json::readUInt64(value["future"],s.future) ||
                    !scrp::Json::readUInt64(value["peace_turns"],s.peaceTurns) || !scrp::Json::readUInt64(value["ship_population"],s.shipPopulation) ||
                    !validPeaceDuration(s.peaceTurns,next.yearLimitTurn_.value_or(next.turn_),false) || s.pollution>next.tiles_.size() || s.wonders>rules_.buildings.size())
                    throw std::runtime_error("Invalid saved civilization score");
                s.shipSuccess=unsigned(integer(value,"ship_success",0,100));
                (void)civilizationRating(s.total(scoreRules),next.difficulty_,scoreRules);
                next.recordedScore_=s;
            }
        } else if (scoreRules.enabled && ordinaryResult) {
            if (hadScoringRules) throw std::runtime_error("Missing saved civilization score");
            next.recordCivilizationScore();
        }
        if (next.audience_.owner>=0 && next.audience_.offer!="aid" && next.audience_.offer!="crusade" && !next.canMeet(next.audience_.owner)) throw std::runtime_error("Unavailable saved emissary");
        if (next.governmentChoice_ && (next.conquestChoice() || next.audience_.owner>=0 || next.governmentChoices().empty() ||
            (next.turn_%uint64_t(rules_.governmentTransition.period) && !next.avoidsAnarchy())))
            throw std::runtime_error("Unavailable saved government choice");
        std::unordered_set<size_t> assigned;
        for (const auto& c:next.cities_) for (const auto& p:c.workers)
            if (!next.workable(c,p.first,p.second) || !assigned.insert(size_t(p.second)*next.rules_.width+p.first).second)
                throw std::runtime_error("Unavailable or shared saved worker tile");
        next.readHistory(root);
        next.allocatedNameSlots_.clear();
        if (root.contains("allocated_city_name_slots")) {
            const auto& names=root["allocated_city_name_slots"];
            if (!names.isArray()) throw std::runtime_error("Invalid saved city name slots");
            for (const auto& name:names.array) if (name.type!=J::Type::String || name.str.empty() || !next.allocatedNameSlots_.insert(name.str).second)
                throw std::runtime_error("Invalid or duplicate city name slot");
        } else {
            // Older campaigns preserve founding order and identity in their replay.
            for (const auto& e:next.history_.events) if (e.kind==HistoryKind::Found || e.kind==HistoryKind::Existing)
                next.allocatedNameSlots_.insert(next.nextCityName(e.nation).first);
            if (next.allocatedNameSlots_.empty()) for (const auto& c:next.cities_) next.cancelCityNaming(c.owner);
        }
        *this = std::move(next); error.clear(); return true;
    } catch (const std::exception& e) { error = e.what(); return false; }
}
bool Game::save(const scrp::SaveStore& store, const std::string& name, std::string& error,const std::vector<TurnEvent>& news,SavedCourtView court) const {
    if (tiles_.empty()) { error = "No game in progress"; return false; }
    std::string output;
    auto data=snapshot();
    put(data,"fame_id",text(fameId_));
    if (court.row || court.greeting!=-1) {
        if (audience_.owner<0 || court.row<0 || court.row>int(rules_.technologies.size()+16) ||
            court.greeting < -1 || court.greeting>3 || (court.greeting>=0 && !audience_.received)) {error="Invalid audience view";return false;}
        auto view=object();put(view,"row",num(court.row));put(view,"greeting",num(court.greeting));
        put(data,"court_view",std::move(view));
    }
    if (!news.empty()) {
        auto reports=array();for (const auto& event:news) reports.array.push_back(encodeEvent(event));
        put(data,"unread_reports",std::move(reports));
    }
    if (!scrp::Json::stringify(data, output, &error)) return false;
    if (!store.writeAtomic(name, output)) { error = "Could not write save"; return false; }
    error.clear(); return true;
}
bool Game::load(const scrp::SaveStore& store, const std::string& name, std::string& error,std::vector<TurnEvent>* news,SavedCourtView* court) {
    scrp::JsonValue value;if (!store.read(name,value,&error)) return false;
    if (!value.contains("fame_id")) {
        // Loading the same pre-0.50 save twice must not enter it twice.
        std::string serialized;
        if (!scrp::Json::stringify(value,serialized,&error)) return false;
        uint64_t hash=14695981039346656037ULL;
        for (unsigned char c:serialized) hash=(hash^c)*1099511628211ULL;
        std::string id(32,'0');
        for (size_t i=32;i>16;--i) {id[i-1]="0123456789abcdef"[hash&15];hash>>=4;}
        put(value,"fame_id",text(id));
    }
    std::vector<TurnEvent> pending;
    if (value.contains("unread_reports")) {
        // The saved world may have different dimensions from the current session.
        try {
            const auto& reports=value["unread_reports"];
            if (!reports.isArray()) throw std::runtime_error("Invalid saved campaign reports");
            Rules bounds;
            const auto& world=value["setup"]["world"];
            bounds.width=integer(world,"width",1,INT32_MAX);bounds.height=integer(world,"height",1,INT32_MAX);
            for (const auto& row:reports.array) pending.push_back(decodeEvent(row,bounds));
        } catch (const std::exception& e) {error=e.what();return false;}
    }
    SavedCourtView view;
    if (value.contains("court_view")) try {
        const auto& node=value["court_view"];
        if (!node.isObject() || node.size()!=2 || !value["audience"].isObject()) throw std::runtime_error("Invalid saved audience view");
        view.row=integer(node,"row",0,int(rules_.technologies.size()+16));view.greeting=integer(node,"greeting",-1,3);
        if (view.greeting>=0 && !value["audience"]["received"].boolean) throw std::runtime_error("Invalid saved greeting");
    } catch (const std::exception& e) {error=e.what();return false;}
    if (!restore(value,error)) return false;
    if (court) *court=view;
    if (news) *news=std::move(pending);
    return true;
}
} // namespace firstdawn
