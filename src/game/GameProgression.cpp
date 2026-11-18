#include "Game.h"
#include "scrp/Rng.h"
#include <algorithm>
#include <deque>
#include <stdexcept>

namespace firstdawn {
namespace {
uint64_t plus(uint64_t a,uint64_t b) {
    if (b>UINT64_MAX-a) throw std::runtime_error("Progression counter overflow");
    return a+b;
}
}
const std::string& Game::government(int owner) const {
    if (!owner) return government_;
    const auto found=foreignEconomies_.find(owner);
    return found==foreignEconomies_.end() ? rules_.defaultGovernment : found->second.government;
}
const std::array<int,3>& Game::tradeRates(int owner) const {
    if (!owner) return tradeRates_;
    const auto found=foreignEconomies_.find(owner);
    return found==foreignEconomies_.end() ? rules_.economy.tradeRates : found->second.rates;
}
int Game::technologyEffect(const std::string& key,int owner) const {
    int result=0;
    for (const auto& t:rules_.technologies) if (knows(t.id,owner)) result+=effect(t.effects,key);
    return result;
}
bool Game::worldKnows(const std::string& id) const {
    if (knows(id)) return true;
    for (const auto& p:foreignKnowledge_) if (p.second.count(id)) return true;
    return false;
}
bool Game::sameContinent(const City& a,const City& b) const {
    if (a.x==b.x && a.y==b.y) return true;
    std::set<size_t> seen;std::deque<std::pair<int,int>> queue{{a.x,a.y}};
    while (!queue.empty()) {
        const auto p=queue.front();queue.pop_front();
        for (const auto& d:std::array<std::pair<int,int>,4>{{{0,-1},{1,0},{0,1},{-1,0}}}) {
            const int x=wrap(int64_t(p.first)+d.first),y=p.second+d.second;const auto* t=tile(x,y);
            if (!t || !rules_.terrains[size_t(t->terrain)].land || !seen.insert(size_t(y)*rules_.width+x).second) continue;
            if (x==b.x && y==b.y) return true;
            queue.emplace_back(x,y);
        }
    }
    return false;
}
bool Game::buildingContentAvailable(const City& c,const BuildingRule& b) const {
    return !b.contentRequiresKnowledge || std::all_of(b.required.begin(),b.required.end(),[&](const std::string& id){return knows(id,c.owner);});
}
int Game::cityEffect(const City& c,const std::string& key) const {
    int result=0;
    for (const auto& origin:cities_) for (const auto& id:origin.buildings) {
        const auto& b=rules_.buildings[size_t(rules_.building(id))];
        if (!b.obsolete.empty() && worldKnows(b.obsolete)) continue;
        if (b.scope=="city" && origin.id!=c.id) continue;
        if (b.scope!="world" && origin.owner!=c.owner) continue;
        if (b.scope=="continent" && !sameContinent(origin,c)) continue;
        if (key=="content" && !buildingContentAvailable(c,b)) continue;
        const int value=effect(b.effects,key);
        if (key=="power_bonus_percent" || key=="shield_bonus_percent" || key=="pollution_divisor") result=std::max(result,value);
        else result+=value;
    }
    return result;
}
bool Game::hasWonder(const std::string& id,int owner) const {
    return std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return (owner<0 || c.owner==owner) && c.buildings.count(id);});
}
bool Game::canGovern(const std::string& id,int owner) const {
    const int g=rules_.government(id);if (g<0) return false;
    for (const auto& city:cities_) if (city.owner==owner && cityEffect(city,"all_governments")) return true;
    const auto& prerequisites=rules_.governments[size_t(g)].required;
    return std::all_of(prerequisites.begin(),prerequisites.end(),[&](const std::string& t){return knows(t,owner);});
}
int Game::unitMovement(const Unit& u) const {
    const auto& rule=rules_.units[size_t(u.type)];int bonus=0;
    if (rule.domain==Domain::Sea) {
        City probe;probe.x=u.x;probe.y=u.y;probe.owner=u.owner;
        bonus=cityEffect(probe,"sea_movement")*3;
    }
    if (rule.movement>INT32_MAX-bonus) throw std::runtime_error("Unit movement overflow");
    return rule.movement+bonus;
}
void Game::clampMovement() {
    // Losing a wonder must not leave saved allowances above their current cap.
    for (auto& u:units_) u.moves=std::min(u.moves,unitMovement(u));
}
int Game::random(int max) {
    if (max<=0) throw std::runtime_error("Invalid random range");
    // CIV.EXE uses the Microsoft runtime's 32-bit stream and scaled 15-bit output.
    randomCounter_=uint32_t(uint32_t(randomCounter_)*214013u+2531011u);
    return int(((randomCounter_>>16)&32767u)*uint64_t(max)/32768u);
}
std::optional<int> Game::technologyOrigin(const std::string& id) const {
    const auto found=discoveryOrigins_.find(id);
    return found==discoveryOrigins_.end() || found->second<0 ? std::nullopt : std::optional<int>{found->second};
}
bool Game::replacementKnowledgeEligible(const std::string& id) const {
    const int index=rules_.technology(id);const auto origin=technologyOrigin(id);
    return index>=0 && !rules_.technologies[size_t(index)].repeatable && knows(id) && origin && *origin!=0;
}
void Game::borrowReplacementKnowledge(int owner) {
    const auto& p=rules_.replacementKnowledge;
    if(!p.enabled || !turn_) return;
    for(const int index:rules_.research.offerOrder) if(index>=0) {
        const auto& id=rules_.technologies[size_t(index)].id;
        if(replacementKnowledgeEligible(id) && random(p.randomRange)==p.winningValue) discover(id,owner);
    }
}
void Game::discover(const std::string& id,int owner) {
    const std::string discovered=id;
    const int t=rules_.technology(discovered);if (t<0) throw std::runtime_error("Unknown discovered technology");
    const auto& rule=rules_.technologies[size_t(t)];
    if (!rule.repeatable && knows(discovered,owner)) return;
    // Native turn-zero grants return before writing the first-discoverer table.
    // Acquisition/capture/Great Library grants retain an existing first owner.
    if(turn_ && discoveryOrigins_.emplace(discovered,owner).second)
        history_.events.push_back(historicalEvent(HistoryKind::Discovery,owner,discovered));
    if (rule.repeatable) {
        auto& count=owner ? foreignResearch_[owner].future : futureTechnologies_;
        count=plus(count,1);
    }
    (owner ? foreignKnowledge_[owner] : known_).insert(discovered);
    for (auto& c:cities_) if (c.owner==owner) for (const auto& building:rule.removesBuildings) {
        if (c.buildings.erase(building) && !owner) turnEvents_.push_back({"notice.building_obsolete",{{"city",c.name},{"item",building}}});
    }
    if (!owner && researchTarget_==discovered) {researchTarget_.clear();research_=0;}
    clampMovement();
    if (!owner) turnEvents_.push_back({"notice.technology_discovered",{{"technology",discovered}}});
    // The Great Library receives a shared discovery immediately, regardless of prerequisites.
    if (!rule.repeatable) for (const auto& city:cities_) if (!knows(discovered,city.owner)) {
        const int needed=cityEffect(city,"shared_advances");if (!needed) continue;
        int count=knows(discovered) ? 1 : 0;
        for (const auto& nation:foreignKnowledge_) count+=nation.second.count(discovered)!=0;
        if (count>=needed) discover(discovered,city.owner);
    }
}
void Game::refreshProduction() {
    for (auto& c:cities_) if (c.owner==0 && !c.inheritedProduction && !needsProductionChoice(c.id) && !canProduce(c.id,c.production)) {
        const auto choices=productionChoices(c.id);
        if (choices.empty()) throw std::runtime_error("No production remains available");
        c.production=canProduce(c.id,rules_.economy.defaultProduction) ? rules_.economy.defaultProduction : choices.front();
    }
}
void Game::completeBuilding(City& c,const BuildingRule& b) {
    if (b.category=="spaceship") throw std::runtime_error("Spacecraft assembly is not implemented");
    {
        if (effect(b.effects,"capital")) {
            for (auto& other:cities_) if (other.owner==c.owner) other.buildings.erase(b.id);
            if (!c.owner) capital_=c.id;
        }
        if (!b.exclusiveGroup.empty()) for (const auto& other:rules_.buildings)
            if (other.id!=b.id && other.exclusiveGroup==b.exclusiveGroup) c.buildings.erase(other.id);
        c.buildings.insert(b.id);c.walls=c.walls || b.walls;
        if (b.category=="wonder" && builtWonders_.insert(b.id).second)
            history_.events.push_back(historicalEvent(HistoryKind::Wonder,c.owner,b.id));
        if (!c.owner) freeAdvances_=plus(freeAdvances_,uint64_t(effect(b.effects,"free_advances")));
    }
    if (!c.owner) turnEvents_.push_back({"notice.building_built",{{"city",c.name},{"item",b.id}}});
}
void Game::advanceUnits() {
    std::vector<EntityId> lost;
    for (auto& u:units_) {
        const auto& r=rules_.units[size_t(u.type)];
        if (u.owner!=0) continue;
        if (r.domain==Domain::Air && r.fuel) {
            bool base=cityAt(u.x,u.y) && cityAt(u.x,u.y)->owner==u.owner;
            for (const auto& carrier:units_) if (carrier.owner==u.owner && carrier.x==u.x && carrier.y==u.y && rules_.units[size_t(carrier.type)].carrier) base=true;
            if (base) u.fuel=r.fuel;
            else if (u.fuel>0) --u.fuel;
            if (!base && !u.fuel) lost.push_back(u.id);
        }
        if (r.trireme && !u.moves && !cityAt(u.x,u.y)) {
            City probe;probe.x=u.x;probe.y=u.y;probe.owner=u.owner;
            const int risk=effect(rules_.policies,"trireme_loss_percent");
            if (!cityEffect(probe,"safe_triremes") && (risk==50 ? random(2)!=0 : random(100)>=100-risk)) {
                bool coast=false;
                for (const auto& d:rules_.rivalOpening.directions) {
                    const auto* ground=tile(u.x+d.first,u.y+d.second);
                    if (ground && rules_.terrains[size_t(ground->terrain)].land) {coast=true;break;}
                }
                if (!coast) lost.push_back(u.id);
            }
        }
        u.moves=unitMovement(u);
    }
    for (const auto id:lost) if (const auto* u=unit(id))
        turnEvents_.push_back({"notice.unit_lost",{{"item",rules_.units[size_t(u->type)].id}}});
    if (!lost.empty()) removeUnits({lost.begin(),lost.end()});
}
void Game::advanceEnvironment() {
    // Pollution is generated separately from worker cleanup and saved terrain yields.
    const auto outputs=cityOutputs();
    for (size_t i=0;i<cities_.size();++i) {
        auto& c=cities_[i];if (c.owner!=0) continue;
        const auto& out=outputs[i];
        const uint64_t count=researchAdvanceCount();
        const auto reduction=std::min<uint64_t>(255,std::min<uint64_t>(count,510)*uint64_t(difficulty_)/2);
        const int pollutionRoll=random(256-int(reduction));
        if (pollutionRoll<out.pollutionChance*2 && !rules_.economy.radius.empty()) {
            const auto offset=rules_.economy.radius[size_t(random(int(rules_.economy.radius.size())))];
            const int x=wrap(int64_t(c.x)+offset.first);const int64_t y=int64_t(c.y)+offset.second;
            const auto* t=y<0 || y>=rules_.height ? nullptr : tile(x,int(y));
            if (t && rules_.terrains[size_t(t->terrain)].land && !t->pollution && !cityAt(x,int(y))) {
                tiles_[size_t(y)*rules_.width+x].pollution=true;
                turnEvents_.push_back({"notice.pollution",{{"city",c.name}}});
            }
        }
        if (out.disorder && cityEffect(c,"nuclear_plant") && !technologyEffect("fusion_safety") && !random(std::max(1,effect(rules_.policies,"meltdown_random_range")))) {
            for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
                const int x=wrap(int64_t(c.x)+dx),y=c.y+dy;const auto* t=tile(x,y);if (!t) continue;
                auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& other){return other.x==x && other.y==y;});
                if (city!=cities_.end()) city->population-=city->population/2;
                else if (random(3) && rules_.terrains[size_t(t->terrain)].land) tiles_[size_t(y)*rules_.width+x].pollution=true;
            }
            c.buildings.erase("nuclear_plant");
            turnEvents_.push_back({"notice.meltdown",{{"city",c.name}}});
        }
    }
    normalizeWorkers();
}
} // namespace firstdawn
