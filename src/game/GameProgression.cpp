#include "Game.h"
#include "Research.h"
#include "scrp/Rng.h"
#include <algorithm>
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
    for (const auto& p:foreignKnowledge_) if (p.first!=barbarianOwner() && p.second.count(id)) return true;
    return false;
}
bool Game::sameContinent(const City& a,const City& b) const {
    if (a.x==b.x && a.y==b.y) return true;
    return sameTradeRegion(a,b,false);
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
        if ((b.scope!="world" || key=="reveal_cities") && origin.owner!=c.owner) continue;
        if (b.scope=="continent" && !sameContinent(origin,c)) continue;
        if (key=="content" && !buildingContentAvailable(c,b)) continue;
        const int value=effect(b.effects,key);
        if (key=="power_bonus_percent" || key=="shield_bonus_percent" || key=="pollution_divisor" || key=="sea_movement") result=std::max(result,value);
        else result+=value;
    }
    return result;
}
bool Game::hasWonder(const std::string& id,int owner) const {
    return std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return (owner<0 || c.owner==owner) && c.buildings.count(id);});
}
bool Game::markedWonder(const std::string& id) const {
    const int index=rules_.building(id);
    if (index<0) return false;
    const auto& project=rules_.buildings[size_t(index)];
    return project.category=="wonder" && !project.obsolete.empty() && discoveryOrigins_.count(project.obsolete);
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
const std::array<int,3>& Game::leaderTraits(const CivilizationRule& civ) const {
    const auto found=leaderTraits_.find(civ.id);
    return found==leaderTraits_.end() ? civ.traits : found->second;
}
void Game::randomizeLeaders() {
    // The two unused tribe slots also consume their three DOS random draws.
    leaderTraits_.clear();
    for (size_t bank=0;bank<2;++bank) for (size_t slot=0;slot<=rules_.competition.slots.size();++slot) {
        const std::array<int,3> values={random(3)-1,random(3)-1,random(3)-1};
        if (slot && bank<rules_.competition.slots[slot-1].size()) leaderTraits_[rules_.competition.slots[slot-1][bank]]=values;
    }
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
        if(replacementKnowledgeEligible(id) && random(p.randomRange)==p.winningValue) discover(id,owner,owner);
    }
}
std::optional<int> Game::technologySource(int owner,const std::string& id) const {
    const auto found=technologySources_.find(owner);
    if (found!=technologySources_.end()) {
        const auto tech=found->second.find(id);
        if (tech!=found->second.end()) return tech->second;
    }
    return {};
}
void Game::discover(const std::string& id,int owner,int source,bool announcement,bool exchange) {
    const std::string discovered=id;
    const int t=rules_.technology(discovered);if (t<0) throw std::runtime_error("Unknown discovered technology");
    const auto& rule=rules_.technologies[size_t(t)];
    if (!rule.repeatable && knows(discovered,owner)) return;
    // Native turn-zero grants return before writing the first-discoverer table.
    // Acquisition/capture/Great Library grants retain an existing first owner.
    const bool first=turn_ && discoveryOrigins_.emplace(discovered,owner).second;
    if(first)
        history_.events.push_back(historicalEvent(HistoryKind::Discovery,owner,discovered));
    const auto knewSlot=[&](size_t slot) {
        if (slot>=rules_.research.offerOrder.size()) return false;
        const int index=rules_.research.offerOrder[slot];
        return index>=0 && knows(rules_.technologies[size_t(index)].id);
    };
    const bool modern=knewSlot(54),scientists=knewSlot(20);
    if (!rule.repeatable) technologySources_[owner][discovered]=source;
    if (rule.repeatable) {
        auto& count=owner ? foreignResearch_[owner].future : futureTechnologies_;
        count=plus(count,1);
    }
    (owner ? foreignKnowledge_[owner] : known_).insert(discovered);
    if (campaignTurns_ && turn_) {
        const auto* receiver=participant(owner);
        if ((!owner || embassies_.count(owner)) && receiver) {
            if (source==GreatLibrary)
                turnEvents_.push_back({"world.library_acquisition",{{"civilization",receiver->civilization},{"technology",discovered}}});
            else if (owner) {
                const auto* donor=source!=Independent && source!=owner ? participant(source) : nullptr;
                if (donor) turnEvents_.push_back({"world.foreign_acquisition",{{"civilization",receiver->civilization},
                    {"donor",donor->civilization},{"technology",discovered}}});
                else turnEvents_.push_back({"world.foreign_discovery",{{"civilization",receiver->civilization},{"technology",discovered}}});
            }
        } else if (receiver && first && !knows(discovered) && knows(rules_.campaignDifficulty.discoveryMessageAdvance,owner) &&
                   !random(rules_.campaignDifficulty.discoveryMessageChance)) {
            turnEvents_.push_back({"world.discovery_emissary",{{"civilization",receiver->civilization},{"technology",discovered}}});
        }
    }
    for (auto& c:cities_) if (c.owner==owner) for (const auto& building:rule.removesBuildings) {
        if (c.buildings.erase(building) && !owner) turnEvents_.push_back({"notice.building_obsolete",{{"city",c.name},{"item",building}}});
    }
    if (!owner && researchTarget_==discovered) {researchTarget_.clear();research_=0;researchDecision_=true;}
    clampMovement();
    if (!owner) {
        TurnEvent event{"notice.technology_discovered",{{"technology",discovered},{"modern",modern ? "1" : "0"},
            {"scientists",scientists ? "1" : "0"},{"announcement",announcement ? "1" : "0"}}};
        if (exchange) event.arguments.emplace_back("court_exchange","1");
        turnEvents_.push_back(std::move(event));
    }
    if (first && owner!=barbarianOwner()) for (const auto& b:rules_.buildings) {
        if (b.category=="wonder" && b.obsolete==discovered && hasWonder(b.id))
            turnEvents_.push_back({"notice.wonder_expired",{{"item",b.id},{"technology",discovered}}});
    }
    // The Great Library receives a shared discovery immediately, regardless of prerequisites.
    if (!rule.repeatable) for (const auto& city:cities_) if (!knows(discovered,city.owner)) {
        const int needed=cityEffect(city,"shared_advances");if (!needed) continue;
        int count=knows(discovered) ? 1 : 0;
        for (const auto& nation:foreignKnowledge_) if (nation.first!=barbarianOwner()) count+=nation.second.count(discovered)!=0;
        if (count>=needed) discover(discovered,city.owner,GreatLibrary);
    }
}
void Game::refreshProduction() {
    for (auto& c:cities_) if (c.owner==0 && !c.inheritedProduction && !needsProductionChoice(c.id) && !canProduce(c.id,c.production)) {
        const auto choices=productionChoices(c.id);
        if (choices.empty()) throw std::runtime_error("No production remains available");
        c.production=canProduce(c.id,rules_.economy.defaultProduction) ? rules_.economy.defaultProduction : choices.front();
    }
}
void Game::completeBuilding(City& c,const BuildingRule& b,bool raffle) {
    if (b.category=="spaceship") {
        const int kind=b.id=="ss_structural" ? 0 : b.id=="ss_component" ? 1 : 2;
        unfittedParts_[kind]=plus(unfittedParts_[kind],1);
        turnEvents_.push_back({"notice.ship_part_ready",{{"city",c.name},{"item",b.id}},std::make_pair(c.x,c.y)});
        return;
    }
    if (effect(b.effects,"capital")) {
        for (auto& other:cities_) if (other.owner==c.owner) other.buildings.erase(b.id);
        if (!c.owner) {capital_=c.id;mapMeridian_=c.x;}
    }
    if (!b.exclusiveGroup.empty()) for (const auto& other:rules_.buildings)
        if (other.id!=b.id && other.exclusiveGroup==b.exclusiveGroup) c.buildings.erase(other.id);
    c.buildings.insert(b.id);c.walls=c.walls || b.walls;
    if (b.category=="wonder" && builtWonders_.insert(b.id).second)
        history_.events.push_back(historicalEvent(HistoryKind::Wonder,c.owner,b.id));
    if (!c.owner && effect(b.effects,"reveal_cities")) for (auto& other:cities_) if (other.owner) {
        other.lastSeenPopulation=other.population;
        tiles_[size_t(other.y)*rules_.width+other.x].explored=true;
    }
    if (!raffle && b.id=="manhattan_project" && campaignTurns_)
        turnEvents_.push_back({"world.nuclear_test",{{"city",c.name}},std::make_pair(c.x,c.y)});
    if (c.owner && b.category=="wonder") {
        const int owner=c.owner;
        const auto* builder=participant(owner);
        if (!raffle) {
            revealCell(0,c.x,c.y);c.lastSeenPopulation=c.population;
            for (const auto& nation:participants_) if (nation.owner) revealCell(nation.owner,c.x,c.y);
        }
        turnEvents_.push_back({raffle ? "world.rival_wonder" : "notice.building_built",
            {{"city",c.name},{"item",b.id},{"nation",builder ? builder->civilization : ""}},std::make_pair(c.x,c.y)});
        for (int grant=0;grant<effect(b.effects,"free_advances") && rules_.rivalResearch.enabled;++grant) {
            uint32_t state=uint32_t(randomCounter_);
            const int personality=builder ? rules_.rivalResearch.personalities.at(builder->civilization) : 0;
            const int index=selectRivalAdvance(rules_,foreignKnowledge_[owner],known_,personality,difficulty_,turn_,state);
            randomCounter_=state;
            if (index<0) continue;
            discover(rules_.technologies[size_t(index)].id,owner);
            if (rules_.rivalSelection.enabled) for (auto& c:cities_) if (c.owner==owner) chooseCityProduction(c);
        }
        std::vector<const City*> competing;
        for (const auto& town:cities_) if (!town.owner && town.production==b.id) competing.push_back(&town);
        std::sort(competing.begin(),competing.end(),[](const City* a,const City* b){return a->planningSlot<b->planningSlot;});
        for (const auto* town:competing)
            turnEvents_.push_back({"world.wonder_lost",{{"city",town->name},{"item",b.id}},std::make_pair(town->x,town->y)});
    }
    if (!c.owner) freeAdvances_=plus(freeAdvances_,uint64_t(effect(b.effects,"free_advances")));
    if (!c.owner) turnEvents_.push_back({"notice.building_built",{{"city",c.name},{"item",b.id}},std::make_pair(c.x,c.y)});
}
void Game::advanceUnits() {
    // Old saves and scenario starts can resume with an exhausted ship whose
    // last order predates the immediate hazard check.
    std::vector<EntityId> pending;
    for (const auto& u:units_) if (!u.owner && !u.moves && !u.triremeChecked && rules_.units[size_t(u.type)].trireme)
        pending.push_back(u.id);
    std::string message;
    for (const auto id:pending) finishUnitMovement(id,message);
    for (auto& u:units_) {
        if (u.owner!=0) continue;
        u.triremeChecked=false;
        if (u.activity==Activity::Fortifying) {u.activity=Activity::Fortified;u.moves=0;}
        else u.moves=unitMovement(u);
    }
}
int pollutionRollRange(uint64_t advances,int difficulty) {
    const auto reduction=std::min<uint64_t>(255,std::min<uint64_t>(advances,510)*uint64_t(difficulty)/2);
    return 256-int(reduction);
}
void Game::advanceCityEnvironment(City& c,const CityOutput& out) {
    const int pollutionRoll=random(pollutionRollRange(researchAdvanceCount(),difficulty_));
    const auto& offsets=rules_.economy.workerScan.empty() ? rules_.economy.radius : rules_.economy.workerScan;
    if (pollutionRoll<out.pollutionChance*2 && !offsets.empty()) {
        const auto offset=offsets[size_t(random(int(offsets.size())))];
        const int x=wrap(int64_t(c.x)+offset.first);const int64_t y=int64_t(c.y)+offset.second;
        const auto* t=y<0 || y>=rules_.height ? nullptr : tile(x,int(y));
        if (t && rules_.terrains[size_t(t->terrain)].land && !t->pollution && !cityAt(x,int(y))) {
            tiles_[size_t(y)*rules_.width+x].pollution=true;
            turnEvents_.push_back({"notice.pollution",{{"city",c.name}},std::make_pair(x,int(y))});
        }
    }
    if ((campaignTurns_ ? c.disorderTurns!=0 : out.disorder) && cityEffect(c,"nuclear_plant") && !random(std::max(1,effect(rules_.policies,"meltdown_random_range"))) && !technologyEffect("fusion_safety")) {
        WorldAction blast;blast.kind=WorldActionKind::Nuclear;blast.x=c.x;blast.y=c.y;blast.visible=true;
        for (const auto& town:cities_) if (mapDistance(c.x,c.y,town.x,town.y)<=1) blast.citiesBefore.push_back(town);
        applyFallout(c.x,c.y);
        normalizeWorkers();
        c.buildings.erase("nuclear_plant");
        for (const auto& town:cities_) if (mapDistance(c.x,c.y,town.x,town.y)<=1) blast.citiesAfter.push_back(town);
        blast.event={"notice.meltdown",{{"city",c.name}},std::make_pair(c.x,c.y)};
        turnEvents_.push_back(blast.event);worldActions_.push_back(std::move(blast));
    }
}
void Game::applyFallout(int x,int y) {
    // DOS visits the target first, then goes clockwise starting at north.
    static constexpr int area[][2]={{0,0},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
    for (const auto& offset:area) {
        const int cx=wrap(int64_t(x)+offset[0]),cy=y+offset[1];
        auto city=std::find_if(cities_.begin(),cities_.end(),[&](const City& c){return c.x==cx && c.y==cy;});
        if (city!=cities_.end()) {
            city->population-=city->population/2;
            continue;
        }
        const auto* cell=tile(cx,cy);
        if (random(rules_.climate.falloutRange) && cell && rules_.terrains[size_t(cell->terrain)].land)
            tiles_[size_t(cy)*rules_.width+cx].pollution=true;
    }
}

bool Game::detonate(EntityId missile,int x,int y,std::string& message) {
    const auto* actor=unit(missile);
    if (!actor || actor->moves<=0) {message="notice.insufficient_movement";return false;}
    const int launcher=actor->owner;
    std::set<EntityId> lost{missile};
    std::set<int> victims;
    std::set<EntityId> protectedCities;
    for (const auto& city:cities_) if (mapDistance(city.x,city.y,x,y)<=1 && cityEffect(city,"nuclear_defense")) {
        protectedCities.insert(city.id);
        if (!launcher || !city.owner || observes(0,city.x,city.y))
            turnEvents_.push_back({"world.sdi_protects",{{"city",city.name}},std::make_pair(city.x,city.y)});
    }
    for (const auto& u:units_) {
        if (mapDistance(u.x,u.y,x,y)>1) continue;
        const auto* city=cityAt(u.x,u.y);
        if (city && protectedCities.count(city->id)) continue;
        lost.insert(u.id);
        if (u.owner!=launcher && participant(u.owner) && participant(launcher)) victims.insert(u.owner);
    }
    for (int victim:victims) {
        // Collateral losses mark the victim's opinion without cancelling its treaty.
        hostilities_[{victim,launcher}].grudge=true;
        if (!launcher && victim) nuclearWarnings_.insert(victim);
    }
    removeUnits(std::move(lost));
    applyFallout(x,y);
    normalizeWorkers();updateVision();
    message="world.nuclear_strike";
    turnEvents_.push_back({message,{},std::make_pair(x,y)});
    return true;
}

void Game::advanceClimate() {
    const auto& settings=rules_.climate;
    const auto polluted=std::count_if(tiles_.begin(),tiles_.end(),[](const Tile& cell){return cell.pollution;});
    // Only the sign of the difference matters. Saturate before multiplying on extended maps.
    const auto bounded=[](uint64_t n,int scale) {
        return scale ? std::min(n,uint64_t(INT64_MAX-100)/uint64_t(scale))*uint64_t(scale) : uint64_t(0);
    };
    const auto heat=bounded(uint64_t(polluted),settings.pollutionWeight);
    const auto cooling=bounded(warmingEvents_,settings.previousWarmingWeight)+uint64_t(climatePressure_);
    climatePressure_=std::clamp(climatePressure_+(heat>cooling)-(heat<cooling),0,99);
    if (climatePressure_==settings.warning && polluted>=settings.minimumPollution)
        turnEvents_.push_back({"world.climate_warning",{}});
    if (climatePressure_<=settings.threshold) return;
    const int coast=settings.coastalNeighbors-int(std::min<uint64_t>(warmingEvents_,settings.coastalNeighbors));
    for (int x=0;x<rules_.width;++x) for (int y=0;y<rules_.height;++y) {
        auto& cell=tiles_[size_t(y)*rules_.width+x];
        const auto mapping=settings.terrainChanges.find(rules_.terrains[size_t(cell.terrain)].id);
        if (mapping==settings.terrainChanges.end()) continue;
        int sea=0;
        for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
            if ((dx || dy) && oceanProbe(x+dx,y+dy)) ++sea;
        }
        const bool coastal=sea>=coast;
        if (!coastal && ((uint64_t(x)*11+uint64_t(y)*13)&7)!=warmingEvents_) continue;
        cell.terrain=rules_.terrain(mapping->second[coastal ? 0 : 1]);
        if (coastal) cell.irrigation=cell.mine=false;
    }
    for (auto& u:units_) if (u.work!=Work::None && tile(u.x,u.y)->terrain!=u.workTerrain) cancelWork(u);
    landSectors_.reset();councilRegions_.reset();landRouteField_={};
    if (warmingEvents_!=UINT64_MAX) ++warmingEvents_;
    climatePressure_=0;
    normalizeWorkers();
    turnEvents_.push_back({"world.global_warming",{}});
}
} // namespace firstdawn
