#include "Rules.h"
#include "scrp/Config.h"
#include "scrp/Utf8.h"
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include <limits>
#include <functional>
#include <algorithm>
#include <set>

namespace firstdawn {
namespace {
using J = scrp::JsonValue;
int integer(const J& node, const char* name, int min, int max) {
    const auto& value = node[name];
    if (value.type != J::Type::Number || !std::isfinite(value.number) ||
        std::floor(value.number) != value.number || value.number < min || value.number > max)
        throw std::runtime_error(std::string("Invalid integer: ") + name);
    return value.asInt();
}
std::string string(const J& node, const char* name) {
    const auto& value = node[name];
    if (value.type != J::Type::String || value.str.empty() || !scrp::Utf8::valid(value.str))
        throw std::runtime_error(std::string("Invalid string: ") + name);
    return value.str;
}
bool boolean(const J& node, const char* name) {
    if (node[name].type != J::Type::Bool) throw std::runtime_error(std::string("Invalid boolean: ") + name);
    return node[name].boolean;
}
uint64_t counter(const J& node, const char* name, uint64_t minimum = 0) {
    uint64_t result;
    if (!scrp::Json::readUInt64(node[name], result) || result < minimum)
        throw std::runtime_error(std::string("Invalid counter: ") + name);
    return result;
}
void arrayInts(const J& node, const char* name, int* out, int count, int max) {
    const auto& values = node[name];
    if (!values.isArray() || values.size() != size_t(count)) throw std::runtime_error(std::string("Invalid array: ") + name);
    for (int i = 0; i < count; ++i) {
        const auto& value = values.at(i);
        if (value.type != J::Type::Number || std::floor(value.number) != value.number || value.number < 0 || value.number > max)
            throw std::runtime_error(std::string("Invalid array value: ") + name);
        out[i] = value.asInt();
    }
}
}
int effect(const Effects& effects,const std::string& name) {
    const auto it=effects.find(name);return it==effects.end() ? 0 : it->second;
}
bool TerrainRule::shieldAt(int x,int y) const {
    const auto& p=shieldPattern;
    const bool bit=((uint64_t(x)*p[0]+uint64_t(y)*p[1])&uint64_t(p[2]))!=0;
    return !p[2] || bit!=shieldMaskExcludes;
}
bool CelebrationRule::qualifies(const std::string& government,uint64_t population,uint64_t happy,uint64_t unhappy) const {
    return tradeBonus.count(government) && population>=uint64_t(minimumPopulation) && !unhappy && happy>=population/2+population%2;
}
uint64_t ConquestVictoryRules::score(uint64_t completedTurns, int startingOpponents) const {
    const uint64_t initial=uint64_t(baseScore)+uint64_t(pointsPerOpponent)*startingOpponents;
    if (!pointsPerTurn) return initial;
    if (completedTurns>initial/uint64_t(pointsPerTurn)) return 0;
    return initial-completedTurns*uint64_t(pointsPerTurn);
}
const char* workName(Work work) {
    static const char* names[]={"none","road","irrigation","mine","pollution","railroad","fortress"};
    return names[size_t(work)];
}
Work workKind(const std::string& name) {
    for (const auto work:{Work::Road,Work::Irrigation,Work::Mine,Work::Pollution,Work::Railroad,Work::Fortress}) if (name==workName(work)) return work;
    return Work::None;
}
const char* specialistName(Specialist specialist) {
    static const char* names[]={"entertainer","taxman","scientist"};return names[size_t(specialist)];
}
int specialistKind(const std::string& name) {
    for (const auto role:{Specialist::Entertainer,Specialist::Taxman,Specialist::Scientist})
        if (name==specialistName(role)) return int(role);
    return -1;
}
int Rules::terrain(const std::string& name) const {
    for (size_t i = 0; i < terrains.size(); ++i) if (terrains[i].id == name) return int(i);
    return -1;
}
int Rules::unit(const std::string& name) const {
    for (size_t i = 0; i < units.size(); ++i) if (units[i].id == name) return int(i);
    return -1;
}
int Rules::building(const std::string& name) const {
    for (size_t i=0;i<buildings.size();++i) if (buildings[i].id==name) return int(i);
    return -1;
}
int Rules::technology(const std::string& name) const {
    for (size_t i=0;i<technologies.size();++i) if (technologies[i].id==name) return int(i);
    return -1;
}
int Rules::civilization(const std::string& name) const {
    for (size_t i=0;i<civilizations.size();++i) if (civilizations[i].id==name) return int(i);
    return -1;
}
int Rules::government(const std::string& name) const {
    for (size_t i=0;i<governments.size();++i) if (governments[i].id==name) return int(i);
    return -1;
}
const ProductionRule* Rules::product(const std::string& name) const {
    const int u=unit(name),b=building(name);
    return u>=0 ? static_cast<const ProductionRule*>(&units[size_t(u)]) : b>=0 ? &buildings[size_t(b)] : nullptr;
}
bool Rules::parse(const scrp::JsonValue& root, std::string& error) {
    try {
        Rules next; next.source = root;
        if (!root.isObject() || integer(root, "schema_version", 1, 1) != 1) throw std::runtime_error("Unsupported rules schema");
        next.id = string(root, "id");
        const std::unordered_set<std::string> effectNames={
            "food_retention_percent","science_bonus_percent","city_walls","tax_bonus_percent","luxury_bonus_percent",
            "shield_bonus_percent","power_bonus_percent","content","content_after_military","happy","temple_bonus","temple_multiplier",
            "cathedral_bonus","library_bonus","university_bonus","science_multiplier","trade_bonus","corruption_divisor",
            "growth_limit_removed","veterans","capital","pollution_divisor","no_population_pollution","nuclear_plant",
            "nuclear_defense","all_governments","no_anarchy","sea_movement","safe_triremes","all_content",
            "free_advances","shared_advances","peace_offer","reveal_cities","nuclear_weapons","spaceships",
            "war_unhappiness_reduction","worker_multiplier","population_pollution","fusion_safety","despotism_penalty",
            "trade_tile_bonus","free_support_population","free_support","settler_food","martial_law","war_unhappiness",
            "corruption_distance_divisor","uniform_corruption_percent","no_economy","revolution_turns","growth_limit",
            "initial_content","rival_initial_content","luxuries_per_happy","fortify_defense_percent","fortress_defense_percent","walls_defense_percent",
            "veteran_percent","railroad_yield_percent","pollution_shield_threshold","pollution_population_threshold",
            "trireme_loss_percent","meltdown_percent","caravan_shields","trade_route_limit","bribe_cost_factor",
            "ship_structural_limit","ship_component_limit","ship_module_limit","ship_colonists","ship_base_travel_turns",
            "corruption_numerator","corruption_denominator","corruption_distance","library_bonus_divisor",
            "university_bonus_divisor","research_bonus_percent","meltdown_random_range","maintenance_exempt","barracks_maintenance"};
        auto effects=[&](const J& node) {
            Effects result;
            if (!node.isObject()) throw std::runtime_error("Invalid effects object");
            for (const auto& field:node.object) {
                if (!effectNames.count(field.first)) throw std::runtime_error("Unsupported effect: "+field.first);
                result.emplace(field.first,field.second.type==J::Type::Bool ? (field.second.boolean ? 1 : 0) : integer(node,field.first.c_str(),0,10000));
            }
            return result;
        };
        next.policies=effects(root["policies"]);
        next.policies.emplace("rival_initial_content",3);
        if (root.contains("rival_expansion")) {
            const auto& node=root["rival_expansion"];auto& p=next.rivalExpansion;
            const std::set<std::string> fields={"enabled","lookahead","sector","stack_limit","turn_penalty","empty_sector_bonus","unseen_bonus","food_weight","occupied_penalty","engineering"};
            std::set<std::string> seen;
            for (const auto& field:node.object) if (!fields.count(field.first) || !seen.insert(field.first).second) throw std::runtime_error("Unknown or duplicate rival expansion field");
            p.enabled=boolean(node,"enabled");
            p.lookahead=integer(node,"lookahead",1,64);p.sector=integer(node,"sector",1,64);
            p.stackLimit=integer(node,"stack_limit",1,10000);
            for (const auto& field:std::vector<std::pair<const char*,int*>>{{"turn_penalty",&p.turnPenalty},
                {"empty_sector_bonus",&p.emptySectorBonus},{"unseen_bonus",&p.unseenBonus},{"food_weight",&p.foodWeight},{"occupied_penalty",&p.occupiedPenalty}})
                *field.second=integer(node,field.first,0,10000);
        }
        if (root.contains("rival_land")) {
            const auto& node=root["rival_land"];auto& p=next.rivalLand;
            const std::set<std::string> fields={"enabled","lookahead","sector","stack_limit","turn_penalty","empty_sector_bonus","unseen_bonus","occupied_penalty","random_bound","unseen_random_bound","attack_movement_weight","defense_terrain_penalty","terrain_defense_unit","terrain_defense_weight","attack_stack_weight","defense_stack_weight","garrison_divisor","threat_divisor","palace_reduction","walls_reduction","peaceful_increase","local_navigation"};
            std::set<std::string> seen;
            for (const auto& field:node.object) if (!fields.count(field.first) || !seen.insert(field.first).second) throw std::runtime_error("Unknown or duplicate rival land field");
            p.enabled=boolean(node,"enabled");p.lookahead=integer(node,"lookahead",1,64);p.sector=integer(node,"sector",1,64);
            p.stackLimit=integer(node,"stack_limit",1,10000);p.randomBound=integer(node,"random_bound",1,32768);
            p.unseenRandomBound=integer(node,"unseen_random_bound",1,32768);
            p.terrainDefenseUnit=integer(node,"terrain_defense_unit",1,10000);
            p.garrisonDivisor=integer(node,"garrison_divisor",1,10000);p.threatDivisor=integer(node,"threat_divisor",1,10000);
            if (node.contains("palace_reduction") && node.contains("walls_reduction")) throw std::runtime_error("Duplicate palace garrison reduction");
            p.palaceReduction=integer(node,node.contains("palace_reduction") ? "palace_reduction" : "walls_reduction",0,10000);
            for (const auto& field:std::vector<std::pair<const char*,int*>>{{"turn_penalty",&p.turnPenalty},{"empty_sector_bonus",&p.emptySectorBonus},
                {"unseen_bonus",&p.unseenBonus},{"occupied_penalty",&p.occupiedPenalty},{"terrain_defense_weight",&p.terrainDefenseWeight},
                {"attack_stack_weight",&p.attackStackWeight},{"defense_stack_weight",&p.defenseStackWeight},{"peaceful_increase",&p.peacefulIncrease},
                {"attack_movement_weight",&p.attackMovementWeight},{"defense_terrain_penalty",&p.defenseTerrainPenalty}})
                *field.second=integer(node,field.first,0,10000);
            if (p.palaceReduction>=std::min(p.garrisonDivisor,p.threatDivisor)) throw std::runtime_error("Invalid rival garrison divisor");
            if(node.contains("local_navigation")) {
                const auto& n=node["local_navigation"];auto& nav=p.navigation;std::set<std::string> keys;
                if(!n.isObject()) throw std::runtime_error("Invalid local navigation rules");
                for(const auto& f:n.object) if(!std::set<std::string>{"radius","queue_budget","cost_limit","road_cost","step_cost","stack_weight","defense_weight","sector_size","sector_link_budget","sector_entry_budget"}.count(f.first) || !keys.insert(f.first).second)
                    throw std::runtime_error("Unknown or duplicate local navigation rule");
                nav.radius=integer(n,"radius",1,31);nav.queueBudget=integer(n,"queue_budget",1,255);
                nav.costLimit=integer(n,"cost_limit",1,127);nav.roadCost=integer(n,"road_cost",1,127);
                if(n.contains("stack_weight") && n.contains("defense_weight")) throw std::runtime_error("Duplicate navigation stack weight");
                nav.stepCost=integer(n,"step_cost",1,127);nav.stackWeight=integer(n,n.contains("stack_weight") ? "stack_weight" : "defense_weight",0,10000);
                if(n.contains("sector_size")) nav.sectorSize=integer(n,"sector_size",2,64);
                if(n.contains("sector_link_budget")) nav.sectorLinkBudget=integer(n,"sector_link_budget",1,127);
                if(n.contains("sector_entry_budget")) nav.sectorEntryBudget=integer(n,"sector_entry_budget",1,127);
            }
        }
        if(root.contains("rival_missions")) {
            const auto& node=root["rival_missions"];auto& p=next.rivalMissions;std::set<std::string> keys;
            const std::set<std::string> allowed={"enabled","task_limit","units_per_base","minimum_base","maximum_base","assault_priority","walled_priority","city_period","hidden_turns","own_defense_priority","foreign_defense_priority","reinforcement_priority","escort_distance","escort_priority","lone_city_priority","settlement_sites","score_limit","distance_factor","route_distance_weight","route_turn_weight"};
            if(!node.isObject()) throw std::runtime_error("Invalid rival mission policy");
            for(const auto& f:node.object) if(!allowed.count(f.first) || !keys.insert(f.first).second) throw std::runtime_error("Unknown or duplicate rival mission rule");
            p.enabled=boolean(node,"enabled");p.taskLimit=integer(node,"task_limit",0,1000000);
            p.unitDivisor=integer(node,"units_per_base",1,1000000);p.minimumBase=integer(node,"minimum_base",1,1000000);p.maximumBase=integer(node,"maximum_base",p.minimumBase,1000000);
            p.assaultPriority=integer(node,"assault_priority",1,127);p.walledPriority=integer(node,"walled_priority",1,127);
            p.cityPeriod=integer(node,"city_period",1,1000000);p.hiddenTurns=integer(node,"hidden_turns",0,1000000);
            p.ownDefensePriority=integer(node,"own_defense_priority",1,127);p.foreignDefensePriority=integer(node,"foreign_defense_priority",1,127);
            if (node.contains("reinforcement_priority")) p.reinforcementPriority=integer(node,"reinforcement_priority",1,127);
            if (node.contains("escort_distance") || node.contains("escort_priority")) {
                p.escortDistance=integer(node,"escort_distance",1,1000000);
                p.escortPriority=integer(node,"escort_priority",1,127);
            }
            if (node.contains("lone_city_priority")) p.loneCityPriority=integer(node,"lone_city_priority",1,127);
            if (node.contains("settlement_sites")) {
                const auto& sites=node["settlement_sites"];
                if (!sites.isObject() || sites.size()!=3) throw std::runtime_error("Invalid settlement site policy");
                p.settlementSiteLimit=integer(sites,"limit",0,1000000);
                p.settlementSitePriority=integer(sites,"priority",0,127);
                p.settlementClearRadius=integer(sites,"clear_radius",0,1000000);
            }
            p.scoreLimit=integer(node,"score_limit",1,1000000000);p.distanceFactor=integer(node,"distance_factor",1,1000000);
            p.routeDistanceWeight=integer(node,"route_distance_weight",0,1000000);p.routeTurnWeight=integer(node,"route_turn_weight",0,1000000);
        }
        if (root.contains("naval_patrol")) {
            const auto& node=root["naval_patrol"];auto& policy=next.navalPatrol;
            if (!node.isObject() || node.size()!=4) throw std::runtime_error("Invalid naval patrol policy");
            policy.enabled=boolean(node,"enabled");
            policy.firstRadius=integer(node,"first_radius",1,1000000);
            policy.lastRadius=integer(node,"last_radius",policy.firstRadius,1000000);
            policy.polarMargin=integer(node,"polar_margin",0,1000000);
        }
        if (root.contains("air_campaign")) {
            const auto& node=root["air_campaign"];auto& policy=next.airCampaign;
            if (!node.isObject() || node.size()!=3) throw std::runtime_error("Invalid air campaign policy");
            policy.rivalSorties=boolean(node,"rival_sorties");
            policy.fighterReturnDivisor=integer(node,"fighter_return_divisor",1,1000000);
            policy.bomberReturnFuel=integer(node,"bomber_return_fuel",0,1000000);
        }
        if (root.contains("rival_fleet")) {
            const auto& node=root["rival_fleet"];auto& fleet=next.rivalFleet;
            if (!node.isObject() || node.size()!=5) throw std::runtime_error("Invalid rival fleet policy");
            fleet.enabled=boolean(node,"enabled");
            fleet.passagePriority=integer(node,"passage_priority",1,127);
            fleet.landingPriority=integer(node,"landing_priority",1,127);
            fleet.signalMoves=integer(node,"signal_movement_thirds",1,1000000);
            fleet.interceptionTurns=integer(node,"interception_turns",0,1000000);
        }
        if(root.contains("rival_transport")) {
            const auto& node=root["rival_transport"];auto& p=next.rivalTransport;
            const std::map<std::string,int*> values{{"port_defense",&p.portDefense},{"port_penalty",&p.portPenalty},
                {"attack_divisor",&p.attackDivisor},{"port_load",&p.portLoad},{"ordinary_priority",&p.priority},
                {"expedition_priority",&p.expeditionPriority},{"request_range",&p.requestRange},
                {"minimum_land_area",&p.minimumArea},{"polar_margin",&p.polarMargin},
                {"foreign_city_period",&p.foreignCityPeriod},{"friendly_city_distance",&p.friendlyCityDistance},
                {"garrison_population_step",&p.garrisonPopulationStep},{"landing_stack_limit",&p.landingStackLimit}};
            std::set<std::string> seen;
            if (!node.isObject()) throw std::runtime_error("Invalid rival transport policy");
            for (const auto& f:node.object) if ((!values.count(f.first) && f.first!="enabled") || !seen.insert(f.first).second)
                throw std::runtime_error("Unknown or duplicate rival transport rule");
            p.enabled=boolean(node,"enabled");
            for (const auto& [key,value]:values) *value=integer(node,key.c_str(),
                key=="polar_margin" || key=="port_defense" || key=="port_penalty" || key=="friendly_city_distance" ? 0 : 1,
                key=="ordinary_priority" || key=="expedition_priority" ? 127 : 1000000);
        }
        if(root.contains("rival_occupation")) {
            const auto& node=root["rival_occupation"];std::set<std::string> seen;
            if(!node.isObject()) throw std::runtime_error("Invalid rival occupation policy");
            for(const auto& field:node.object)
                if((field.first!="enabled" && field.first!="empty_city_score") || !seen.insert(field.first).second)
                    throw std::runtime_error("Unknown or duplicate occupation policy");
            next.rivalOccupation.enabled=boolean(node,"enabled");
            next.rivalOccupation.emptyCityScore=integer(node,"empty_city_score",0,1000000);
        }
        if(root.contains("rival_elimination")) {
            const auto& node=root["rival_elimination"];std::set<std::string> keys;
            if(!node.isObject()) throw std::runtime_error("Invalid rival elimination policy");
            for(const auto& field:node.object) if(!std::set<std::string>{"enabled","last_respawn_turn_base","difficulty_step"}.count(field.first) || !keys.insert(field.first).second)
                throw std::runtime_error("Unknown or duplicate rival elimination rule");
            auto& p=next.rivalElimination;p.enabled=boolean(node,"enabled");
            p.lastRespawnBase=integer(node,"last_respawn_turn_base",0,1000000);p.difficultyStep=integer(node,"difficulty_step",0,p.lastRespawnBase/4);
        }
        if(root.contains("replacement_knowledge")) {
            const auto& node=root["replacement_knowledge"];std::set<std::string> keys;
            if(!node.isObject()) throw std::runtime_error("Invalid replacement knowledge policy");
            for(const auto& field:node.object) if(!std::set<std::string>{"enabled","random_range","winning_value","initial_advance_count"}.count(field.first) || !keys.insert(field.first).second)
                throw std::runtime_error("Unknown or duplicate replacement knowledge rule");
            auto& p=next.replacementKnowledge;p.enabled=boolean(node,"enabled");
            p.randomRange=integer(node,"random_range",1,1000000);p.winningValue=integer(node,"winning_value",0,p.randomRange-1);
            p.initialCount=counter(node,"initial_advance_count");
        }
        if(root.contains("replacement_search")) {
            const auto& node=root["replacement_search"];std::set<std::string> keys;
            if(!node.isObject()) throw std::runtime_error("Invalid replacement search policy");
            for(const auto& field:node.object) if(!std::set<std::string>{"enabled","turn_relaxation","empty_continent_after_year","money"}.count(field.first) || !keys.insert(field.first).second)
                throw std::runtime_error("Unknown or duplicate replacement search rule");
            auto& p=next.replacementSearch;p.enabled=boolean(node,"enabled");
            p.turnRelaxation=integer(node,"turn_relaxation",1,1000000);
            p.emptyContinentAfterYear=integer(node,"empty_continent_after_year",-1000000,1000000);
            p.money=counter(node,"money");
        }
        if(root.contains("civilization_lifecycle")) {
            const auto& node=root["civilization_lifecycle"];std::set<std::string> keys;
            if(!node.isObject()) throw std::runtime_error("Invalid civilization lifecycle policy");
            for(const auto& field:node.object) if(!std::set<std::string>{"non_military_loss","human_defeat"}.count(field.first) || !keys.insert(field.first).second)
                throw std::runtime_error("Unknown or duplicate civilization lifecycle rule");
            next.civilizationLifecycle.nonMilitaryLoss=boolean(node,"non_military_loss");
            next.civilizationLifecycle.humanDefeat=boolean(node,"human_defeat");
        }
        if (root.contains("power_standings")) {
            const auto& node = root["power_standings"];
            std::set<std::string> fields = {"enabled", "money_divisor", "population_weight", "advance_weight",
                "unit_cost_divisor", "rival_cost_reduction_percent", "minimum_difficulty", "from_year", "graph"};
            if (!node.isObject()) throw std::runtime_error("Invalid power standings policy");
            for (const auto& field : node.object)
                if (!fields.erase(field.first)) throw std::runtime_error("Unknown or duplicate power standings rule");
            auto& policy = next.powerStandings;
            policy.enabled = boolean(node, "enabled");
            policy.moneyDivisor = counter(node, "money_divisor", 1);
            policy.populationWeight = counter(node, "population_weight");
            policy.advanceWeight = counter(node, "advance_weight");
            policy.unitCostDivisor = counter(node, "unit_cost_divisor", 1);
            policy.costReduction = integer(node, "rival_cost_reduction_percent", 0, 10000);
            policy.minimumDifficulty = integer(node, "minimum_difficulty", 0, 4);
            policy.fromYear = integer(node, "from_year", -1000000, 1000000);
            if (node.contains("graph")) {
                const auto& graph=node["graph"];
                if (!graph.isObject() || graph.size()!=3) throw std::runtime_error("Invalid power graph policy");
                policy.turnsPerSample=integer(graph,"turns_per_sample",1,1000000);
                policy.graphSamples=integer(graph,"samples",1,1000000);
                policy.graphDivisor=integer(graph,"score_divisor",1,1000000);
            }
        }
        if (root.contains("civil_war_planning")) {
            const auto& node = root["civil_war_planning"];
            std::set<std::string> fields = {"minimum_cities", "region_balance_multiplier", "transfer_numerator",
                "denominator_base", "population_adjustment", "minimum_distance"};
            if (!node.isObject()) throw std::runtime_error("Invalid civil war planning policy");
            for (const auto& field : node.object)
                if (!fields.erase(field.first)) throw std::runtime_error("Unknown or duplicate civil war planning rule");
            auto& policy = next.civilWarPlanning;
            policy.minimumCities = integer(node, "minimum_cities", 2, 1000000);
            policy.regionBalanceMultiplier = integer(node, "region_balance_multiplier", 1, 1000000);
            policy.transferNumerator = integer(node, "transfer_numerator", 1, 1000000);
            policy.denominatorBase = integer(node, "denominator_base", 1, policy.transferNumerator);
            policy.populationAdjustment = integer(node, "population_adjustment", 0, policy.transferNumerator - policy.denominatorBase);
            policy.minimumDistance = integer(node, "minimum_distance", 0, 1000000);
        }
        if (root.contains("civil_war")) {
            const auto& node = root["civil_war"];
            std::set<std::string> fields = {"enabled", "treasury_divisor", "unconditional_pair_slot", "contact_lead_turns", "initial_rates"};
            if (!node.isObject()) throw std::runtime_error("Invalid civil war policy");
            for (const auto& field : node.object)
                if (!fields.erase(field.first)) throw std::runtime_error("Unknown or duplicate civil war rule");
            auto& policy = next.civilWar;
            policy.enabled = boolean(node, "enabled");
            policy.treasuryDivisor = integer(node, "treasury_divisor", 1, 1000000);
            policy.unconditionalPairSlot = integer(node, "unconditional_pair_slot", 1, 1000000);
            policy.contactLead = integer(node, "contact_lead_turns", 0, 1000000);
            arrayInts(node, "initial_rates", policy.initialRates.data(), 3, 10);
            if (policy.initialRates[0] + policy.initialRates[1] + policy.initialRates[2] != 10)
                throw std::runtime_error("Invalid civil war starting rates");
        }
        if (root.contains("conquest_victory")) {
            const auto& node=root["conquest_victory"];
            if (!node.isObject() || node.object.size()!=4) throw std::runtime_error("Invalid conquest victory policy");
            auto& policy=next.conquestVictory;
            policy.enabled=boolean(node,"enabled");
            policy.baseScore=integer(node,"base_score",0,1000000);
            policy.pointsPerOpponent=integer(node,"points_per_starting_opponent",0,1000000);
            policy.pointsPerTurn=integer(node,"points_lost_per_turn",0,1000000);
        }
        if (root.contains("retirement")) {
            const auto& node=root["retirement"];
            if (!node.isObject() || node.object.size()!=5) throw std::runtime_error("Invalid retirement policy");
            auto& policy=next.retirement;
            policy.voluntary=boolean(node,"voluntary");
            policy.yearLimit=boolean(node,"year_limit");
            policy.baseYear=integer(node,"base_final_year",1,INT32_MAX);
            policy.difficultyStep=integer(node,"years_per_difficulty",0,(policy.baseYear-1)/4);
            policy.noticeYears=integer(node,"notice_years",0,INT32_MAX);
        }
        if (root.contains("civilization_score")) {
            const auto& node=root["civilization_score"];
            if (!node.isObject() || node.size()!=9) throw std::runtime_error("Invalid civilization score policy");
            auto& p=next.civilizationScore;
            p.enabled=boolean(node,"enabled");
            p.luxuryRate=integer(node,"luxury_tenths",0,10);
            p.wonderPoints=integer(node,"points_per_wonder",0,1000000);
            p.pollutionPenalty=integer(node,"penalty_per_polluted_tile",0,1000000);
            p.futurePoints=integer(node,"points_per_future_technology",0,1000000);
            p.peacePoints=integer(node,"points_per_peace_turn",0,1000000);
            p.peaceCap=integer(node,"maximum_peace_points",0,1000000);
            p.shipDivisor=integer(node,"spaceship_divisor",1,1000000);
            p.ratingDivisor=integer(node,"rating_divisor",1,1000000);
        }
        if (root.contains("rival_attacks")) {
            const auto& n=root["rival_attacks"];auto& p=next.rivalAttack;
            const std::set<std::string> fields={"enabled","minimum_movement_thirds","estimate_scale","cost_unit","threshold","favorable_weight","unfavorable_penalty","city_multiplier","offensive_multiplier","overwhelming_multiplier","force_ratio"};
            std::set<std::string> seen;
            for (const auto& f:n.object) if (!fields.count(f.first) || !seen.insert(f.first).second) throw std::runtime_error("Unknown or duplicate rival attack field");
            p.enabled=boolean(n,"enabled");p.minimumMoves=integer(n,"minimum_movement_thirds",1,10000);
            for (const auto& f:std::vector<std::pair<const char*,int*>>{{"estimate_scale",&p.estimateScale},{"cost_unit",&p.costUnit},
                {"threshold",&p.threshold},{"favorable_weight",&p.favorableWeight},{"unfavorable_penalty",&p.unfavorablePenalty},
                {"city_multiplier",&p.cityMultiplier},{"offensive_multiplier",&p.offensiveMultiplier},{"overwhelming_multiplier",&p.overwhelmingMultiplier},{"force_ratio",&p.forceRatio}})
                *f.second=integer(n,f.first,1,10000);
        }
        if (root.contains("diplomacy")) {
            const auto& node=root["diplomacy"];
            if (!node.isObject()) throw std::runtime_error("Invalid diplomacy rules");
            std::set<std::string> seen;
            for (const auto& field:node.object)
                if ((field.first!="enabled" && field.first!="contact_interval_turns") || !seen.insert(field.first).second)
                    throw std::runtime_error("Unknown or duplicate diplomacy rule");
            next.diplomacy.enabled=boolean(node,"enabled");
            next.diplomacy.contactInterval=uint64_t(integer(node,"contact_interval_turns",1,10000));
        }
        if (root.contains("city_disasters")) {
            const auto& node=root["city_disasters"];auto& p=next.disasters;
            if (node.contains("unrest_demands")) {
                if (!node["unrest_demands"].isArray()) throw std::runtime_error("Invalid city unrest demands");
                for (const auto& item:node["unrest_demands"].array) {
                    if (item.type!=J::Type::String || item.str.empty()) throw std::runtime_error("Invalid unrest improvement");
                    p.demands.push_back(item.str);
                }
            }
            p.firstTurn=integer(node,"first_turn",0,INT32_MAX);p.citySlots=integer(node,"city_draw_slots",2,INT32_MAX);
            p.minimumSize=integer(node,"minimum_city_size",1,INT32_MAX);
            static const std::set<std::string> kinds={"earthquake","plague","flood","volcano","famine","fire","piracy","unrest"};
            if (!node["outcomes"].isArray() || node["outcomes"].size()>INT32_MAX) throw std::runtime_error("Invalid disaster outcomes");
            for (const auto& item:node["outcomes"].array) {
                if (!kinds.count(item.str)) throw std::runtime_error("Unknown city disaster");
                p.outcomes.push_back(item.str);
            }
        }
        if (root.contains("rival_space_program")) {
            const auto& space=root["rival_space_program"];
            const auto& layout=space["layout"];const auto& masses=space["masses"];
            if (!layout.isArray() || layout.size()<2 || layout.size()>256 || !masses.isArray() || masses.size()!=9)
                throw std::runtime_error("Invalid rival spacecraft layout");
            next.rivalShipModuleStart=size_t(integer(space,"module_start",0,int(layout.size())-1));
            auto value=[](const J& n,int maximum) {
                if (n.type!=J::Type::Number || n.number<0 || n.number>maximum || std::floor(n.number)!=n.number)
                    throw std::runtime_error("Invalid spacecraft layout value");
                return int(n.number);
            };
            for (size_t i=0;i<masses.size();++i) next.rivalShipMasses[i]=value(masses.at(i),100);
            for (const auto& row:layout.array) {
                if (!row.isArray() || row.size()!=3) throw std::runtime_error("Invalid spacecraft mounting point");
                next.rivalShipLayout.push_back({value(row.at(0),31),value(row.at(1),31),value(row.at(2),8)});
            }
        }
        if (root.contains("rival_council")) {
            const auto& node=root["rival_council"];auto& p=next.rivalCouncil;
            p.enabled=boolean(node,"enabled");
            p.reviewPeriod=integer(node,"review_period",1,10000);
            p.contactPeriod=integer(node,"contact_period",1,10000);
            if (node.contains("surprise_draw_range")) p.surpriseRange=integer(node,"surprise_draw_range",1,10000);
            p.interventionPeriod=integer(node,"intervention_period",1,10000);
            p.interventionSpacing=integer(node,"intervention_spacing",1,p.interventionPeriod);
            p.warRatio=integer(node,"war_ratio",1,100);
            p.earlyExchange=integer(node,"early_exchange_advances",0,10000);
            p.envoyDistance=integer(node,"envoy_distance",1,10000);
            p.missileLimit=integer(node,"missile_force_limit",1,10000);p.missileQueueLimit=integer(node,"missile_queue_limit",1,10000);
            p.missileReserve=integer(node,"missile_reserve",0,10000);p.missileRange=integer(node,"missile_city_range",1,10000);
            p.missileCitySize=integer(node,"missile_minimum_city_size",1,10000);p.missileScore=integer(node,"missile_minimum_score",1,10000);
        }
        if (root.contains("government_transition")) {
            const auto& node=root["government_transition"];auto& p=next.governmentTransition;
            if (!node.isObject()) throw std::runtime_error("Invalid government transition rules");
            std::set<std::string> seen;
            for (const auto& field:node.object)
                if ((field.first!="enabled" && field.first!="period_turns" && field.first!="anarchy") || !seen.insert(field.first).second)
                    throw std::runtime_error("Unknown or duplicate government transition rule");
            p.enabled=boolean(node,"enabled");p.period=integer(node,"period_turns",1,10000);
            p.anarchy=string(node,"anarchy");
        }
        if (root.contains("contact_scheduling")) {
            const auto& policy=root["contact_scheduling"];
            if(!policy.isObject() || policy.object.size()!=1 || policy.object.front().first!="enabled")
                throw std::runtime_error("Invalid contact scheduling policy");
            next.contactScheduling=boolean(policy,"enabled");
        }
        if (root.contains("peace_meetings")) {
            const auto& n=root["peace_meetings"];auto& p=next.peaceMeeting;
            if(!n.isObject()) throw std::runtime_error("Invalid peace meeting rules");
            const std::set<std::string> allowed={"enabled","first_contact_divisor","price_divisor","price_unit","maximum_price_steps","normal_mercy","chieftain_mercy","power_ratio","treaty_delay_turns","senate_governments"};
            std::set<std::string> seen;for(const auto& f:n.object) if(!allowed.count(f.first) || !seen.insert(f.first).second) throw std::runtime_error("Unknown or duplicate peace meeting rule");
            p.enabled=boolean(n,"enabled");p.treatyDelay=uint64_t(integer(n,"treaty_delay_turns",0,10000));
            for(const auto& f:std::vector<std::pair<const char*,int*>>{{"first_contact_divisor",&p.firstDivisor},{"price_divisor",&p.priceDivisor},{"price_unit",&p.priceUnit},{"maximum_price_steps",&p.maximumSteps},{"normal_mercy",&p.normalMercy},{"chieftain_mercy",&p.chieftainMercy},{"power_ratio",&p.powerRatio}})
                *f.second=integer(n,f.first,1,10000);
            if(!n["senate_governments"].isArray()) throw std::runtime_error("Invalid Senate governments");
            for(const auto& id:n["senate_governments"].array)
                if(id.type!=J::Type::String || !p.senate.insert(id.str).second) throw std::runtime_error("Invalid Senate government");
        }
        if (root.contains("city_growth")) {
            const auto& growth=root["city_growth"];
            if (!growth.isObject()) throw std::runtime_error("Invalid city growth rules");
            for (const auto& field:growth.object) if (field.first!="enabled" && field.first!="rival_food_box_percent")
                throw std::runtime_error("Unknown city growth rule");
            next.cityGrowth.enabled=boolean(growth,"enabled");
            const auto& factors=growth["rival_food_box_percent"];
            if (!factors.isArray() || factors.size()!=5) throw std::runtime_error("Invalid rival food box factors");
            for (size_t i=0;i<5;++i) {
                const auto& f=factors.at(i);
                if (f.type!=J::Type::Number || !std::isfinite(f.number) || std::floor(f.number)!=f.number || f.number<1 || f.number>10000)
                    throw std::runtime_error("Invalid rival food box factor");
                next.cityGrowth.rivalFoodBoxPercent[i]=f.asInt();
            }
        }
        if (root.contains("rival_production")) {
            const auto& production=root["rival_production"];
            if (!production.isObject()) throw std::runtime_error("Invalid rival production rules");
            for (const auto& field:production.object) if (field.first!="enabled" && field.first!="cost_percent" && field.first!="disorder_purchase")
                throw std::runtime_error("Unknown rival production rule");
            next.rivalProduction.enabled=boolean(production,"enabled");
            if (production.contains("disorder_purchase")) {
                const auto& purchase=production["disorder_purchase"];
                if (!purchase.isObject() || purchase.size()!=2) throw std::runtime_error("Invalid rival disorder purchase rules");
                next.rivalProduction.disorderTreasuryDivisor=integer(purchase,"treasury_divisor",1,10000);
                next.rivalProduction.purchaseGoldPerShield=integer(purchase,"gold_per_shield",1,10000);
            }
            const auto& factors=production["cost_percent"];
            if (!factors.isArray() || factors.size()!=5) throw std::runtime_error("Invalid rival production factors");
            for (size_t i=0;i<5;++i) {
                const auto& f=factors.at(i);
                if (f.type!=J::Type::Number || !std::isfinite(f.number) || std::floor(f.number)!=f.number || f.number<1 || f.number>10000)
                    throw std::runtime_error("Invalid rival production factor");
                next.rivalProduction.costPercent[i]=f.asInt();
            }
        }
        const auto& combat=root["combat"];
        if (!combat.isObject()) throw std::runtime_error("Missing combat rules");
        next.combat.movementCost=integer(combat,"movement_cost_thirds",1,INT32_MAX);
        next.combat.promotionPercent=integer(combat,"promotion_percent",0,100);
        next.combat.stackLoss=boolean(combat,"stack_loss_outside_city_or_fortress");
        auto difficultyFactors=[&](const char* key,std::array<int,5>& values) {
            const auto& factors=combat[key];
            if (!factors.isArray() || factors.size()!=values.size()) throw std::runtime_error("Invalid combat difficulty factors");
            for (size_t i=0;i<values.size();++i) {
                const auto& f=factors.at(i);
                if (f.type!=J::Type::Number || !std::isfinite(f.number) || std::floor(f.number)!=f.number || f.number<0 || f.number>10000)
                    throw std::runtime_error("Invalid combat difficulty factor");
                values[i]=f.asInt();
            }
        };
        difficultyFactors("human_attack_percent",next.combat.humanAttackPercent);
        difficultyFactors("enemy_attack_percent",next.combat.enemyAttackPercent);
        auto techList=[&](const J& list) {
            if (!list.isArray()) throw std::runtime_error("Invalid technology list");
            std::vector<std::string> result;std::unordered_set<std::string> seen;
            for (const auto& entry:list.array) {
                if (entry.type!=J::Type::String || entry.str.empty() || !seen.insert(entry.str).second)
                    throw std::runtime_error("Invalid or repeated technology identifier");
                result.push_back(entry.str);
            }
            return result;
        };
        if (!root["technologies"].isArray() || !root["technologies"].size()) throw std::runtime_error("Missing technology tree");
        std::unordered_set<std::string> techIds;
        for (const auto& node:root["technologies"].array) {
            TechnologyRule t;t.id=string(node,"id");t.name=string(node,"name");t.required=techList(node["requires"]);
            t.effects=effects(node["effects"]);t.repeatable=boolean(node,"repeatable");
            t.removesBuildings=techList(node["removes_buildings"]);
            if (!techIds.insert(t.id).second) throw std::runtime_error("Duplicate technology id");
            next.technologies.push_back(std::move(t));
        }
        auto checkTechs=[&](const std::vector<std::string>& list) {
            for (const auto& id:list) if (next.technology(id)<0) throw std::runtime_error("Unknown required technology: "+id);
        };
        std::vector<int> visited(next.technologies.size());
        std::function<void(size_t)> visit=[&](size_t index) {
            if (visited[index]==1) throw std::runtime_error("Cyclic technology prerequisites");
            if (visited[index]==2) return;
            visited[index]=1;checkTechs(next.technologies[index].required);
            for (const auto& id:next.technologies[index].required) visit(size_t(next.technology(id)));
            visited[index]=2;
        };
        for (size_t i=0;i<visited.size();++i) visit(i);
        std::unordered_set<std::string> governments;
        if (!root["governments"].isArray() || !root["governments"].size()) throw std::runtime_error("Missing governments");
        for (const auto& node:root["governments"].array) {
            GovernmentRule g;g.id=string(node,"id");g.name=string(node,"name");g.required=techList(node["requires"]);
            checkTechs(g.required);g.effects=effects(node["effects"]);
            if (!governments.insert(g.id).second) throw std::runtime_error("Duplicate government");
            next.governments.push_back(std::move(g));
        }
        next.defaultGovernment=string(root,"default_government");
        for(const auto& id:next.peaceMeeting.senate) if(next.government(id)<0) throw std::runtime_error("Unknown Senate government");
        if (root.contains("government_transition") && next.government(next.governmentTransition.anarchy)<0)
            throw std::runtime_error("Unknown anarchy government");
        if (next.governmentTransition.enabled && std::none_of(next.governments.begin(),next.governments.end(),[&](const GovernmentRule& g){
            return g.id!=next.governmentTransition.anarchy && g.required.empty();
        })) throw std::runtime_error("Government transition requires an available basic government");
        if (next.government(next.defaultGovernment)<0 || !next.governments[size_t(next.government(next.defaultGovernment))].required.empty()) throw std::runtime_error("Unavailable starting government");
        next.research.minimumCost=counter(root["research"],"minimum_cost",1);
        next.research.perAdvanceCost=counter(root["research"],"per_advance_cost",1);
        next.research.bonusTechnologies=counter(root["research"],"bonus_technologies");
        next.research.difficulty=integer(root["research"],"difficulty",0,4);
        next.research.earlyFloor=integer(root["research"],"early_cost_floor",0,10000);
        next.research.initialCount=counter(root["research"],"initial_advance_count",1);
        const auto& offers=root["research"]["offer_selection"];
        next.research.offerPeriod=counter(offers,"period");
        next.research.protectedChoices=counter(offers,"protected_choices");
        next.research.offerMinimumDifficulty=integer(offers,"minimum_difficulty",0,4);
        if (!offers["order"].isArray()) throw std::runtime_error("Missing research offer order");
        std::unordered_set<int> offered;
        for (const auto& entry:offers["order"].array) {
            if (entry.isNull()) { next.research.offerOrder.push_back(-1);continue; }
            const int index=next.technology(entry.asString());
            if (entry.type!=J::Type::String || index<0 || !offered.insert(index).second)
                throw std::runtime_error("Unknown or duplicate research offer");
            next.research.offerOrder.push_back(index);
        }
        if (offered.size()!=next.technologies.size()) throw std::runtime_error("Research offer order omits a technology");
        next.startingYear=integer(root["calendar"],"start_year",INT32_MIN,INT32_MAX);
        if (!root["calendar"]["periods"].isArray() || !root["calendar"]["periods"].size()) throw std::runtime_error("Missing calendar periods");
        int64_t previous=INT64_MIN;
        for (const auto& period:root["calendar"]["periods"].array) {
            const int until=integer(period,"before_year",INT32_MIN,INT32_MAX),step=integer(period,"step",1,10000);
            if (until<=previous) throw std::runtime_error("Unordered calendar periods");
            previous=until;next.calendar.emplace_back(until,step);
        }
        next.research.starting=techList(root["research"]["starting_technologies"]);checkTechs(next.research.starting);
        for (const auto& id:next.research.starting) for (const auto& required:next.technologies[size_t(next.technology(id))].required)
            if (std::find(next.research.starting.begin(),next.research.starting.end(),required)==next.research.starting.end())
                throw std::runtime_error("Starting technologies omit a prerequisite");
        if (!root["civilizations"].isArray() || !root["civilizations"].size()) throw std::runtime_error("Missing civilizations");
        std::unordered_set<std::string> civilizations;
        for (const auto& node:root["civilizations"].array) {
            CivilizationRule c;c.id=string(node,"id");c.name=string(node,"name");c.leader=string(node,"leader");
            if (node.contains("personality")) {
                const auto& t=node["personality"];
                c.traits={integer(t,"aggression",-1,1),integer(t,"expansion",-1,1),integer(t,"civilization",-1,1)};
            }
            if (!civilizations.insert(c.id).second) throw std::runtime_error("Duplicate civilization id");
            c.starting=techList(node["starting_technologies"]);checkTechs(c.starting);
            for (const auto& id:c.starting) for (const auto& required:next.technologies[size_t(next.technology(id))].required)
                if (std::find(c.starting.begin(),c.starting.end(),required)==c.starting.end() &&
                    std::find(next.research.starting.begin(),next.research.starting.end(),required)==next.research.starting.end())
                    throw std::runtime_error("Civilization starting technologies omit a prerequisite");
            if (!node["city_names"].isArray() || !node["city_names"].size()) throw std::runtime_error("Missing civilization city names");
            for (const auto& name:node["city_names"].array) {
                if (name.type!=J::Type::String || name.str.empty() || !scrp::Utf8::valid(name.str)) throw std::runtime_error("Invalid civilization city name");
                c.cityNames.push_back(name.str);
            }
            next.civilizations.push_back(std::move(c));
        }
        next.defaultCivilization=string(root,"default_civilization");
        if (next.civilization(next.defaultCivilization)<0) throw std::runtime_error("Unknown default civilization");
        auto production=[&](const J& node,ProductionRule& p) {
            p.required=techList(node["requires"]);checkTechs(p.required);
            if (!node["obsolete_by"].isNull()) { p.obsolete=string(node,"obsolete_by");checkTechs({p.obsolete}); }
        };
        const auto& world = root["world"];
        next.width = integer(world, "width", 8, std::numeric_limits<int>::max());
        next.height = integer(world, "height", 8, std::numeric_limits<int>::max());
        next.startX = integer(world, "start_x", 0, next.width - 1); next.startY = integer(world, "start_y", 1, next.height - 2);
        next.wrapX = boolean(world, "wrap_x");
        if (world.contains("resource_pattern")) {
            const auto& p=world["resource_pattern"];
            if (!p.isObject() || p.size()!=4) throw std::runtime_error("Invalid resource pattern");
            next.resourcePattern={integer(p,"block",1,32767),integer(p,"column_step",0,32767),
                integer(p,"row_step",0,32767),integer(p,"polar_rows",0,32767)};
        }
        const auto& economyRules=root["cities"]["economy"];
        if (economyRules.contains("celebration")) {
            const auto& p=economyRules["celebration"];
            if (!p.isObject() || p.size()!=2 || !p["trade_bonus"].isObject()) throw std::runtime_error("Invalid celebration policy");
            next.celebration.minimumPopulation=integer(p,"minimum_population",1,INT32_MAX);
            for (const auto& entry:p["trade_bonus"].object) {
                if (next.government(entry.first)<0) throw std::runtime_error("Unknown celebration government");
                next.celebration.tradeBonus.emplace(entry.first,integer(p["trade_bonus"],entry.first.c_str(),0,10000));
            }
        }
        next.allowFirstStep = boolean(root["movement"], "allow_first_step");
        if (root["movement"].contains("improved_human_routes"))
            next.improvedHumanRoutes = boolean(root["movement"], "improved_human_routes");
        if (root["movement"].contains("improved_rival_routes"))
            next.improvedRivalRoutes = boolean(root["movement"], "improved_rival_routes");
        next.dosImprovedRivalRoutes = root["movement"].contains("dos_improved_rival_routes")
            ? boolean(root["movement"], "dos_improved_rival_routes") : next.improvedRivalRoutes;
        next.citySight = integer(root["cities"], "sight", 0, std::numeric_limits<int>::max());
        const auto& names = root["cities"]["names"];
        if (!names.isArray() || names.array.empty()) throw std::runtime_error("Missing city names");
        for (const auto& name : names.array) {
            if (name.type != J::Type::String || name.str.empty() || !scrp::Utf8::valid(name.str)) throw std::runtime_error("Invalid city name");
            next.cityNames.push_back(name.str);
        }
        if (!root["terrains"].isArray() || root["terrains"].array.empty())
            throw std::runtime_error("Missing terrains");
        std::unordered_set<std::string> ids;
        for (const auto& node : root["terrains"].array) {
            TerrainRule t; t.id = string(node, "id"); t.name = string(node, "name");
            if (!ids.insert(t.id).second) throw std::runtime_error("Duplicate terrain id");
            t.movement = integer(node, "movement", 1, std::numeric_limits<int>::max() / 3); t.land = boolean(node, "land");
            t.defensePercent=integer(node,"defense_percent",0,10000);
            if (!node["shield_pattern"].isNull()) arrayInts(node,"shield_pattern",t.shieldPattern.data(),3,10000);
            if (node.contains("shield_mask_excludes")) t.shieldMaskExcludes=boolean(node,"shield_mask_excludes");
            arrayInts(node, "color", t.color, 3, 255);
            for (int i = 0; i < 3; ++i) {
                const char* fields[] = {"food","shields","trade"};
                t.yield[i] = counter(node["yield"], fields[i]);
            }
            if (node.contains("resource")) {
                const auto& data=node["resource"];
                if (!data.isObject() || data.size()!=2 || !data["yield"].isObject() || data["yield"].size()!=3 || node.contains("special_shields"))
                    throw std::runtime_error("Invalid terrain resource");
                t.resource=TerrainResource{string(data,"id"),{counter(data["yield"],"food"),counter(data["yield"],"shields"),counter(data["yield"],"trade")}};
            } else if (node.contains("special_shields")) {
                t.resource=TerrainResource{"",{t.yield[0],counter(node,"special_shields"),t.yield[2]}};
            }
            next.terrains.push_back(t);
        }
        for (size_t i=0;i<next.terrains.size();++i) {
            const auto& node=root["terrains"].at(i);
            for (const auto kind:{Work::Road,Work::Irrigation,Work::Mine}) {
                auto& spec=next.terrains[i].work[size_t(kind)-1];
                const auto& value=node["work"][workName(kind)];
                spec.turns=counter(value,"turns");spec.bonus=counter(value,"bonus");
                if (!value["result"].isNull()) {
                    spec.result=next.terrain(string(value,"result"));
                    if (spec.result<0 || !next.terrains[size_t(spec.result)].land || kind==Work::Road || spec.bonus)
                        throw std::runtime_error("Invalid work terrain result");
                }
                if ((!next.terrains[i].land && spec.turns) ||
                    (!spec.turns && (spec.bonus || spec.result>=0))) throw std::runtime_error("Invalid disabled terrain work");
            }
        }
        const auto& improvements=root["improvements"];
        if (!improvements["terrain_change_work"].isArray()) throw std::runtime_error("Missing terrain-change work policy");
        for (const auto& value:improvements["terrain_change_work"].array) {
            const auto kind=workKind(value.asString());
            if (value.type!=J::Type::String || (kind!=Work::Irrigation && kind!=Work::Mine) ||
                std::find(next.improvements.terrainChangeWork.begin(),next.improvements.terrainChangeWork.end(),kind)!=next.improvements.terrainChangeWork.end())
                throw std::runtime_error("Invalid or repeated terrain-change work");
            next.improvements.terrainChangeWork.push_back(kind);
        }
        if (!improvements["pillage_priority"].isArray() || improvements["pillage_priority"].array.empty())
            throw std::runtime_error("Missing pillage priority");
        for (const auto& value:improvements["pillage_priority"].array) {
            const auto kind=workKind(value.asString());
            if (value.type!=J::Type::String || (kind!=Work::Road && kind!=Work::Railroad && kind!=Work::Irrigation && kind!=Work::Mine) ||
                std::find(next.improvements.pillagePriority.begin(),next.improvements.pillagePriority.end(),kind)!=next.improvements.pillagePriority.end())
                throw std::runtime_error("Invalid or repeated pillage improvement");
            next.improvements.pillagePriority.push_back(kind);
        }
        next.improvements.pollutionCleanup.turns=counter(improvements,"pollution_cleanup_turns",1);
        next.improvements.pollutionYieldDivisor=counter(improvements,"pollution_yield_divisor",1);
        next.improvements.roadMovement=integer(improvements,"road_movement_thirds",1,std::numeric_limits<int>::max());
        next.improvements.cityRoad=boolean(improvements,"city_road");
        next.improvements.railroad.turns=counter(improvements,"railroad_turns",1);
        next.improvements.roadAutoRailroad=boolean(improvements,"road_auto_railroad");
        next.improvements.fortress.turns=counter(improvements,"fortress_turns",1);
        next.improvements.bridgeTechnology=string(improvements,"bridge_technology");
        next.improvements.railroadTechnology=string(improvements,"railroad_technology");
        next.improvements.fortressTechnology=string(improvements,"fortress_technology");
        checkTechs({next.improvements.bridgeTechnology,next.improvements.railroadTechnology,next.improvements.fortressTechnology});
        const auto& water=improvements["irrigation_water"];
        next.improvements.citiesSupplyWater=boolean(water,"cities_supply_water");
        auto terrainList=[&](const J& list,std::vector<int>& out) {
            if (!list.isArray()) throw std::runtime_error("Invalid improvement terrain list");
            std::unordered_set<int> seen;
            for (const auto& value:list.array) {
                const int id=next.terrain(value.asString());
                if (value.type!=J::Type::String || id<0 || !seen.insert(id).second) throw std::runtime_error("Unknown or duplicate improvement terrain");
                out.push_back(id);
            }
        };
        terrainList(improvements["bridge_terrains"],next.improvements.bridgeTerrains);
        terrainList(improvements["city_irrigation"],next.improvements.cityIrrigation);
        terrainList(water["terrains"],next.improvements.waterTerrains);
        terrainList(water["self_terrains"],next.improvements.selfWaterTerrains);
        if (root["rival_expansion"].contains("engineering")) {
            const auto& config=root["rival_expansion"]["engineering"];auto& p=next.rivalEngineering;
            if (!config.isObject() || config.size()!=10) throw std::runtime_error("Invalid rival engineering fields");
            p.enabled=boolean(config,"enabled");p.radius=integer(config,"city_radius",1,64);
            p.searchDistance=integer(config,"search_distance",0,p.radius);
            p.minimumPopulation=integer(config,"minimum_population",1,10000);
            p.smallCityTerrain=next.terrain(string(config,"small_city_terrain"));
            p.terrainTechnology=string(config,"terrain_technology");
            if (p.smallCityTerrain<0 || next.technology(p.terrainTechnology)<0) throw std::runtime_error("Invalid rival engineering rules");
            terrainList(config["early_terrains"],p.earlyTerrains);terrainList(config["advanced_terrains"],p.advancedTerrains);
            terrainList(config["farm_road_terrains"],p.farmRoadTerrains);terrainList(config["city_road_terrains"],p.cityRoadTerrains);
        }
        for (const int id:next.improvements.cityIrrigation)
            if (!next.terrains[size_t(id)].work[1].turns || next.terrains[size_t(id)].work[1].result>=0)
                throw std::runtime_error("City irrigation requires an irrigable terrain");
        if (!water["offsets"].isArray()) throw std::runtime_error("Invalid irrigation water offsets");
        std::unordered_set<std::string> waterPositions;
        for (const auto& offset:water["offsets"].array) {
            if (!offset.isArray() || offset.size()!=2) throw std::runtime_error("Invalid irrigation water offset");
            int xy[2];
            for (size_t i=0;i<2;++i) {
                const auto& n=offset.at(i);
                if (n.type!=J::Type::Number || !std::isfinite(n.number) || std::floor(n.number)!=n.number ||
                    n.number < -std::numeric_limits<int>::max() || n.number > std::numeric_limits<int>::max())
                    throw std::runtime_error("Invalid irrigation water coordinate");
                xy[i]=n.asInt();
            }
            if ((!xy[0] && !xy[1]) || !waterPositions.insert(std::to_string(xy[0])+","+std::to_string(xy[1])).second)
                throw std::runtime_error("Duplicate or central irrigation water offset");
            next.improvements.waterOffsets.emplace_back(xy[0],xy[1]);
        }
        if (!root["units"].isArray() || root["units"].array.empty())
            throw std::runtime_error("Missing units");
        ids.clear();
        for (const auto& node : root["units"].array) {
            UnitRule u; u.id = string(node, "id"); u.name = string(node, "name");
            if (!ids.insert(u.id).second) throw std::runtime_error("Duplicate unit id");
            u.movement = integer(node, "movement_thirds", 1, std::numeric_limits<int>::max()); u.sight = integer(node, "sight", 0, std::numeric_limits<int>::max());
            u.foundCity = boolean(node, "found_city");
            u.cost = counter(node, "shield_cost", 1);
            production(node,u);
            u.populationCost = counter(node, "population_cost");
            u.foodSupport = counter(node, "food_support");
            u.workPerTurn = counter(node,"work_per_turn");
            const auto domain=string(node,"domain");
            if (domain!="land" && domain!="sea" && domain!="air") throw std::runtime_error("Unknown unit domain");
            u.domain=domain=="sea" ? Domain::Sea : domain=="air" ? Domain::Air : Domain::Land;
            u.attack=integer(node,"attack",0,10000);u.defense=integer(node,"defense",0,10000);
            u.fuel=integer(node,"fuel_turns",0,10000);u.capacity=integer(node,"transport_capacity",0,10000);
            u.ability=string(node,"ability");
            if (u.ability!="none" && u.ability!="settler" && u.ability!="diplomat" && u.ability!="caravan" && u.ability!="nuclear") throw std::runtime_error("Unknown unit ability");
            u.requiredWonders=techList(node["requires_wonders"]);
            u.militarySupport=boolean(node,"military_support");u.ignoresWalls=boolean(node,"ignores_walls");
            u.submarine=boolean(node,"submarine");u.carrier=boolean(node,"carrier");u.trireme=boolean(node,"trireme");
            u.interceptsAir=boolean(node,"intercepts_air");u.attackExhaustsMovement=boolean(node,"attack_exhausts_movement");
            u.canPillage=boolean(node,"can_pillage");
            next.units.push_back(u);
        }
        if (root.contains("barbarian_raids")) {
            const auto& row=root["barbarian_raids"];auto& r=next.raids;
            r.enabled=boolean(row,"enabled");
            arrayInts(row,"first_turn_by_difficulty",r.firstTurn,5,INT32_MAX);
            r.period=integer(row,"pirate_period",1,INT32_MAX);r.crewInterval=integer(row,"crew_interval",1,INT32_MAX);
            r.polarMargin=integer(row,"polar_margin",0,INT32_MAX/2);r.minimumSea=integer(row,"minimum_sea_area",1,INT32_MAX);
            r.landingDistance=integer(row,"landing_distance",1,INT32_MAX);r.citySlots=integer(row,"city_draw_slots",1,INT32_MAX);
            r.radius=integer(row,"search_radius",1,INT32_MAX/2);r.attempts=integer(row,"attempts",1,INT32_MAX);
            r.minimumDistance=integer(row,"minimum_city_distance",1,INT32_MAX);
            r.minimumFighters=integer(row,"minimum_fighters",1,INT32_MAX-1);
            r.maximumFighters=integer(row,"maximum_fighters",r.minimumFighters,INT32_MAX-1);
            if (row.contains("sack_attack_max")) r.sackAttack=integer(row,"sack_attack_max",0,INT32_MAX);
            r.targetBase=integer(row,"pirate_target_base",0,INT32_MAX);
            auto roster=[&](const char* key,int (&types)[2],Domain domain) {
                const auto& list=row[key];
                if (!list.isArray() || list.size()!=2) throw std::runtime_error("Invalid barbarian roster");
                for (int i=0;i<2;++i) {
                    types[i]=next.unit(list.at(size_t(i)).asString());
                    if (types[i]<0 || next.units[size_t(types[i])].domain!=domain) throw std::runtime_error("Invalid barbarian unit");
                }
            };
            roster("ships",r.ship,Domain::Sea);roster("marines",r.marine,Domain::Land);
            roster("early_army",r.early,Domain::Land);roster("late_army",r.late,Domain::Land);
            r.leader=next.unit(string(row,"leader"));
            if (r.leader<0 || next.units[size_t(r.leader)].domain!=Domain::Land ||
                next.units[size_t(r.ship[0])].capacity<3 || next.units[size_t(r.ship[1])].capacity<4)
                throw std::runtime_error("Invalid barbarian leader or transport capacity");
            auto advance=[&](const char* key) {
                auto id=string(row,key);
                if (next.technology(id)<0) throw std::runtime_error("Unknown barbarian era technology");
                return id;
            };
            r.nativeUnrest=advance("native_unrest");r.guerrillas=advance("guerrillas");
            r.knights=advance("mounted_marines");r.stopPirates=advance("end_of_piracy");
        }
        if (root.contains("tribal_huts")) {
            const auto& row=root["tribal_huts"];auto& huts=next.huts;
            if (row["enabled"].type!=scrp::JsonValue::Type::Bool) throw std::runtime_error("Invalid tribal hut switch");
            huts.enabled=row["enabled"].boolean;
            huts.gold=integer(row,"gold",0,INT32_MAX);
            if (row.contains("site_influence_radius")) huts.siteInfluenceRadius=integer(row,"site_influence_radius",1,32);
            huts.leaderRansom=integer(row,"barbarian_leader_ransom",0,INT32_MAX);
            huts.minimumDistance=integer(row,"minimum_distance",0,INT32_MAX);
            huts.lastScrollYear=integer(row,"last_scroll_year",INT32_MIN,INT32_MAX);
            huts.minimumQuality=integer(row,"minimum_site_quality",0,7);
            if (!row["mercenaries"].isArray() || row["mercenaries"].size()!=2) throw std::runtime_error("Expected two hut unit types");
            for (size_t i=0;i<2;++i) {
                huts.mercenaries[i]=row["mercenaries"].at(i).asString();
                if (next.unit(huts.mercenaries[i])<0) throw std::runtime_error("Unknown hut unit");
            }
        }
        if (root.contains("climate_events")) {
            const auto& data=root["climate_events"];auto& p=next.climate;
            p.pollutionWeight=integer(data,"pollution_weight",1,100);
            p.previousWarmingWeight=integer(data,"previous_warming_weight",0,100);
            p.warning=integer(data,"warning",1,99);p.threshold=integer(data,"threshold",p.warning,99);
            p.minimumPollution=integer(data,"minimum_pollution",0,INT32_MAX);
            p.coastalNeighbors=integer(data,"coastal_neighbors",0,8);
            p.falloutRange=integer(data,"fallout_range",1,INT32_MAX);
            const auto& changes=data["terrain_changes"];if (!changes.isObject()) throw std::runtime_error("Invalid climate terrain changes");
            for (const auto& entry:changes.object) {
                if (next.terrain(entry.first)<0 || !entry.second.isArray() || entry.second.size()!=2) throw std::runtime_error("Invalid climate terrain mapping");
                auto& pair=p.terrainChanges[entry.first];
                for (size_t i=0;i<2;++i) {pair[i]=entry.second.at(i).asString();if (next.terrain(pair[i])<0) throw std::runtime_error("Unknown climate terrain");}
            }
        }
        if (root.contains("coastal_sight")) {
            const auto& node=root["coastal_sight"];auto& policy=next.coastalSight;
            if (!node.isObject() || node.size()!=4u+node.contains("stack_visit_limit") || !node["extended_lookouts"].isArray() || !node["outer_ring"].isArray())
                throw std::runtime_error("Invalid coastal sight policy");
            policy.enabled=boolean(node,"enabled");policy.reportPriority=integer(node,"report_priority",1,127);
            if (node.contains("stack_visit_limit")) {
                if (node["stack_visit_limit"].type==J::Type::Null) policy.stackVisitLimit.reset();
                else policy.stackVisitLimit=counter(node,"stack_visit_limit",1);
            }
            for (const auto& entry:node["extended_lookouts"].array) {
                const int type=entry.type==J::Type::String ? next.unit(entry.str) : -1;
                if (type<0 || next.units[size_t(type)].extendedLookout) throw std::runtime_error("Unknown or duplicate coastal lookout");
                next.units[size_t(type)].extendedLookout=true;
            }
            std::set<std::pair<int,int>> unique;
            for (const auto& pair:node["outer_ring"].array) {
                if (!pair.isArray() || pair.size()!=2) throw std::runtime_error("Invalid coastal sight offset");
                for (const auto& n:pair.array) if (n.type!=J::Type::Number || std::floor(n.number)!=n.number || std::abs(n.number)>2)
                    throw std::runtime_error("Invalid coastal sight coordinate");
                const std::pair<int,int> offset{pair.at(0).asInt(),pair.at(1).asInt()};
                if (std::max(std::abs(offset.first),std::abs(offset.second))!=2 || !unique.insert(offset).second)
                    throw std::runtime_error("Invalid or duplicate coastal sight offset");
                policy.outerRing.push_back(offset);
            }
        }
        if (!root["buildings"].isArray()) throw std::runtime_error("Missing building definitions");
        for (const auto& node:root["buildings"].array) {
            BuildingRule b;b.id=string(node,"id");b.name=string(node,"name");
            if (!ids.insert(b.id).second) throw std::runtime_error("Duplicate production id");
            b.cost=counter(node,"shield_cost",1);b.upkeep=counter(node,"maintenance");production(node,b);
            if (node.contains("enabled")) b.enabled=boolean(node,"enabled");
            if (node.contains("content_requires_knowledge")) b.contentRequiresKnowledge=boolean(node,"content_requires_knowledge");
            b.foodRetention=integer(node["effects"],"food_retention_percent",0,100);
            b.scienceBonus=integer(node["effects"],"science_bonus_percent",0,10000);
            b.walls=boolean(node["effects"],"city_walls");b.effects=effects(node["effects"]);
            b.category=string(node,"category");b.scope=string(node,"scope");b.location=string(node,"location");
            if (b.category!="building" && b.category!="wonder" && b.category!="spaceship") throw std::runtime_error("Unknown building category");
            if (b.scope!="city" && b.scope!="civilization" && b.scope!="continent" && b.scope!="world") throw std::runtime_error("Unknown building scope");
            if (b.location!="any" && b.location!="coast" && b.location!="river_or_mountain") throw std::runtime_error("Unknown building location");
            if (node["exclusive_group"].type!=J::Type::String) throw std::runtime_error("Invalid building exclusion group");
            b.exclusiveGroup=node["exclusive_group"].str;
            if (node.contains("blocked_by_buildings")) b.blockingBuildings=techList(node["blocked_by_buildings"]);
            if (node.contains("prerequisites_require_knowledge")) b.prereqsRequireKnowledge=boolean(node,"prerequisites_require_knowledge");
            b.requiredBuildings=techList(node["requires_buildings"]);b.requiredWonders=techList(node["requires_wonders"]);
            next.buildings.push_back(std::move(b));
        }
        for (const auto& id:next.disasters.demands)
            if (next.building(id)<0) throw std::runtime_error("Unknown unrest improvement");
        if (root.contains("special_missions")) {
            const auto& data=root["special_missions"];auto& p=next.specialMissions;
            p.domesticDistance=integer(data,"domestic_distance",0,INT32_MAX);
            p.routeLimit=integer(data,"route_limit",1,INT32_MAX);
            p.deliveryDistanceBonus=integer(data,"delivery_distance_bonus",0,INT32_MAX);
            p.deliveryDivisor=integer(data,"delivery_divisor",1,INT32_MAX);
            p.domesticDivisor=integer(data,"domestic_divisor",1,INT32_MAX);
            p.foreignDivisor=integer(data,"foreign_divisor",1,INT32_MAX);
            p.routeRounding=integer(data,"route_rounding",0,INT32_MAX);
            p.bribeBase=integer(data,"bribe_base",0,INT32_MAX);
            p.revoltBase=integer(data,"revolt_base",0,INT32_MAX);
            p.palaceDistanceCap=integer(data,"palace_distance_cap",1,INT32_MAX);
            p.sabotageRolls=integer(data,"sabotage_rolls",1,10000);
            if (data.contains("sabotage_targets")) {
                const auto& targets=data["sabotage_targets"];
                if (!targets.isArray() || targets.size()!=24) throw std::runtime_error("Expected 24 sabotage slots");
                std::set<std::string> seen;
                for (const auto& target:targets.array) {
                    if (target.type!=J::Type::String || next.building(target.str)<0 || !seen.insert(target.str).second)
                        throw std::runtime_error("Invalid sabotage target");
                    p.sabotageTargets.push_back(target.str);
                }
            } else {
                for (const auto& b:next.buildings) {
                    if (p.sabotageTargets.size()==24) break;
                    p.sabotageTargets.push_back(b.id);
                }
            }
            if (data.contains("goods")) p.goods=techList(data["goods"]);
            p.deliveryReductions=techList(data["delivery_reductions"]);checkTechs(p.deliveryReductions);
        }
        auto checkWonders=[&](const std::vector<std::string>& list) {
            for (const auto& id:list) {
                const int b=next.building(id);
                if (b<0 || next.buildings[size_t(b)].category!="wonder") throw std::runtime_error("Unknown required wonder: "+id);
            }
        };
        for (const auto& u:next.units) checkWonders(u.requiredWonders);
        std::vector<int> buildingVisited(next.buildings.size());
        std::function<void(size_t)> visitBuilding=[&](size_t i) {
            if (buildingVisited[i]==1) throw std::runtime_error("Cyclic building prerequisites");
            if (buildingVisited[i]==2) return;
            buildingVisited[i]=1;checkWonders(next.buildings[i].requiredWonders);
            for (const auto& id:next.buildings[i].blockingBuildings) if (next.building(id)<0) throw std::runtime_error("Unknown blocking building: "+id);
            for (const auto& id:next.buildings[i].requiredBuildings) {
                const int b=next.building(id);if (b<0) throw std::runtime_error("Unknown required building");
                visitBuilding(size_t(b));
            }
            buildingVisited[i]=2;
        };
        for (size_t i=0;i<next.buildings.size();++i) visitBuilding(i);
        for (const auto& t:next.technologies) for (const auto& id:t.removesBuildings)
            if (next.building(id)<0) throw std::runtime_error("Unknown removed building");
        for (const auto* name : {"ocean", "grassland", "arctic"})
            if (next.terrain(name) < 0) throw std::runtime_error(std::string("Generator requires terrain: ") + name);
        if (next.terrains[next.terrain("ocean")].land || !next.terrains[next.terrain("grassland")].land)
            throw std::runtime_error("Invalid ocean/grassland movement domain");
        if (next.unit(root["start_unit"].asString()) < 0) throw std::runtime_error("Unknown starting unit");
        const auto& economy = root["cities"]["economy"];
        arrayInts(economy,"trade_rates",next.economy.tradeRates.data(),3,10);
        if (next.economy.tradeRates[0]+next.economy.tradeRates[1]+next.economy.tradeRates[2]!=10)
            throw std::runtime_error("Trade rates must sum to ten");
        next.economy.populationPerStep=counter(economy,"population_per_step",1);
        if (economy.contains("productive_specialist_slots")) next.economy.productiveSpecialistSlots=integer(economy,"productive_specialist_slots",0,INT32_MAX);
        const char* specialistYields[]={"luxuries","taxes","science"};
        for (const auto role:{Specialist::Entertainer,Specialist::Taxman,Specialist::Scientist}) {
            auto& spec=next.economy.specialists[size_t(role)];const auto& node=economy["specialists"][specialistName(role)];
            spec.minimumPopulation=counter(node,"minimum_population");
            for (size_t i=0;i<3;++i) spec.yield[i]=counter(node,specialistYields[i]);
        }
        if (next.economy.specialists[0].minimumPopulation) throw std::runtime_error("Entertainers must remain available at every city size");
        const auto& cycle=economy["specialist_cycle"];std::unordered_set<int> roles;
        if (!cycle.isArray() || cycle.size()!=3) throw std::runtime_error("Specialist cycle requires all three roles");
        for (size_t i=0;i<3;++i) {
            const int role=specialistKind(cycle.at(i).asString());
            if (cycle.at(i).type!=J::Type::String || role<0 || !roles.insert(role).second) throw std::runtime_error("Unknown or repeated specialist role");
            next.economy.specialistCycle[i]=Specialist(role);
        }
        next.economy.foodPerCitizen = counter(economy,"food_per_citizen");
        next.economy.foodBoxBase = counter(economy,"food_box_base",1);
        next.economy.foodBoxPerCitizen = counter(economy,"food_box_per_citizen");
        next.economy.despotismThreshold = counter(economy,"despotism_penalty_threshold",1);
        const char* fields[] = {"food","shields","trade"};
        for (int i = 0; i < 3; ++i) next.economy.centerMinimum[i] = counter(economy["center_minimum"],fields[i]);
        arrayInts(economy,"worker_priority",next.economy.priority,3,std::numeric_limits<int>::max());
        next.economy.defaultProduction = string(economy,"default_production");
        if (economy.contains("settler_join_limit")) next.economy.settlerJoinLimit=uint64_t(integer(economy,"settler_join_limit",0,INT32_MAX));
        if (economy.contains("founding_defenders")) {
            const auto& defenders=economy["founding_defenders"];
            if (!defenders.isArray()) throw std::runtime_error("Invalid founding defenders");
            for (const auto& id:defenders.array) {
                if (id.type!=J::Type::String || next.unit(id.str)<0) throw std::runtime_error("Unknown founding defender");
                next.economy.foundingDefenders.push_back(id.str);
            }
        }
        if (next.unit(next.economy.defaultProduction) < 0) throw std::runtime_error("Unknown default city production");
        for (const auto& id:{root["start_unit"].asString(),next.economy.defaultProduction}) {
            const auto* p=next.product(id);
            for (const auto& required:p->required) if (std::find(next.research.starting.begin(),next.research.starting.end(),required)==next.research.starting.end())
                throw std::runtime_error("Starting/default unit requires unavailable technology");
            if (!p->obsolete.empty() && std::find(next.research.starting.begin(),next.research.starting.end(),p->obsolete)!=next.research.starting.end())
                throw std::runtime_error("Starting/default unit is obsolete");
        }
        if (!economy["radius"].isArray() || economy["radius"].array.empty()) throw std::runtime_error("Missing city radius");
        std::unordered_set<std::string> positions;
        for (const auto& p : economy["radius"].array) {
            if (!p.isArray() || p.size()!=2) throw std::runtime_error("Invalid city radius offset");
            int xy[2];
            for (int i=0;i<2;++i) {
                if (p.at(i).type!=J::Type::Number || !std::isfinite(p.at(i).number) || std::floor(p.at(i).number)!=p.at(i).number ||
                    p.at(i).number < -std::numeric_limits<int>::max() || p.at(i).number > std::numeric_limits<int>::max())
                    throw std::runtime_error("Invalid city radius coordinate");
                xy[i]=p.at(i).asInt();
            }
            if ((xy[0]==0 && xy[1]==0) || !positions.insert(std::to_string(xy[0])+","+std::to_string(xy[1])).second)
                throw std::runtime_error("Duplicate or central city radius offset");
            next.economy.radius.emplace_back(xy[0],xy[1]);
        }
        if (root.contains("city_management")) {
            const auto& policy=root["city_management"];
            arrayInts(policy,"scarcity_weights",next.economy.scarcityWeights.data(),3,1000);
            if (!policy["worker_scan"].isArray()) throw std::runtime_error("Missing worker scan");
            for (const auto& item:policy["worker_scan"].array) {
                if (!item.isArray() || item.size()!=2) throw std::runtime_error("Invalid worker scan offset");
                std::pair<int,int> pos{item.at(0).asInt(),item.at(1).asInt()};
                if (std::find(next.economy.radius.begin(),next.economy.radius.end(),pos)!=next.economy.radius.end() &&
                    std::find(next.economy.workerScan.begin(),next.economy.workerScan.end(),pos)==next.economy.workerScan.end())
                    next.economy.workerScan.push_back(pos);
            }
            for (auto pos:next.economy.radius) if (std::find(next.economy.workerScan.begin(),next.economy.workerScan.end(),pos)==next.economy.workerScan.end())
                next.economy.workerScan.push_back(pos);
            auto list=[&](const char* key) {
                if (!policy[key].isArray()) throw std::runtime_error("Invalid city management list");
                std::vector<std::string> names;
                for (const auto& value:policy[key].array) {
                    if (value.type!=J::Type::String || value.str.empty()) throw std::runtime_error("Invalid city management identifier");
                    names.push_back(value.str);
                }
                return names;
            };
            for (const auto& id:list("celebration_growth")) next.economy.celebrationGrowth.insert(id);
            next.economy.nationNameOrder=list("nation_name_order");next.economy.overflowNames=list("overflow_names");
        }
        const auto& generator = root["generator"];
        if (root.contains("competition")) {
            const auto& node=root["competition"];auto& c=next.competition;
            if (!node["slots"].isArray() || node["slots"].size()==0 || node["slots"].size()>size_t(INT32_MAX/2-1))
                throw std::runtime_error("Invalid civilization slots");
            std::unordered_set<std::string> assigned;
            for (const auto& pair:node["slots"].array) {
                if (!pair.isArray() || pair.size()!=2) throw std::runtime_error("Invalid civilization pair");
                std::array<std::string,2> slot;
                for (size_t i=0;i<2;++i) {
                    slot[i]=pair.at(i).asString();
                    if (pair.at(i).type!=J::Type::String || next.civilization(slot[i])<0 || !assigned.insert(slot[i]).second)
                        throw std::runtime_error("Invalid civilization slot member");
                }
                c.slots.push_back(std::move(slot));
            }
            if (assigned.size()!=next.civilizations.size()) throw std::runtime_error("Civilizations must have exactly one slot");
            c.defaultCount=integer(node,"default_count",1,int(c.slots.size()));
            c.minimumDistance=integer(node,"minimum_distance",0,INT32_MAX);
            c.distanceRelaxation=integer(node,"distance_relaxation",1,INT32_MAX);
            c.rivalAttempts=integer(node,"rival_attempts",1,INT32_MAX);
            if (!node["choices"].isArray() || node["choices"].size()==0) throw std::runtime_error("Missing competition choices");
            for (const auto& value:node["choices"].array) {
                if (value.type!=J::Type::Number || value.number!=std::floor(value.number) ||
                    value.number<1 || value.number>double(c.slots.size()) ||
                    std::find(c.choices.begin(),c.choices.end(),value.asInt())!=c.choices.end())
                    throw std::runtime_error("Invalid competition choice");
                c.choices.push_back(value.asInt());
            }
            if (std::find(c.choices.begin(),c.choices.end(),c.defaultCount)==c.choices.end())
                throw std::runtime_error("Default competition is not a menu choice");
        }
        if (root.contains("starting_bonuses")) {
            const auto& node=root["starting_bonuses"];auto& b=next.startingBonuses;
            b.enabled=boolean(node,"enabled");
            auto numbers=[&](const J& value,size_t count,int maximum) {
                if (!value.isArray() || value.size()!=count) throw std::runtime_error("Invalid starting bonus array");
                std::vector<int> result;
                for (const auto& item:value.array) {
                    if (item.type!=J::Type::Number || item.number!=std::floor(item.number) || item.number<0 || item.number>maximum)
                        throw std::runtime_error("Invalid starting bonus value");
                    result.push_back(item.asInt());
                }
                return result;
            };
            const auto distances=numbers(node["distances"],2,INT32_MAX);
            std::copy(distances.begin(),distances.end(),b.distances.begin());
            if (b.distances[0]>=b.distances[1]) throw std::runtime_error("Unordered starting distances");
            const auto scores=numbers(node["distance_scores"],4,INT32_MAX/4);
            std::copy(scores.begin(),scores.end(),b.distanceScores.begin());
            b.riverMinimum=integer(node,"river_minimum",0,INT32_MAX);b.riverScore=integer(node,"river_score",0,INT32_MAX/4);
            b.grassMinimum=integer(node,"grass_minimum",0,INT32_MAX);b.grassScore=integer(node,"grass_score",0,INT32_MAX/4);
            b.areaDivisor=integer(node,"area_divisor",1,INT32_MAX);
            if (!node["area_scores"].isArray() || node["area_scores"].size()==0) throw std::runtime_error("Missing starting area scores");
            b.areaScores=numbers(node["area_scores"],node["area_scores"].size(),INT32_MAX/4);
            b.settlerThreshold=integer(node,"settler_threshold",0,INT32_MAX-1);
            b.settlerCompensation=integer(node,"settler_compensation",1,b.settlerThreshold+1);
            b.randomMultiplier=integer(node,"random_multiplier",1,INT32_MAX);
            if (node["personalities"].type!=J::Type::Object || node["advance_weights"].type!=J::Type::Object)
                throw std::runtime_error("Missing starting advance weights");
            for (const auto& entry:node["personalities"].object) {
                if (next.civilization(entry.first)<0) throw std::runtime_error("Unknown starting personality");
                b.personalities.emplace(entry.first,integer(node["personalities"],entry.first.c_str(),INT32_MIN,INT32_MAX));
            }
            for (const auto& entry:node["advance_weights"].object) {
                if (next.technology(entry.first)<0 || !entry.second.isArray() || entry.second.size()!=2)
                    throw std::runtime_error("Invalid starting advance weight");
                std::array<int,2> weight{};
                for (size_t i=0;i<2;++i) {
                    const auto& v=entry.second.at(i);
                    if (v.type!=J::Type::Number || v.number!=std::floor(v.number) || v.number<INT32_MIN || v.number>INT32_MAX)
                        throw std::runtime_error("Invalid starting advance weight");
                    weight[i]=v.asInt();
                }
                for (const auto& personality:b.personalities) {
                    const int64_t value=int64_t(weight[0])+int64_t(weight[1])*personality.second;
                    if (value<0 || value>INT32_MAX/b.randomMultiplier) throw std::runtime_error("Starting advance random range overflow");
                }
                b.advanceWeights.emplace(entry.first,weight);
            }
            if (b.personalities.size()!=next.civilizations.size() || b.advanceWeights.size()!=next.technologies.size())
                throw std::runtime_error("Incomplete starting advance weights");
        }
        if (generator.contains("algorithm")) {
            const auto algorithm=string(generator,"algorithm");
            if (algorithm!="development" && algorithm!="civ1") throw std::runtime_error("Unknown world generator");
            next.generation.native=algorithm=="civ1";
        }
        if (next.generation.native) {
            auto& g=next.generation;const auto& node=generator["civ1"];
            const auto& defaults=node["defaults"];
            g.defaults.landMass=integer(defaults,"land_mass",0,2);
            g.defaults.temperature=integer(defaults,"temperature",0,2);
            g.defaults.climate=integer(defaults,"climate",0,2);
            g.defaults.age=integer(defaults,"age",0,2);
            g.referenceWidth=integer(node,"reference_width",1,32767);
            g.referenceHeight=integer(node,"reference_height",1,32767);
            g.walkLength=integer(node,"walk_length",1,INT32_MAX);
            g.seedMarginX=integer(node,"seed_margin_x",0,INT32_MAX);
            g.seedMarginY=integer(node,"seed_margin_y",0,INT32_MAX);
            g.walkBorder=integer(node,"walk_border",0,INT32_MAX);
            g.coastBorder=integer(node,"coast_border",0,INT32_MAX);
            arrayInts(node,"land_budget",g.landBudget.data(),3,32767);
            arrayInts(node,"rainfall_decay",g.rainfallDecay.data(),3,32767);
            arrayInts(node,"erosion_steps",g.erosionSteps.data(),3,INT32_MAX);
            for (int i=0;i<3;++i) {
                if (!g.landBudget[size_t(i)] || !g.rainfallDecay[size_t(i)] || !g.erosionSteps[size_t(i)])
                    throw std::runtime_error("World generation budgets must be positive");
                const auto& v=node["temperature_adjustment"].at(size_t(i));
                if (node["temperature_adjustment"].size()!=3 || v.type!=J::Type::Number ||
                    v.number!=std::floor(v.number) || v.number< -32767 || v.number>32767)
                    throw std::runtime_error("Invalid temperature adjustment");
                g.temperatureAdjustment[size_t(i)]=v.asInt();
            }
            g.latitudeJitter=integer(node,"latitude_jitter",1,32767);
            g.latitudeOrigin=integer(node,"latitude_origin",0,32767);
            g.latitudeBand=integer(node,"latitude_band",1,32767);
            g.rainEquator=integer(node,"rain_equator",0,32767);
            g.westRainLatitude=integer(node,"west_rain_latitude",0,32767);
            g.westRainClimate=integer(node,"west_rain_climate",0,32767);
            g.eastRainDivisor=integer(node,"east_rain_divisor",1,32767);
            g.mountainRainLoss=integer(node,"mountain_rain_loss",0,32767);
            g.wetLatitude=integer(node,"wet_latitude",0,32767);
            g.wetRainReset=integer(node,"wet_rain_reset",-32767,0);
            g.riverAttempts=integer(node,"river_attempts",0,INT32_MAX);
            g.riverMinimumLength=integer(node,"river_minimum_length",1,INT32_MAX);
            g.riverBase=integer(node,"river_base",0,32767);
            g.riverSettingMultiplier=integer(node,"river_setting_multiplier",0,32767);
            for (const auto* id:{"hills","mountains","forest","plains","tundra","desert","swamp","jungle","river"})
                if (next.terrain(id)<0) throw std::runtime_error(std::string("World generation requires terrain: ")+id);
            if (!node["latitude_terrain"].isArray() || node["latitude_terrain"].size()!=8)
                throw std::runtime_error("Invalid latitude terrain bands");
            for (size_t i=0;i<8;++i) {
                const auto& id=node["latitude_terrain"].at(i);
                g.latitudeTerrain[i]=next.terrain(id.asString());
                if (id.type!=J::Type::String || g.latitudeTerrain[i]<0) throw std::runtime_error("Invalid latitude terrain");
            }
            if (!node["erosion"].isObject()) throw std::runtime_error("Missing erosion transitions");
            for (const auto& pair:node["erosion"].object) {
                const int from=next.terrain(pair.first),to=next.terrain(pair.second.asString());
                if (from<0 || to<0 || pair.second.type!=J::Type::String || from==next.terrain("mountains"))
                    throw std::runtime_error("Invalid erosion terrain");
                g.erosion.emplace(from,to);
            }
            auto& start=g.start;const auto& finalization=node["finalization"];
            if (finalization.contains("ranked_land_regions"))
                start.rankedLandRegions=integer(finalization,"ranked_land_regions",0,32767);
            start.polarPatches=integer(finalization,"polar_patches",0,INT32_MAX);
            start.scoreBorder=integer(finalization,"score_border",0,INT32_MAX);
            start.marginX=integer(finalization,"margin_x",0,INT32_MAX);
            start.marginY=integer(finalization,"margin_y",0,INT32_MAX);
            start.minimumQuality=integer(finalization,"minimum_quality",0,32767);
            start.qualityRelaxation=integer(finalization,"quality_relaxation",1,INT32_MAX);
            start.minimumSites=integer(finalization,"minimum_sites",0,INT32_MAX);
            start.sitesRelaxation=integer(finalization,"sites_relaxation",1,INT32_MAX);
            start.searchAttempts=integer(finalization,"search_attempts",1,INT32_MAX);
            start.shieldBonus=integer(finalization,"shield_bonus",0,32767);
            start.centerPenalty=integer(finalization,"center_penalty",0,32767);
            start.scoreOffset=integer(finalization,"score_offset",0,32767);
            start.scoreDivisor=integer(finalization,"score_divisor",1,32767);
            start.scoreMinimum=integer(finalization,"score_minimum",0,32767);
            start.scoreMaximum=integer(finalization,"score_maximum",start.scoreMinimum,32767);
            start.qualityDivisor=integer(finalization,"quality_divisor",1,32767);
            start.qualityBase=integer(finalization,"quality_base",0,32767);
            const auto& scores=finalization["terrain_scores"];
            if (!scores.isObject() || scores.size()!=next.terrains.size()) throw std::runtime_error("Missing site terrain scores");
            for (const auto& terrain:next.terrains) {
                std::array<int,2> pair{};
                arrayInts(scores,terrain.id.c_str(),pair.data(),2,32767);
                start.terrainScores.push_back(pair);
            }
            if (!finalization["eligible_terrain"].isArray() || finalization["eligible_terrain"].size()==0)
                throw std::runtime_error("Missing eligible site terrains");
            for (const auto& id:finalization["eligible_terrain"].array) {
                const int t=next.terrain(id.asString());
                if (id.type!=J::Type::String || t<0 || !next.terrains[size_t(t)].land ||
                    std::find(start.eligibleTerrain.begin(),start.eligibleTerrain.end(),t)!=start.eligibleTerrain.end())
                    throw std::runtime_error("Invalid eligible site terrain");
                start.eligibleTerrain.push_back(t);
            }
            if (!finalization["neighborhood"].isArray() || finalization["neighborhood"].size()==0 ||
                finalization["neighborhood"].size()>size_t(INT32_MAX))
                throw std::runtime_error("Missing site neighborhood");
            for (const auto& p:finalization["neighborhood"].array) {
                if (!p.isArray() || p.size()!=3) throw std::runtime_error("Invalid site neighbor");
                std::array<int,3> point{};
                for (size_t i=0;i<3;++i) {
                    const auto& v=p.at(i);
                    if (v.type!=J::Type::Number || v.number!=std::floor(v.number) ||
                        v.number<(i==2 ? 0 : -32767) || v.number>32767)
                        throw std::runtime_error("Invalid site neighbor");
                    point[i]=v.asInt();
                }
                start.neighborhood.push_back(point);
            }
            if (!generator["sizes"].isArray() || generator["sizes"].array.empty()) throw std::runtime_error("Missing world sizes");
            std::unordered_set<std::string> sizes;
            for (const auto& size:generator["sizes"].array) {
                WorldSize item{string(size,"id"),string(size,"name"),integer(size,"width",8,INT32_MAX),integer(size,"height",8,INT32_MAX)};
                if (!sizes.insert(item.id).second) throw std::runtime_error("Duplicate world size");
                next.worldSizes.push_back(std::move(item));
            }
        }
        if (!generator["continents"].isArray() || generator["continents"].array.empty())
            throw std::runtime_error("Missing continent definitions");
        for (const auto& continent : generator["continents"].array) {
            integer(continent, "x", 0, next.width - 1); integer(continent, "y", 0, next.height - 1);
            integer(continent, "radius_x", 1, next.width); integer(continent, "radius_y", 1, next.height);
        }
        if (!generator["land_weights"].isObject() || generator["land_weights"].object.empty()) throw std::runtime_error("Missing land weights");
        for (const auto& field : generator["land_weights"].object) {
            const int index = next.terrain(field.first);
            if (index < 0 || !next.terrains[index].land || field.second.type != J::Type::Number ||
                std::floor(field.second.number) != field.second.number || field.second.number < 1 || field.second.number > 1000)
                throw std::runtime_error("Invalid land weight: " + field.first);
        }
        const auto& capture=root["capture"];
        if (!capture.isObject()) throw std::runtime_error("Missing capture rules");
        next.capture.populationLoss=counter(capture,"population_loss");
        next.capture.goldMultiplyThreshold=counter(capture,"gold_multiply_threshold",1);
        const auto& groups=capture["building_survival_groups"];
        if (!groups.isArray() || groups.array.empty() || groups.size()>INT32_MAX) throw std::runtime_error("Invalid capture building groups");
        for (const auto& group:groups.array) {
            if (!group.isArray()) throw std::runtime_error("Invalid capture building group");
            std::vector<std::string> ids;
            for (const auto& id:group.array) {
                const int b=next.building(id.asString());
                if (id.type!=J::Type::String || b<0 || next.buildings[size_t(b)].category!="building" ||
                    std::find(ids.begin(),ids.end(),id.str)!=ids.end()) throw std::runtime_error("Invalid capture building");
                ids.push_back(id.str);
            }
            next.capture.buildingSurvivalGroups.push_back(std::move(ids));
        }
        if (root.contains("rival_opening")) {
            const auto& opening=root["rival_opening"];auto& config=next.rivalOpening;
            config.enabled=boolean(opening,"enabled");
            config.minimumQuality=integer(opening,"minimum_quality",1,32767);
            config.distanceThreshold=integer(opening,"distance_threshold",0,32767);
            config.nearbyQuality=integer(opening,"nearby_quality",1,32767);
            if (opening.contains("earth_first_turn_quality"))
                config.earthFirstTurnQuality=integer(opening,"earth_first_turn_quality",0,32767);
            auto offsets=[&](const char* name,int bound,bool central) {
                std::vector<std::pair<int,int>> result;
                if (!opening[name].isArray() || !opening[name].size()) throw std::runtime_error("Invalid settlement offsets");
                for (const auto& pair:opening[name].array) {
                    if (!pair.isArray() || pair.size()!=2) throw std::runtime_error("Invalid settlement offset");
                    int xy[2]{};
                    for (size_t i=0;i<2;++i) {
                        const auto& n=pair.at(i);
                        if (n.type!=J::Type::Number || !std::isfinite(n.number) || std::floor(n.number)!=n.number ||
                            n.number < -bound || n.number > bound) throw std::runtime_error("Invalid settlement coordinate");
                        xy[i]=n.asInt();
                    }
                    const auto d=std::make_pair(xy[0],xy[1]);
                    if ((!central && d.first==0 && d.second==0) || std::find(result.begin(),result.end(),d)!=result.end())
                        throw std::runtime_error("Duplicate or central settlement offset");
                    result.push_back(d);
                }
                return result;
            };
            config.directions=offsets("directions",1,false);
            config.excludedOffsets=offsets("excluded_offsets",64,true);
            config.nearbyOffsets=offsets("nearby_offsets",64,false);
            for (const auto& d:config.nearbyOffsets)
                if (std::find(config.excludedOffsets.begin(),config.excludedOffsets.end(),d)!=config.excludedOffsets.end())
                    throw std::runtime_error("Overlapping settlement influence offsets");
        }
        if (root.contains("rival_selection")) {
            const auto& node=root["rival_selection"];auto& p=next.rivalSelection;
            if (!node.isObject()) throw std::runtime_error("Invalid rival selection rules");
            p.enabled=boolean(node,"enabled");p.emergencyUnit=string(node,"emergency_unit");
            if (next.unit(p.emergencyUnit)<0) throw std::runtime_error("Unknown emergency unit");
            if (!node["early_governments"].isArray()) throw std::runtime_error("Invalid early governments");
            for (const auto& id:node["early_governments"].array) {
                if (id.type!=J::Type::String) throw std::runtime_error("Invalid early government");
                p.earlyGovernments.push_back(id.str);
            }
            if (p.earlyGovernments.empty()) throw std::runtime_error("Missing early governments");
            for (const auto& id:p.earlyGovernments) if (next.government(id)<0) throw std::runtime_error("Unknown early government");
            const auto& weights=node["weights"];
            const std::vector<std::pair<const char*,int*>> fields={
                {"strategy",&p.strategy},{"ceiling",&p.ceiling},{"unit_weight",&p.unitWeight},
                {"cost_unit",&p.costUnit},{"cost_bias",&p.costBias},{"movement_unit",&p.movementUnit},
                {"movement_bias",&p.movementBias},{"queued_weight",&p.queuedWeight},
                {"defender_population",&p.defenderPopulation},{"settler_weight",&p.settlerWeight},
                {"granary_settler_weight",&p.granarySettlerWeight},{"personality_base",&p.personalityBase},
                {"economic_weight",&p.economicWeight},{"other_weight",&p.otherWeight},
                {"barracks_divisor",&p.barracksDivisor},{"army_threshold",&p.armyThreshold},
                {"army_multiplier",&p.armyMultiplier},{"peaceful_multiplier",&p.peacefulMultiplier},
                {"walls_capital_bonus",&p.wallsCapitalBonus},{"aqueduct_threshold",&p.aqueductThreshold},
                {"granary_shield_threshold",&p.granaryShieldThreshold},{"granary_high_score",&p.granaryHighScore},
                {"granary_low_score",&p.granaryLowScore},{"last_citizen_difficulty",&p.lastCitizenDifficulty}};
            if (!weights.isObject() || weights.size()!=fields.size()) throw std::runtime_error("Invalid selection weights");
            for (const auto& f:fields) *f.second=integer(weights,f.first,
                std::string(f.first)=="army_threshold" ? -1 : std::string(f.first)=="strategy" ? 0 : 1,10000);
            if (p.strategy>5 || p.personalityBase<2 || p.settlerWeight<2 || p.granarySettlerWeight<2)
                throw std::runtime_error("Invalid selection personality or strategy weights");
            if (!node["roles"].isObject() || !node["personalities"].isObject() || !node["buildings"].isObject())
                throw std::runtime_error("Missing selection catalogs");
            for (const auto& pair:node["roles"].object) {
                if (next.unit(pair.first)<0 || p.roles.count(pair.first)) throw std::runtime_error("Unknown or duplicate selection unit");
                p.roles.emplace(pair.first,integer(node["roles"],pair.first.c_str(),0,6));
            }
            for (const auto& pair:node["personalities"].object) {
                if (next.civilization(pair.first)<0 || p.personalities.count(pair.first)) throw std::runtime_error("Unknown or duplicate selection personality");
                p.personalities.emplace(pair.first,integer(node["personalities"],pair.first.c_str(),-1,1));
            }
            if (p.roles.size()!=next.units.size() || p.personalities.size()!=next.civilizations.size())
                throw std::runtime_error("Incomplete selection catalogs");
            for (const auto& pair:node["buildings"].object) {
                if (next.building(pair.first)<0 || p.buildings.count(pair.first)) throw std::runtime_error("Unknown or duplicate selection building");
                const auto& item=pair.second;BuildingPreference b;b.formula=string(item,"formula");
                const std::unordered_set<std::string> formulas={"constant","shields","trade","corruption","population","granary","aqueduct"};
                if (!formulas.count(b.formula)) throw std::runtime_error("Unknown building preference formula");
                b.base=integer(item,"base",-10000,10000);b.divisor=integer(item,"divisor",1,10000);
                b.multiplier=integer(item,"multiplier",0,10000);b.strategic=integer(item,"strategic",0,1);
                b.disorder=integer(item,"disorder",-10000,10000);
                if (item.size()!=6) throw std::runtime_error("Unknown building preference field");
                p.buildings.emplace(pair.first,b);
            }
            if (node.size()!=7) throw std::runtime_error("Unknown rival selection field");
        }
        if (root.contains("rival_strategy")) {
            const auto& node=root["rival_strategy"];auto& p=next.rivalStrategy;
            if (!node.isObject() || node.size()!=4) throw std::runtime_error("Invalid rival strategy rules");
            p.enabled=boolean(node,"enabled");p.technology=string(node,"technology");
            if (next.technology(p.technology)<0) throw std::runtime_error("Unknown strategy technology");
            const auto& weights=node["weights"];
            const std::vector<std::pair<const char*,int*>> fields={
                {"defense_ratio",&p.defenseRatio},{"human_threat_ratio",&p.humanThreatRatio},
                {"force_area_weight",&p.forceAreaWeight},{"city_site_weight",&p.citySiteWeight},
                {"site_reserve",&p.siteReserve},{"naval_minimum_defense",&p.navalMinimumDefense},
                {"warship_weight",&p.warshipWeight},{"strategic_warship_weight",&p.strategicWarshipWeight},
                {"transport_weight",&p.transportWeight},{"transport_divisor",&p.transportDivisor}};
            if (!weights.isObject() || weights.size()!=fields.size()) throw std::runtime_error("Invalid strategy weights");
            for (const auto& f:fields) *f.second=integer(weights,f.first,1,10000);
            const auto& excluded=node["excluded_units"];
            if (!excluded.isArray()) throw std::runtime_error("Invalid strategy exclusions");
            for (const auto& id:excluded.array) {
                if (id.type!=J::Type::String || next.unit(id.str)<0 ||
                    std::find(p.excludedUnits.begin(),p.excludedUnits.end(),id.str)!=p.excludedUnits.end())
                    throw std::runtime_error("Unknown or duplicate strategy exclusion");
                p.excludedUnits.push_back(id.str);
            }
        }
        if (root.contains("rival_extended_selection")) {
            const auto& node=root["rival_extended_selection"];auto& p=next.extendedSelection;
            if (!node.isObject() || node.size()!=4) throw std::runtime_error("Invalid extended production rules");
            p.enabled=boolean(node,"enabled");const auto& units=node["units"];
            if (!units.isObject() || units.size()!=4) throw std::runtime_error("Invalid extended production units");
            p.fighter=string(units,"fighter");p.bomber=string(units,"bomber");
            p.diplomat=string(units,"diplomat");p.caravan=string(units,"caravan");
            std::set<std::string> ids{p.fighter,p.bomber,p.diplomat,p.caravan};
            if (ids.size()!=4) throw std::runtime_error("Duplicate extended production unit");
            for (const auto& id:ids) if (next.unit(id)<0) throw std::runtime_error("Unknown extended production unit");
            for (const auto& id:{p.fighter,p.bomber}) if (next.units[size_t(next.unit(id))].domain!=Domain::Air ||
                next.units[size_t(next.unit(id))].ability!="none") throw std::runtime_error("Invalid aircraft choice");
            if (next.units[size_t(next.unit(p.diplomat))].ability!="diplomat" ||
                next.units[size_t(next.unit(p.caravan))].ability!="caravan") throw std::runtime_error("Invalid civilian choice");
            const auto& weights=node["weights"];
            const std::vector<std::pair<const char*,int*>> fields={
                {"minimum_defense",&p.minimumDefense},{"air_weight",&p.airWeight},{"fighter_ratio",&p.fighterRatio},
                {"default_score",&p.defaultScore},{"trade_divisor",&p.tradeDivisor},{"route_limit",&p.routeLimit},
                {"route_penalty",&p.routePenalty},{"caravan_base",&p.caravanBase},{"caravan_minimum",&p.caravanMinimum},
                {"diplomat_offset",&p.diplomatOffset},{"diplomat_minimum",&p.diplomatMinimum},{"diplomat_maximum",&p.diplomatMaximum},
                {"diplomat_minimum_cities",&p.diplomatMinimumCities}};
            if (!weights.isObject() || weights.size()!=fields.size()) throw std::runtime_error("Invalid extended production weights");
            for (const auto& f:fields) *f.second=integer(weights,f.first,1,10000);
            if (p.diplomatMinimum>p.diplomatMaximum) throw std::runtime_error("Invalid diplomat score range");
            const auto& groups=node["knowledge_groups"];std::set<std::string> seen;
            if (!groups.isArray() || !groups.size() || groups.size()>size_t(INT32_MAX)) throw std::runtime_error("Invalid knowledge groups");
            for (const auto& group:groups.array) {
                if (!group.isArray() || !group.size()) throw std::runtime_error("Empty knowledge group");
                std::vector<std::string> values;
                for (const auto& id:group.array) {
                    if (id.type!=J::Type::String || next.technology(id.str)<0 || !seen.insert(id.str).second)
                        throw std::runtime_error("Unknown or duplicate grouped technology");
                    values.push_back(id.str);
                }
                p.knowledgeGroups.push_back(std::move(values));
            }
            if (seen.size()!=next.technologies.size()) throw std::runtime_error("Incomplete knowledge groups");
        }
        if (root.contains("rival_finances")) {
            const auto& node=root["rival_finances"];
            if (!node.isObject() || node.size()!=(node.contains("building_maintenance") ? 2u : 1u)) throw std::runtime_error("Invalid rival finance rules");
            next.rivalFinances=boolean(node,"enabled");
            if (node.contains("building_maintenance")) next.rivalBuildingMaintenance=boolean(node,"building_maintenance");
        }
        if (root.contains("production_purchase")) {
            const auto& node=root["production_purchase"];
            if (!node.isObject() || node.size()!=8) throw std::runtime_error("Invalid production purchase rules");
            auto& p=next.purchase;
            p.enabled=boolean(node,"enabled");p.blockUnitsInDisorder=boolean(node,"block_units_in_disorder");
            for (const auto& f:std::vector<std::pair<const char*,int*>>{
                {"unit_linear",&p.unitLinear},{"unit_divisor",&p.unitDivisor},{"building_multiplier",&p.building},
                {"wonder_multiplier",&p.wonder},{"spaceship_multiplier",&p.spaceship},{"empty_multiplier",&p.empty}})
                *f.second=integer(node,f.first,1,10000);
        }
        if (root.contains("finance_policy")) {
            const auto& node=root["finance_policy"];const auto& initial=node["initial"];const auto& rival=node["rival_rates"];
            if (!node.isObject() || node.size()!=(node.contains("legacy_science_bias") ? 4u : 3u) ||
                !initial.isObject() || initial.size()!=6 || !rival.isObject() || rival.size()!=9)
                throw std::runtime_error("Invalid finance policy");
            auto& p=next.financePolicy;
            p.initialEnabled=boolean(initial,"enabled");p.rivalRatesEnabled=boolean(rival,"enabled");
            const auto& money=initial["human_money_by_difficulty"];
            if (!money.isArray() || money.size()!=5) throw std::runtime_error("Invalid starting money by difficulty");
            for (size_t i=0;i<5;++i) if (!scrp::Json::readUInt64(money.at(i),p.humanMoney[i])) throw std::runtime_error("Invalid starting money");
            p.rivalMoney=counter(initial,"rival_money");
            arrayInts(initial,"human_rates",p.humanRates.data(),3,10);
            if (p.humanRates[0]+p.humanRates[1]+p.humanRates[2]!=10) throw std::runtime_error("Invalid starting trade rates");
            p.initialLuxury=integer(initial,"rival_luxury",0,10);p.initialScience=integer(initial,"rival_science_base",0,10);
            p.luxuryMaximum=integer(rival,"luxury_maximum",0,10);p.calmLuxuryFloor=integer(rival,"calm_luxury_floor",0,p.luxuryMaximum);
            p.calmPeriod=integer(rival,"calm_period",1,10000);p.balancedCitySize=integer(rival,"balanced_city_size",0,INT32_MAX);
            p.scienceDivisor=integer(rival,"science_divisor",1,10000);p.treasuryReserve=counter(rival,"treasury_reserve");
            p.wealthScienceBonus=integer(rival,"wealth_science_bonus",0,10);
            p.stopTechnology=string(rival,"stop_technology");
            if (next.technology(p.stopTechnology)<0) throw std::runtime_error("Unknown finance stop technology");
            const auto& biases=node["science_bias"];
            if (!biases.isObject()) throw std::runtime_error("Missing finance science biases");
            for (const auto& entry:biases.object) {
                const int bias=integer(biases,entry.first.c_str(),-10,10);
                if (next.civilization(entry.first)<0 || !p.scienceBias.emplace(entry.first,bias).second ||
                    p.initialScience+bias<0 || p.initialScience+bias>10-p.initialLuxury)
                    throw std::runtime_error("Invalid starting science bias");
            }
            if (p.scienceBias.size()!=next.civilizations.size()) throw std::runtime_error("Incomplete finance science biases");
            if (node.contains("legacy_science_bias")) {
                const auto& legacy=node["legacy_science_bias"];std::set<std::string> seen;
                if (!legacy.isObject()) throw std::runtime_error("Invalid legacy finance biases");
                for (const auto& entry:legacy.object) {
                    if (next.civilization(entry.first)<0 || !seen.insert(entry.first).second)
                        throw std::runtime_error("Invalid legacy finance civilization");
                    integer(legacy,entry.first.c_str(),INT32_MIN,INT32_MAX);
                }
                if (seen.size()!=next.civilizations.size()) throw std::runtime_error("Incomplete legacy finance biases");
            }
        }
        if (root.contains("rival_research")) {
            const auto& node=root["rival_research"];auto& p=next.rivalResearch;
            if (!node.isObject() || node.size()!=8) throw std::runtime_error("Invalid rival research policy");
            p.enabled=boolean(node,"enabled");
            if (!node["cost_factors"].isArray() || node["cost_factors"].size()!=5)
                throw std::runtime_error("Invalid rival research factors");
            for (size_t i=0;i<5;++i) {
                const auto& value=node["cost_factors"].at(i);
                if (value.type!=J::Type::Number || !std::isfinite(value.number) ||
                    value.number!=std::floor(value.number) || value.number<1 || value.number>INT32_MAX)
                    throw std::runtime_error("Invalid rival research factor");
                p.costFactors[i]=value.asInt();
            }
            p.randomMultiplier=integer(node,"random_multiplier",1,INT32_MAX);
            p.suppressionDifficulty=integer(node,"suppression_difficulty",-1,4);
            p.suppressionRange=integer(node,"suppression_range",1,INT32_MAX);
            p.excluded=techList(node["excluded_technologies"]);checkTechs(p.excluded);
            if (!node["personalities"].isObject() || !node["advance_weights"].isObject())
                throw std::runtime_error("Missing rival research weights");
            for (const auto& entry:node["personalities"].object)
                if (next.civilization(entry.first)<0 || !p.personalities.emplace(entry.first,
                    integer(node["personalities"],entry.first.c_str(),INT32_MIN,INT32_MAX)).second)
                    throw std::runtime_error("Invalid rival research personality");
            for (const auto& entry:node["advance_weights"].object) {
                if (next.technology(entry.first)<0 || !entry.second.isArray() || entry.second.size()!=2)
                    throw std::runtime_error("Invalid rival research weight");
                std::array<int,2> weights{};
                for (size_t i=0;i<2;++i) {
                    const auto& value=entry.second.at(i);
                    if (value.type!=J::Type::Number || !std::isfinite(value.number) ||
                        value.number!=std::floor(value.number) || value.number<INT32_MIN || value.number>INT32_MAX)
                        throw std::runtime_error("Invalid rival research weight");
                    weights[i]=value.asInt();
                }
                // Unknown scenario identities use the neutral personality too.
                auto check=[&](int personality) {
                    const int64_t value=int64_t(weights[0])+int64_t(weights[1])*personality;
                    if (value<0 || value>INT32_MAX/p.randomMultiplier) throw std::runtime_error("Rival research random range overflow");
                };
                check(0);for (const auto& personality:p.personalities) check(personality.second);
                if (!p.advanceWeights.emplace(entry.first,weights).second) throw std::runtime_error("Duplicate rival research weight");
            }
            if (p.personalities.size()!=next.civilizations.size() || p.advanceWeights.size()!=next.technologies.size())
                throw std::runtime_error("Incomplete rival research weights");
        }
        if (root.contains("building_sale")) {
            const auto& node=root["building_sale"];auto& sale=next.buildingSale;
            if (!node.isObject() || node.size()!=4) throw std::runtime_error("Invalid building sale rules");
            sale.enabled=boolean(node,"enabled");sale.oncePerTurn=boolean(node,"once_per_city_per_turn");
            sale.refundPercent=integer(node,"refund_percent",0,10000);
            if (!node["categories"].isArray()) throw std::runtime_error("Invalid building sale categories");
            for (const auto& item:node["categories"].array)
                if (item.type!=J::Type::String || (item.str!="building" && item.str!="wonder" && item.str!="spaceship") ||
                    !sale.categories.insert(item.str).second) throw std::runtime_error("Invalid building sale category");
        }
        if(next.rivalOccupation.enabled && (next.rivalResearch.advanceWeights.size()!=next.technologies.size() ||
            next.rivalResearch.personalities.size()!=next.civilizations.size())) throw std::runtime_error("Occupation requires advance valuation data");
        if (root.contains("campaign_difficulty")) {
            const auto& data=root["campaign_difficulty"];auto& p=next.campaignDifficulty;
            p.citySlots=integer(data,"wonder_city_slots",1,INT32_MAX);
            p.populationDivisor=integer(data,"wonder_population_divisor",1,INT32_MAX);
            p.treasuryDivisor=integer(data,"treasury_divisor",1,INT32_MAX);
            p.palaceFactor=integer(data,"palace_factor",5,100);
            p.peaceRadius=integer(data,"peace_radius",0,INT32_MAX);
            p.frontierQuality=integer(data,"frontier_quality",1,255);
            p.historianStart=integer(data,"historian_start",1,INT32_MAX);
            p.historianStartRange=integer(data,"historian_start_range",1,INT32_MAX);
            p.historianInterval=integer(data,"historian_interval",1,INT32_MAX);
            p.historianIntervalRange=integer(data,"historian_interval_range",1,INT32_MAX);
            p.frontierDistanceScore=integer(data,"frontier_distance_score",1,INT32_MAX);
            p.discoveryMessageChance=integer(data,"discovery_message_chance",1,INT32_MAX);
            p.discoveryMessageAdvance=data["discovery_message_advance"].asString();
            if (next.technology(p.discoveryMessageAdvance)<0) throw std::runtime_error("Unknown discovery message advance");
            p.governmentPeriod=integer(data,"government_period",1,1024);
            p.communistCityThreshold=integer(data,"communist_city_threshold",0,INT32_MAX);
            p.shortfallWeight=integer(data,"shield_shortfall_weight",0,100);
            p.marketplace=data["marketplace"].asString();
            if (next.building(p.marketplace)<0 || !data["government_choices"].isArray() || data["government_choices"].size()!=4 ||
                !data["abroad_penalties"].isArray() || data["abroad_penalties"].size()!=2) throw std::runtime_error("Invalid campaign government policy");
            for (size_t i=0;i<p.governments.size();++i) {
                p.governments[i]=data["government_choices"].at(i).asString();
                if (next.government(p.governments[i])<0) throw std::runtime_error("Unknown campaign government");
            }
            for (size_t i=0;i<2;++i) {
                const auto& n=data["abroad_penalties"].at(i);p.abroadPenalties[i]=n.asInt(-1);
                if (p.abroadPenalties[i]<0 || p.abroadPenalties[i]>100 || n.asNumber(-1)!=p.abroadPenalties[i])
                    throw std::runtime_error("Invalid campaign unit penalty");
            }
            p.specialAdvance=data["special_advance"].asString();
            p.specialWonder=next.building(data["special_wonder"].asString());
            p.excludedForceUnit=next.unit(data["excluded_force_unit"].asString());
            const auto& pairs=data["wonder_draws"];
            if (p.specialWonder<0 || p.excludedForceUnit<0 || next.technology(p.specialAdvance)<0 ||
                !pairs.isArray() || !pairs.size() || pairs.size()>INT32_MAX) throw std::runtime_error("Invalid campaign difficulty policy");
            std::set<int> distinct;
            for (const auto& pair:pairs.array) {
                const int ordinary=next.building(pair.at(0).asString()),wonder=next.building(pair.at(1).asString());
                if (!pair.isArray() || pair.size()!=2 || ordinary<0 || wonder<0 || !distinct.insert(wonder).second ||
                    next.buildings[size_t(ordinary)].category!="building" || next.buildings[size_t(wonder)].category!="wonder")
                    throw std::runtime_error("Invalid campaign wonder pair");
                p.wonderDraws.emplace_back(ordinary,wonder);
            }
            if (!distinct.count(p.specialWonder)) throw std::runtime_error("Missing special campaign wonder");
        }
        *this = std::move(next); error.clear(); return true;
    } catch (const std::exception& e) { error = std::string("rules.json: ") + e.what(); return false; }
}
bool Rules::load(std::string& error) {
    scrp::JsonValue root;
    return scrp::loadConfig("data/rules.json", root, &error) && parse(root, error);
}
} // namespace firstdawn
