#include "Rules.h"
#include "scrp/Config.h"
#include "scrp/Utf8.h"
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include <limits>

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
const char* workName(Work work) {
    static const char* names[]={"none","road","irrigation","mine","pollution"};
    return names[size_t(work)];
}
Work workKind(const std::string& name) {
    for (const auto work:{Work::Road,Work::Irrigation,Work::Mine,Work::Pollution}) if (name==workName(work)) return work;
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
bool Rules::parse(const scrp::JsonValue& root, std::string& error) {
    try {
        Rules next; next.source = root;
        if (!root.isObject() || integer(root, "schema_version", 1, 1) != 1) throw std::runtime_error("Unsupported rules schema");
        next.id = string(root, "id");
        const auto& world = root["world"];
        next.width = integer(world, "width", 8, std::numeric_limits<int>::max());
        next.height = integer(world, "height", 8, std::numeric_limits<int>::max());
        next.startX = integer(world, "start_x", 0, next.width - 1); next.startY = integer(world, "start_y", 1, next.height - 2);
        next.wrapX = boolean(world, "wrap_x");
        next.allowFirstStep = boolean(root["movement"], "allow_first_step");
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
            arrayInts(node, "color", t.color, 3, 255);
            for (int i = 0; i < 3; ++i) {
                const char* fields[] = {"food","shields","trade"};
                t.yield[i] = counter(node["yield"], fields[i]);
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
        next.improvements.pollutionCleanup.turns=counter(improvements,"pollution_cleanup_turns",1);
        next.improvements.pollutionYieldDivisor=counter(improvements,"pollution_yield_divisor",1);
        next.improvements.roadMovement=integer(improvements,"road_movement_thirds",1,std::numeric_limits<int>::max());
        next.improvements.cityRoad=boolean(improvements,"city_road");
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
        terrainList(improvements["city_irrigation"],next.improvements.cityIrrigation);
        terrainList(water["terrains"],next.improvements.waterTerrains);
        terrainList(water["self_terrains"],next.improvements.selfWaterTerrains);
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
            u.populationCost = counter(node, "population_cost");
            u.foodSupport = counter(node, "food_support");
            u.workPerTurn = counter(node,"work_per_turn");
            next.units.push_back(u);
        }
        for (const auto* name : {"ocean", "grassland", "arctic"})
            if (next.terrain(name) < 0) throw std::runtime_error(std::string("Generator requires terrain: ") + name);
        if (next.terrains[next.terrain("ocean")].land || !next.terrains[next.terrain("grassland")].land)
            throw std::runtime_error("Invalid ocean/grassland movement domain");
        if (next.unit(root["start_unit"].asString()) < 0) throw std::runtime_error("Unknown starting unit");
        const auto& economy = root["cities"]["economy"];
        next.economy.populationPerStep=counter(economy,"population_per_step",1);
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
        if (next.unit(next.economy.defaultProduction) < 0) throw std::runtime_error("Unknown default city production");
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
        const auto& generator = root["generator"];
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
        *this = std::move(next); error.clear(); return true;
    } catch (const std::exception& e) { error = std::string("rules.json: ") + e.what(); return false; }
}
bool Rules::load(std::string& error) {
    scrp::JsonValue root;
    return scrp::loadConfig("data/rules.json", root, &error) && parse(root, error);
}
} // namespace firstdawn
