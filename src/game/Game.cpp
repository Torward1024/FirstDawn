#include "Game.h"
#include "scrp/Rng.h"
#include "scrp/Utf8.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <unordered_set>
#include <array>

namespace firstdawn {
namespace {
using J = scrp::JsonValue;
J num(double n) { J value; value.type = J::Type::Number; value.number = n; return value; }
J text(const std::string& s) { J value; value.type = J::Type::String; value.str = s; return value; }
J array() { J value; value.type = J::Type::Array; return value; }
J object() { J value; value.type = J::Type::Object; return value; }
void put(J& value, const char* key, J field) { value.object.emplace_back(key, std::move(field)); }
int integer(const J& value, const char* key, int lo, int hi) {
    const auto& v = value[key];
    if (v.type != J::Type::Number || !std::isfinite(v.number) || std::floor(v.number) != v.number || v.number < lo || v.number > hi)
        throw std::runtime_error(std::string("Invalid save field: ") + key);
    return v.asInt();
}
std::string signature(const J& value) {
    std::string result, error;
    if (!scrp::Json::stringify(value, result, &error)) throw std::runtime_error(error);
    return result;
}
uint64_t add(uint64_t a, uint64_t b) {
    if (b > UINT64_MAX - a) throw std::runtime_error("City counter overflow");
    return a+b;
}
uint64_t multiply(uint64_t a, uint64_t b) {
    if (b && a > UINT64_MAX/b) throw std::runtime_error("City counter overflow");
    return a*b;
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
            for (const auto* key:{"specialists","specialist_cycle","population_per_step"}) eraseField(cityField.second,key);
    return rules;
}
std::vector<std::pair<int,int>> rankedCityTiles(const Game& game,const City& city,const std::unordered_set<size_t>& claimed) {
    const auto& rules=game.rules();
    struct Candidate { int x,y;long double score; };
    std::vector<Candidate> candidates;std::unordered_set<size_t> seen;
    for (const auto& offset:rules.economy.radius) {
        const int x=game.wrap(int64_t(city.x)+offset.first);const int64_t y=int64_t(city.y)+offset.second;
        if (y<0 || y>=rules.height) continue;
        const auto* tile=game.tile(x,int(y));
        if (!tile || !tile->explored || game.cityAt(x,int(y))) continue;
        const size_t index=size_t(y)*rules.width+x;
        if (claimed.count(index) || !seen.insert(index).second) continue;
        const auto values=game.tileYield(x,int(y));long double score=0;
        for (size_t i=0;i<3;++i) score+=static_cast<long double>(values[i])*rules.economy.priority[i];
        candidates.push_back({x,int(y),score});
    }
    std::stable_sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.score>b.score;});
    std::vector<std::pair<int,int>> result;
    for (const auto& tile:candidates) result.emplace_back(tile.x,tile.y);
    return result;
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
    return std::any_of(units_.begin(),units_.end(),[](const Unit& unit) {
        return unit.activity==Activity::Active && unit.moves>0;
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
std::array<uint64_t,3> Game::tileYield(int x,int y,bool center) const {
    std::array<uint64_t,3> out{};
    const auto* cell=tile(x,y);if (!cell) return out;
    const auto& terrain=rules_.terrains[size_t(cell->terrain)];
    for (size_t i=0;i<3;++i) {
        out[i]=terrain.yield[i];
        if (i==0 && cell->irrigation) out[i]=add(out[i],terrain.work[1].bonus);
        if (i==1 && cell->mine) out[i]=add(out[i],terrain.work[2].bonus);
        if (i==2 && cell->road) out[i]=add(out[i],terrain.work[0].bonus);
        if (center) out[i]=std::max(out[i],rules_.economy.centerMinimum[i]);
        if (out[i]>=rules_.economy.despotismThreshold) --out[i];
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
        return u.x==city.x && u.y==city.y && (u.activity==Activity::Sentry || u.activity==Activity::Fortified);
    });
}
std::vector<CityOutput> Game::cityOutputs(bool economy) const {
    std::vector<CityOutput> result;
    std::unordered_set<size_t> claimed;
    for (const auto& c : cities_) claimed.insert(size_t(c.y)*rules_.width+c.x);
    // Preserve manual assignments before allocating any automatically managed city.
    for (const auto& c:cities_) if (c.manualWorkers)
        for (const auto& p:c.workers) claimed.insert(size_t(p.second)*rules_.width+p.first);
    for (const auto& c : cities_) {
        CityOutput out;
        if (economy) {
            const auto center = tileYield(c.x,c.y,true);
            out.food=center[0]; out.shields=center[1]; out.trade=center[2];
        }
        if (c.manualWorkers) out.worked=c.workers;
        else {
            out.worked=rankedCityTiles(*this,c,claimed);
            out.worked.resize(size_t(std::min<uint64_t>(c.population,out.worked.size())));
        }
        for (const auto& p:out.worked) {
            claimed.insert(size_t(p.second)*rules_.width+p.first);
            if (economy) {
                const auto values=tileYield(p.first,p.second);
                out.food=add(out.food,values[0]);out.shields=add(out.shields,values[1]);out.trade=add(out.trade,values[2]);
            }
        }
        out.specialists[0]=c.population-out.worked.size()-c.specialistRoles.size();
        for (const auto& entry:c.specialistRoles) ++out.specialists[size_t(entry.second)];
        if (!economy) { result.push_back(std::move(out));continue; }
        uint64_t* specialistOutputs[]={&out.luxuries,&out.taxes,&out.science};
        for (size_t role=0;role<3;++role) for (size_t i=0;i<3;++i)
            *specialistOutputs[i]=add(*specialistOutputs[i],multiply(out.specialists[role],rules_.economy.specialists[role].yield[i]));
        out.consumption=multiply(c.population,rules_.economy.foodPerCitizen);
        uint64_t supported = 0;
        for (const auto& u : units_) if (u.home==c.id) {
            ++supported; out.consumption=add(out.consumption,rules_.units[u.type].foodSupport);
        }
        const uint64_t upkeep = supported > c.population ? supported-c.population : 0;
        out.shields = upkeep < out.shields ? out.shields-upkeep : 0;
        out.foodBox=add(rules_.economy.foodBoxBase,multiply(c.population,rules_.economy.foodBoxPerCitizen));
        result.push_back(std::move(out));
    }
    for (size_t i=0;i<cities_.size();++i) {
        auto blocked=claimed;
        for (const auto& p:result[i].worked) blocked.erase(size_t(p.second)*rules_.width+p.first);
        result[i].available=rankedCityTiles(*this,cities_[i],blocked);
    }
    return result;
}
bool Game::workable(const City& c,int x,int y) const {
    const auto* target=tile(x,y);
    if (!target || !target->explored || cityAt(x,y)) return false;
    for (const auto& p:rules_.economy.radius) if (wrap(int64_t(c.x)+p.first)==x && int64_t(c.y)+p.second==y) return true;
    return false;
}
void Game::normalizeWorkers() {
    std::unordered_set<size_t> claimed;
    for (auto& c:cities_) if (c.manualWorkers) {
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
PopulationSummary Game::population() const {
    PopulationSummary result;const auto outputs=cityOutputs(false);
    for (size_t i=0;i<cities_.size();++i) {
        const auto size=cities_[i].population;result.citizens=add(result.citizens,size);
        result.workers=add(result.workers,outputs[i].worked.size());
        for (size_t role=0;role<3;++role) result.specialists[role]=add(result.specialists[role],outputs[i].specialists[role]);
        if (result.inhabitants) {
            try {
                // n*(n+1)/2 without overflowing either factor before division.
                const uint64_t a=size%2 ? size : size/2,b=size%2 ? size/2+1 : size+1;
                *result.inhabitants=add(*result.inhabitants,multiply(multiply(a,b),rules_.economy.populationPerStep));
            } catch (const std::exception&) { result.inhabitants.reset(); }
        }
    }
    return result;
}
CityOutput Game::cityOutput(EntityId id,bool economy) const {
    const auto outputs = cityOutputs(economy);
    for (size_t i=0;i<cities_.size();++i) if (cities_[i].id==id) return outputs[i];
    return {};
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
    u.work=Work::None;u.workRemaining=0;u.workTerrain=-1;u.activity=Activity::Active;
}
const WorkRule& Game::workRule(Work kind,int terrain) const {
    return kind==Work::Pollution ? rules_.improvements.pollutionCleanup : rules_.terrains[size_t(terrain)].work[size_t(kind)-1];
}
void Game::workStep(Unit& u,bool recordEvent) {
    auto& cell=tiles_[size_t(u.y)*rules_.width+u.x];
    const auto kind=u.work;
    if (cell.terrain!=u.workTerrain || cityAt(u.x,u.y) ||
        (kind==Work::Road && cell.road) || (kind==Work::Irrigation && cell.irrigation) || (kind==Work::Mine && cell.mine) || (kind==Work::Pollution && !cell.pollution)) {
        u.moves=0;cancelWork(u);return;
    }
    const auto& spec=workRule(kind,cell.terrain);
    if (!spec.turns) { u.moves=0;cancelWork(u);return; }
    if (kind==Work::Irrigation && spec.result<0 && !irrigationWater(u.x,u.y)) { u.moves=0;cancelWork(u);return; }
    u.moves=0;
    u.workRemaining-=std::min(u.workRemaining,rules_.units[size_t(u.type)].workPerTurn);
    if (u.workRemaining) return;
    if (kind==Work::Pollution) cell.pollution=false;
    else if (spec.result>=0) { cell.terrain=spec.result;cell.irrigation=false;cell.mine=false; }
    else if (kind==Work::Road) cell.road=true;
    else if (kind==Work::Irrigation) { cell.irrigation=true;cell.mine=false; }
    else { cell.mine=true;cell.irrigation=false; }
    if (recordEvent) turnEvents_.push_back({"notice.work_complete",{{"job",workName(kind)},{"unit",std::to_string(u.id)}}});
    cancelWork(u);
}
void Game::advanceWork() {
    for (auto& u:units_) if (u.activity==Activity::Working) workStep(u);
    // Another worker may have completed or converted this cell later in saved order.
    for (auto& u:units_) if (u.activity==Activity::Working) {
        const auto& cell=*tile(u.x,u.y);
        if (cell.terrain!=u.workTerrain || cityAt(u.x,u.y) ||
            (u.work==Work::Road && cell.road) || (u.work==Work::Irrigation && cell.irrigation) || (u.work==Work::Mine && cell.mine) || (u.work==Work::Pollution && !cell.pollution)) {
            u.moves=0;cancelWork(u);
        }
    }
}
void Game::advanceCities() {
    const auto outputs = cityOutputs();
    std::vector<EntityId> grown;
    auto event = [&](const char* key,const City& city,const std::string& item = {}) {
        turnEvents_.push_back({key,{{"city",city.name},{"population",std::to_string(city.population)},{"item",item}}});
    };
    for (size_t i=0;i<cities_.size();++i) {
        auto& c = cities_[i]; const auto& out = outputs[i];
        money_=add(money_,out.taxes);research_=add(research_,out.science);
        const uint64_t oldPopulation=c.population;
        if (out.food >= out.consumption) {
            c.food=add(c.food,out.food-out.consumption);
            if (c.food>=out.foodBox && c.population<UINT64_MAX && Limits::allows(limits_.population,c.population+1)) {
                ++c.population; c.food=0; event("notice.city_growth",c);
            } else if (c.food>=out.foodBox) c.food=out.foodBox;
        } else {
            const auto deficit = out.consumption-out.food;
            if (deficit<=c.food) c.food-=deficit;
            else { c.food=0; if (c.population>1) { --c.population; event("notice.city_starvation",c); } }
        }
        const auto& unitRule=rules_.units.at(size_t(rules_.unit(c.production)));
        c.shields=add(c.shields,out.shields);
        if (c.shields >= unitRule.cost) {
            if (c.population <= unitRule.populationCost) { c.shields=unitRule.cost; event("notice.production_population",c); }
            else if (!Limits::allows(limits_.units,uint64_t(units_.size())+1)) { c.shields=unitRule.cost; event("notice.production_unit_limit",c); }
            else {
                if (nextId_==UINT64_MAX) throw std::runtime_error("Entity id overflow during city production");
                const int type=rules_.unit(c.production);
                units_.push_back({nextId_++,type,c.x,c.y,rules_.units[size_t(type)].movement,Activity::Active,c.id});
                c.population-=unitRule.populationCost;c.shields=0;event("notice.unit_built",c,c.production);
            }
        }
        if (c.manualWorkers && c.population>oldPopulation) grown.push_back(c.id);
    }
    normalizeWorkers();
    for (auto& c:cities_) if (std::find(grown.begin(),grown.end(),c.id)!=grown.end()) {
        for (const auto& p:cityOutput(c.id,false).available) if (std::find(c.workers.begin(),c.workers.end(),p)==c.workers.end()) {
            c.workers.push_back(p);break;
        }
    }
}
void Game::newGame(uint32_t seed) {
    if (!Limits::allows(limits_.mapWidth, rules_.width) || !Limits::allows(limits_.mapHeight, rules_.height) ||
        !Limits::allows(limits_.mapTiles, uint64_t(rules_.width) * rules_.height) || !Limits::allows(limits_.units, 1))
        throw std::runtime_error("Starting world exceeds limits.json");
    if (size_t(rules_.width) > tiles_.max_size() / size_t(rules_.height)) throw std::runtime_error("Map allocation size overflow");
    seed_ = seed; turn_ = money_ = research_ = 0; nextId_ = 1; units_.clear(); cities_.clear(); noticeArguments_.clear(); turnEvents_.clear();
    tiles_.assign(size_t(rules_.width) * rules_.height, {});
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
    // A safe starting area is a development-generator policy, not a DOS algorithm.
    for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
        const int x = wrap(rules_.startX + dx), y = rules_.startY + dy;
        if (tile(x, y)) tiles_[size_t(y) * rules_.width + x].terrain = rules_.terrain("grassland");
    }
    const int type = rules_.unit(rules_.source["start_unit"].asString());
    units_.push_back({nextId_++, type, rules_.startX, rules_.startY, rules_.units[type].movement});
    updateVision();
}
void Game::updateVision() {
    for (auto& t : tiles_) t.visible = false;
    auto reveal = [&](int cx, int cy, int radius) {
        const int minY = int(std::max<int64_t>(0, int64_t(cy) - radius)), maxY = int(std::min<int64_t>(rules_.height - 1, int64_t(cy) + radius));
        int64_t minX = int64_t(cx) - radius, maxX = int64_t(cx) + radius;
        if (rules_.wrapX && int64_t(radius) * 2 + 1 >= rules_.width) { minX = 0; maxX = rules_.width - 1; }
        if (!rules_.wrapX) { minX = std::max<int64_t>(0, minX); maxX = std::min<int64_t>(rules_.width - 1, maxX); }
        for (int y = minY; y <= maxY; ++y) for (int64_t wx = minX; wx <= maxX; ++wx) {
            const int x = wrap(wx); auto& t = tiles_[size_t(y) * rules_.width + x]; t.explored = t.visible = true;
        }
    };
    for (const auto& u : units_) reveal(u.x, u.y, rules_.units[u.type].sight);
    for (const auto& c : cities_) reveal(c.x, c.y, rules_.citySight);
}
bool Game::apply(const Command& command, std::string& message) {
    noticeArguments_.clear();
    auto fail = [&](const char* reason) { message = reason; return false; };
    if (tiles_.empty()) return fail("notice.no_game");
    if (command.order == Order::EndTurn) {
        if (turn_ == std::numeric_limits<uint64_t>::max() || !Limits::allows(limits_.turns, turn_ + 1)) return fail("notice.turn_limit");
        // Publish a whole turn only after all city/counter updates succeed.
        Game next = *this; next.turnEvents_.clear();
        try {
            next.advanceCities();++next.turn_;
            for (auto& u:next.units_) u.moves=rules_.units[u.type].movement;
            next.advanceWork();
        }
        catch (const std::exception&) { return fail("notice.economy_overflow"); }
        if (!Limits::allows(limits_.money,next.money_)) return fail("notice.money_limit");
        if (!Limits::allows(limits_.research,next.research_)) return fail("notice.research_limit");
        next.updateVision(); *this = std::move(next); message = "notice.new_turn"; return true;
    }
    if (command.order == Order::Production) {
        auto city = std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==command.city;});
        if (city==cities_.end() || rules_.unit(command.name)<0) return fail("notice.invalid_production");
        city->production=command.name; noticeArguments_={{"city",city->name}};
        message="notice.production_changed"; return true;
    }
    if (command.order==Order::WorkTile || command.order==Order::AutoWorkers || command.order==Order::CycleSpecialist) {
        auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.id==command.city;});
        if (city==cities_.end()) return fail("notice.unknown_city");
        noticeArguments_={{"city",city->name}};
        if (command.order==Order::AutoWorkers) {
            city->manualWorkers=false;city->workers.clear();city->specialistRoles.clear();message="notice.workers_auto";return true;
        }
        CityOutput current;
        try { current=cityOutput(city->id,false); }
        catch (const std::exception&) { return fail("notice.economy_overflow"); }
        if (command.order==Order::CycleSpecialist) {
            if (command.citizen>=city->population-current.worked.size()) return fail("notice.not_specialist");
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
    if (it == units_.end()) return fail("notice.no_unit");
    if (command.order == Order::Activate) { cancelWork(*it); message="notice.unit_active"; return true; }
    if (it->activity!=Activity::Active) return fail("notice.unit_inactive");
    if (it->moves <= 0) return fail("notice.no_movement");
    if (command.order==Order::Sentry || command.order==Order::Fortify) {
        it->activity=command.order==Order::Sentry ? Activity::Sentry : Activity::Fortified;
        it->moves=0; message="notice.unit_waiting"; return true;
    }
    if (command.order == Order::Skip) { it->moves = 0; message = "notice.skipped"; return true; }
    if (command.order==Order::Road || command.order==Order::Irrigate || command.order==Order::Mine || command.order==Order::CleanPollution) {
        const Work kind=command.order==Order::Road ? Work::Road : command.order==Order::Irrigate ? Work::Irrigation : command.order==Order::Mine ? Work::Mine : Work::Pollution;
        noticeArguments_={{"job",workName(kind)}};
        if (!rules_.units[size_t(it->type)].workPerTurn) return fail("notice.not_worker");
        const auto& cell=*tile(it->x,it->y);
        const auto& spec=workRule(kind,cell.terrain);
        if (cityAt(it->x,it->y)) return fail("notice.work_city");
        if (!spec.turns) return fail("notice.work_unavailable");
        if (kind==Work::Pollution && !cell.pollution) return fail("notice.no_pollution");
        if ((kind==Work::Road && cell.road) || (kind==Work::Irrigation && cell.irrigation) || (kind==Work::Mine && cell.mine))
            return fail("notice.work_exists");
        if (kind==Work::Irrigation && spec.result<0 && !irrigationWater(it->x,it->y)) return fail("notice.no_water");
        it->activity=Activity::Working;it->work=kind;it->workTerrain=cell.terrain;it->workRemaining=spec.turns;
        workStep(*it,false);
        message=it->work==Work::None ? "notice.work_complete" : "notice.work_started";return true;
    }
    if (command.order == Order::Move) {
        if (command.dx < -1 || command.dx > 1 || command.dy < -1 || command.dy > 1 || (command.dx == 0 && command.dy == 0)) return fail("notice.invalid_direction");
        const int x = wrap(int64_t(it->x) + command.dx), y = it->y + command.dy;
        const Tile* target = tile(x, y);
        if (!target) return fail("notice.world_edge");
        const auto& terrain = rules_.terrains[target->terrain];
        if (!terrain.land) return fail("notice.needs_ship");
        const int cost = target->road && tile(it->x,it->y)->road ? rules_.improvements.roadMovement : terrain.movement * 3;
        if (cost > it->moves && !(rules_.allowFirstStep && it->moves == rules_.units[it->type].movement)) {
            it->moves = 0; message = "notice.insufficient_movement"; return true;
        }
        it->x = x; it->y = y; it->moves = std::max(0, it->moves - cost);
        updateVision(); message = "terrain." + terrain.id; return true;
    }
    if (command.order == Order::FoundCity) {
        if (!rules_.units[it->type].foundCity) return fail("notice.cannot_found");
        if (cityAt(it->x, it->y)) return fail("notice.city_exists");
        if (!rules_.terrains[tile(it->x, it->y)->terrain].land) return fail("notice.land_city");
        const auto name = command.name.empty() ? suggestedCityName() : command.name;
        if (!scrp::Utf8::valid(name) || !Limits::allows(limits_.cityNameBytes, name.size()) || std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; }))
            return fail("notice.invalid_name");
        if (!Limits::allows(limits_.cities, uint64_t(cities_.size()) + 1) || !Limits::allows(limits_.population, 1)) return fail("notice.city_limit");
        if (nextId_ == std::numeric_limits<EntityId>::max()) return fail("notice.id_overflow");
        City city; city.id=nextId_++; city.x=it->x; city.y=it->y; city.name=name; city.production=rules_.economy.defaultProduction;
        cities_.push_back(std::move(city));
        improveCityTile(it->x,it->y);
        for (auto& u:units_) if (u.activity==Activity::Working && u.x==it->x && u.y==it->y) cancelWork(u);
        units_.erase(it); updateVision();normalizeWorkers(); noticeArguments_ = {{"city", name}}; message = "notice.city_founded"; return true;
    }
    return fail("notice.unsupported_order");
}
std::string Game::suggestedCityName() const {
    for (const auto& name : rules_.cityNames) {
        if (std::none_of(cities_.begin(), cities_.end(), [&](const City& c) { return c.name == name; })) return name;
    }
    return rules_.cityNames.front() + " " + std::to_string(cities_.size() + 1);
}
scrp::JsonValue Game::snapshot() const {
    auto root = object(); put(root, "schema_version", num(1)); put(root, "rules", rules_.source);
    put(root, "turn", scrp::Json::uint64Value(turn_)); put(root, "money", scrp::Json::uint64Value(money_));
    put(root,"research",scrp::Json::uint64Value(research_));
    put(root, "seed", num(seed_)); put(root, "next_id", scrp::Json::uint64Value(nextId_));
    auto tiles = array();
    for (const auto& t : tiles_) {
        auto node=array();node.array={text(rules_.terrains[t.terrain].id),num(t.explored ? 1 : 0),
            num(t.road ? 1 : 0),num(t.irrigation ? 1 : 0),num(t.mine ? 1 : 0),num(t.pollution ? 1 : 0)};
        tiles.array.push_back(std::move(node));
    }
    put(root, "tiles", std::move(tiles)); auto units = array();
    for (const auto& u : units_) {
        auto node = object(); put(node, "id", scrp::Json::uint64Value(u.id)); put(node, "type", text(rules_.units[u.type].id));
        put(node, "x", num(u.x)); put(node, "y", num(u.y)); put(node, "moves", num(u.moves));
        put(node, "activity", text(u.activity == Activity::Sentry ? "sentry" : u.activity == Activity::Fortified ? "fortified" : u.activity==Activity::Working ? "working" : "active"));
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
        J walls; walls.type = J::Type::Bool; walls.boolean = c.walls; put(node, "walls", walls); cities.array.push_back(std::move(node));
        auto& saved = cities.array.back();
        put(saved,"food",scrp::Json::uint64Value(c.food)); put(saved,"shields",scrp::Json::uint64Value(c.shields)); put(saved,"production",text(c.production));
        auto labor=object(),workers=array(),specialists=array();put(labor,"mode",text(c.manualWorkers ? "manual" : "automatic"));
        for (const auto& p:c.workers) { auto coordinate=array();coordinate.array={num(p.first),num(p.second)};workers.array.push_back(std::move(coordinate)); }
        for (const auto& p:c.specialistRoles) { auto entry=object();put(entry,"index",scrp::Json::uint64Value(p.first));put(entry,"type",text(specialistName(p.second)));specialists.array.push_back(std::move(entry)); }
        put(labor,"tiles",std::move(workers));put(labor,"specialists",std::move(specialists));put(saved,"labor",std::move(labor));
    }
    put(root, "cities", std::move(cities)); return root;
}
bool Game::restore(const scrp::JsonValue& root, std::string& error) {
    try {
        Game next(rules_, limits_);
        integer(root, "schema_version", 1, 1);
        const auto oldRules=beforeWorkers(rules_.source);
        const bool legacy=!root["rules"].contains("improvements") && signature(root["rules"])==signature(beforeImprovements(oldRules));
        const bool oldWorkers=!root["rules"]["cities"]["economy"].contains("specialists") && signature(root["rules"])==signature(oldRules);
        if (!legacy && !oldWorkers && signature(root["rules"]) != signature(rules_.source)) throw std::runtime_error("Save uses a different ruleset");
        if (!scrp::Json::readUInt64(root["turn"], next.turn_) || !Limits::allows(limits_.turns, next.turn_) ||
            !scrp::Json::readUInt64(root["money"], next.money_) || !Limits::allows(limits_.money, next.money_) ||
            !scrp::Json::readUInt64(root["next_id"], next.nextId_) || next.nextId_ == 0)
            throw std::runtime_error("Invalid save counters or limits exceeded");
        if (root.contains("research") && !scrp::Json::readUInt64(root["research"],next.research_)) throw std::runtime_error("Invalid saved research counter");
        if (!Limits::allows(limits_.research,next.research_)) throw std::runtime_error("Saved research exceeds limits.json");
        const auto& seed = root["seed"];
        if (seed.type != J::Type::Number || !std::isfinite(seed.number) || std::floor(seed.number) != seed.number || seed.number < 0 || seed.number > UINT32_MAX)
            throw std::runtime_error("Invalid saved seed");
        next.seed_ = uint32_t(seed.number);
        const auto& tiles = root["tiles"];
        if (!tiles.isArray() || tiles.size() != size_t(rules_.width) * rules_.height) throw std::runtime_error("Invalid saved map dimensions");
        for (const auto& node : tiles.array) {
            if (!node.isArray() || (node.size()!=2 && node.size()!=5 && node.size()!=6) || (legacy && node.size()!=2) || node.at(0).type != J::Type::String || node.at(1).type != J::Type::Number ||
                (node.at(1).number != 0 && node.at(1).number != 1)) throw std::runtime_error("Invalid saved tile");
            const int type = rules_.terrain(node.at(0).str); if (type < 0) throw std::runtime_error("Unknown saved terrain");
            Tile saved{type,node.at(1).number==1,false};
            if (node.size()>=5) {
                bool* flags[]={&saved.road,&saved.irrigation,&saved.mine,&saved.pollution};
                for (size_t i=0;i<node.size()-2;++i) {
                    const auto& flag=node.at(i+2);
                    if (flag.type!=J::Type::Number || (flag.number!=0 && flag.number!=1)) throw std::runtime_error("Invalid saved improvement flag");
                    *flags[i]=flag.number==1;
                }
                const auto& terrain=rules_.terrains[size_t(type)];
                if ((!terrain.land && (saved.road || saved.irrigation || saved.mine || saved.pollution)) || (saved.irrigation && saved.mine) ||
                    (saved.irrigation && (!terrain.work[1].turns || terrain.work[1].result>=0)) ||
                    (saved.mine && (!terrain.work[2].turns || terrain.work[2].result>=0))) throw std::runtime_error("Invalid saved terrain improvements");
            }
            next.tiles_.push_back(saved);
        }
        if (!Limits::allows(limits_.mapWidth, rules_.width) || !Limits::allows(limits_.mapHeight, rules_.height) ||
            !Limits::allows(limits_.mapTiles, tiles.size()) || !root["units"].isArray() || !Limits::allows(limits_.units, root["units"].size()) ||
            !root["cities"].isArray() || !Limits::allows(limits_.cities, root["cities"].size()))
            throw std::runtime_error("Invalid saved entities");
        std::unordered_set<EntityId> ids;
        auto position = [&](const J& node, EntityId& id, int& x, int& y) {
            if (!scrp::Json::readUInt64(node["id"], id) || id == 0 || id >= next.nextId_) throw std::runtime_error("Invalid saved entity id");
            x = integer(node, "x", 0, rules_.width - 1); y = integer(node, "y", 0, rules_.height - 1);
            if (!ids.insert(id).second || !rules_.terrains[next.tile(x, y)->terrain].land) throw std::runtime_error("Invalid entity id or position");
        };
        for (const auto& node : root["units"].array) {
            Unit u; position(node, u.id, u.x, u.y);
            if (node["type"].type != J::Type::String || (u.type = rules_.unit(node["type"].str)) < 0) throw std::runtime_error("Unknown saved unit");
            const auto activity = node["activity"].asString();
            if (activity != "active" && activity != "sentry" && activity != "fortified" && activity!="working") throw std::runtime_error("Invalid saved unit activity");
            u.activity = activity == "sentry" ? Activity::Sentry : activity == "fortified" ? Activity::Fortified : activity=="working" ? Activity::Working : Activity::Active;
            u.moves = integer(node, "moves", 0, rules_.units[u.type].movement);
            if (u.activity==Activity::Working) {
                const auto& task=node["work"];u.work=workKind(task["kind"].asString());
                u.workTerrain=rules_.terrain(task["terrain"].asString());
                if (legacy || !task.isObject() || task["kind"].type!=J::Type::String || task["terrain"].type!=J::Type::String ||
                    u.work==Work::None || u.workTerrain!=next.tile(u.x,u.y)->terrain ||
                    !scrp::Json::readUInt64(task["remaining"],u.workRemaining) || !u.workRemaining || u.moves || !rules_.units[u.type].workPerTurn)
                    throw std::runtime_error("Invalid saved worker task");
                const auto& spec=next.workRule(u.work,u.workTerrain);
                const auto& cell=*next.tile(u.x,u.y);
                if (u.workRemaining>spec.turns || (u.work==Work::Road && cell.road) ||
                    (u.work==Work::Irrigation && cell.irrigation) || (u.work==Work::Mine && cell.mine) || (u.work==Work::Pollution && !cell.pollution)) throw std::runtime_error("Invalid saved worker progress");
            } else if (node.contains("work")) throw std::runtime_error("Task on a non-working unit");
            if (node.contains("home") && !scrp::Json::readUInt64(node["home"],u.home)) throw std::runtime_error("Invalid saved home city");
            next.units_.push_back(u);
        }
        for (const auto& node : root["cities"].array) {
            City c; position(node, c.id, c.x, c.y);
            if (!scrp::Json::readUInt64(node["population"], c.population) || c.population == 0 || !Limits::allows(limits_.population, c.population))
                throw std::runtime_error("Invalid saved population");
            if (node["name"].type != J::Type::String || node["name"].str.empty() || !scrp::Utf8::valid(node["name"].str) || !Limits::allows(limits_.cityNameBytes, node["name"].str.size()) ||
                std::any_of(node["name"].str.begin(), node["name"].str.end(), [](unsigned char ch) { return ch < 32 || ch == 127; }) || next.cityAt(c.x, c.y))
                throw std::runtime_error("Invalid saved city");
            if (node["walls"].type != J::Type::Bool) throw std::runtime_error("Invalid saved walls flag");
            c.name = node["name"].str; c.walls = node["walls"].boolean;
            c.production = rules_.economy.defaultProduction;
            if ((node.contains("food") && !scrp::Json::readUInt64(node["food"],c.food)) ||
                (node.contains("shields") && !scrp::Json::readUInt64(node["shields"],c.shields))) throw std::runtime_error("Invalid saved city stores");
            if (node.contains("production")) {
                if (node["production"].type!=J::Type::String || rules_.unit(node["production"].str)<0) throw std::runtime_error("Invalid saved production");
                c.production=node["production"].str;
            }
            if (node.contains("labor")) {
                const auto& labor=node["labor"];const auto& coordinates=labor["tiles"];
                if (legacy || oldWorkers || !labor.isObject() || labor["mode"].type!=J::Type::String ||
                    (labor["mode"].str!="automatic" && labor["mode"].str!="manual") || !coordinates.isArray() ||
                    coordinates.size()>rules_.economy.radius.size() || coordinates.size()>c.population)
                    throw std::runtime_error("Invalid saved city labor");
                c.manualWorkers=labor["mode"].str=="manual";
                if (!c.manualWorkers && !coordinates.array.empty()) throw std::runtime_error("Explicit workers in an automatic city");
                for (const auto& coordinate:coordinates.array) {
                    if (!coordinate.isArray() || coordinate.size()!=2) throw std::runtime_error("Invalid saved worker coordinate");
                    int xy[2];
                    for (size_t i=0;i<2;++i) {
                        const auto& n=coordinate.at(i);const int maximum=i ? rules_.height-1 : rules_.width-1;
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
            next.cities_.push_back(c);
        }
        for (const auto& u : next.units_) {
            if (u.home && std::none_of(next.cities_.begin(),next.cities_.end(),[&](const City& c){return c.id==u.home;}))
                throw std::runtime_error("Unknown saved home city");
            if (u.activity==Activity::Working && next.cityAt(u.x,u.y)) throw std::runtime_error("Worker task inside a city");
        }
        if (legacy) for (const auto& c:next.cities_) next.improveCityTile(c.x,c.y);
        next.updateVision();
        std::unordered_set<size_t> assigned;
        for (const auto& c:next.cities_) for (const auto& p:c.workers)
            if (!next.workable(c,p.first,p.second) || !assigned.insert(size_t(p.second)*rules_.width+p.first).second)
                throw std::runtime_error("Unavailable or shared saved worker tile");
        *this = std::move(next); error.clear(); return true;
    } catch (const std::exception& e) { error = e.what(); return false; }
}
bool Game::save(const scrp::SaveStore& store, const std::string& name, std::string& error) const {
    if (tiles_.empty()) { error = "No game in progress"; return false; }
    std::string output;
    if (!scrp::Json::stringify(snapshot(), output, &error)) return false;
    if (!store.writeAtomic(name, output)) { error = "Could not write save"; return false; }
    error.clear(); return true;
}
bool Game::load(const scrp::SaveStore& store, const std::string& name, std::string& error) {
    scrp::JsonValue value; return store.read(name, value, &error) && restore(value, error);
}
bool Game::scenario(const scrp::JsonValue& script, std::string& error) {
    if (!script.isObject() || !script["commands"].isArray()) { error = "Invalid scenario"; return false; }
    for (const auto& node : script["commands"].array) {
        Command command{Order::EndTurn}; const auto kind = node["order"].asString();
        if (kind == "move") { command.order = Order::Move; command.dx = node["dx"].asInt(); command.dy = node["dy"].asInt(); }
        else if (kind == "found_city") { command.order = Order::FoundCity; command.name = node["name"].asString(); }
        else if (kind == "skip") command.order = Order::Skip;
        else if (kind == "production") { command.order=Order::Production; command.name=node["item"].asString(); }
        else if (kind == "sentry") command.order=Order::Sentry;
        else if (kind == "fortify") command.order=Order::Fortify;
        else if (kind == "activate") command.order=Order::Activate;
        else if (kind == "road") command.order=Order::Road;
        else if (kind == "irrigate") command.order=Order::Irrigate;
        else if (kind == "mine") command.order=Order::Mine;
        else if (kind == "clean_pollution") command.order=Order::CleanPollution;
        else if (kind == "work_tile") { command.order=Order::WorkTile;command.dx=node["dx"].asInt();command.dy=node["dy"].asInt(); }
        else if (kind == "auto_workers") command.order=Order::AutoWorkers;
        else if (kind == "cycle_specialist") {
            command.order=Order::CycleSpecialist;
            if (!scrp::Json::readUInt64(node["index"],command.citizen)) { error="Invalid scenario specialist index";return false; }
        }
        else if (kind != "end_turn") { error = "Unknown scenario order"; return false; }
        command.unit = units_.empty() ? 0 : units_.front().id;
        if (node.has("unit") && !scrp::Json::readUInt64(node["unit"], command.unit)) { error = "Invalid scenario unit id"; return false; }
        if (node.has("city") && !scrp::Json::readUInt64(node["city"],command.city)) { error="Invalid scenario city id"; return false; }
        const bool accepted = apply(command, error);
        if (accepted != node["accepted"].asBool(true)) { error = "Unexpected scenario result: " + error; return false; }
    }
    for (const auto* name : {"turn", "units", "cities"}) if (script["expect"].has(name)) {
        const uint64_t actual = std::string(name) == "turn" ? turn_ : std::string(name) == "units" ? units_.size() : cities_.size();
        uint64_t expected;
        if (!scrp::Json::readUInt64(script["expect"][name], expected) || expected != actual) { error = std::string("Scenario mismatch: ") + name; return false; }
    }
    error.clear(); return true;
}
} // namespace firstdawn
