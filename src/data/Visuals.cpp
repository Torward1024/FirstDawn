#include "Visuals.h"
#include "scrp/Config.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <set>
#include <unordered_set>

namespace firstdawn {
namespace {
using J = scrp::JsonValue;
int number(const J& n, int max = std::numeric_limits<int>::max(), int min = 0) {
    if (n.type != J::Type::Number || !std::isfinite(n.number) || std::floor(n.number) != n.number || n.number < min || n.number > max)
        throw std::runtime_error("Invalid visual integer");
    return n.asInt();
}
std::string string(const J& n) {
    if (n.type != J::Type::String || n.str.empty()) throw std::runtime_error("Missing visual identifier");
    return n.str;
}
Rect rect(const J& n) {
    if (n.isNull()) return {0, 0, 0, 0};
    if (!n.isArray() || n.size() != 4) throw std::runtime_error("Invalid visual rectangle");
    Rect r{number(n.at(0)), number(n.at(1)), number(n.at(2)), number(n.at(3))};
    if (!r.w || !r.h) throw std::runtime_error("Empty visual rectangle");
    return r;
}
bool includes(const std::vector<std::string>& v, const std::string& id) { return std::find(v.begin(), v.end(), id) != v.end(); }
std::vector<std::string> ids(const J& node, const Rules& rules) {
    if (!node.isArray()) throw std::runtime_error("Invalid terrain connection list");
    std::vector<std::string> out;
    for (const auto& n : node.array) { const auto id = string(n); if (rules.terrain(id) < 0) throw std::runtime_error("Unknown visual terrain: " + id); out.push_back(id); }
    return out;
}
}
bool Visuals::parse(const J& root, const Rules& rules, std::string& error) {
    try {
        Visuals next;
        if (root.contains("city_panorama")) {
            const auto& node=root["city_panorama"];auto& view=next.panorama;
            for (const char* key:{"hill","dialog","settlers","houses","ancient","modern","wonders","horizon","citizens","riot","early_riot","love","modern_love"})
                view.atlases.emplace(key,string(node["atlases"][key]));
            for (const auto* key:{"early_invaders","gunpowder_invaders","motor_invaders"})
                if (node["atlases"].contains(key)) view.atlases.emplace(key,string(node["atlases"][key]));
            auto advance=[&](const char* key) {
                auto id=string(node[key]);if (rules.technology(id)<0) throw std::runtime_error("Unknown city panorama technology");return id;
            };
            view.roadTechnology=advance("road_technology");view.buildingTechnology=advance("building_technology");
            view.peopleTechnology=advance("people_technology");view.riotTechnology=advance("riot_technology");
            if (node.contains("gunpowder_technology")) view.gunpowderTechnology=advance("gunpowder_technology");
            if (node.contains("motor_technology")) view.motorTechnology=advance("motor_technology");
            if (!node["buildings"].isArray() || node["buildings"].size()!=21 || !node["wonders"].isArray() || node["wonders"].size()!=21)
                throw std::runtime_error("Invalid city panorama catalog");
            for (const auto& b:node["buildings"].array) view.buildings.push_back(string(b));
            for (const auto& w:node["wonders"].array) {view.wonders.push_back(string(w["id"]));view.wonderSources.push_back(rect(w["source"]));}
        }
        if(root.contains("meeting")) {
            const auto& node=root["meeting"];auto& m=next.meeting;
            if(!node.isObject() || node["enabled"].type!=J::Type::Bool) throw std::runtime_error("Invalid meeting visuals");
            m.enabled=node["enabled"].boolean;m.backgroundAtlas=string(node["background_atlas"]);m.leaderAtlas=string(node["leader_atlas"]);
            m.modernTechnology=string(node["modern_technology"]);if(rules.technology(m.modernTechnology)<0) throw std::runtime_error("Unknown meeting technology");
            m.portrait=rect(node["portrait"]);
            if (node.contains("selection_atlas")) m.selectionAtlas=string(node["selection_atlas"]);
            if (node.contains("council_atlas")) {
                m.councilAtlas=string(node["council_atlas"]);
                auto point=[](const J& value) {
                    if (!value.isArray() || value.size()!=2) throw std::runtime_error("Invalid leader scene coordinates");
                    return std::array<int,2>{number(value.at(0),319,-79),number(value.at(1),199,-99)};
                };
                for (const auto& entry:node["faces"].object) m.faces.emplace(entry.first,point(entry.second));
                for (const auto& entry:node["courts"].object) {
                    const auto& offsets=entry.second["offsets"];
                    if (!offsets.isArray() || offsets.size()!=4) throw std::runtime_error("Expected four council figures");
                    MeetingVisual::Court court;court.file=string(entry.second["file"]);
                    for (size_t i=0;i<4;++i) court.offsets[i]=point(offsets.at(i));
                    m.courts.emplace(entry.first,std::move(court));
                }
            }
            if(!node["portraits"].isObject() || !node["backgrounds"].isObject()) throw std::runtime_error("Invalid meeting bindings");
            for(const auto& entry:node["portraits"].object)
                if(rules.civilization(entry.first)<0 || !m.portraits.emplace(entry.first,string(entry.second)).second) throw std::runtime_error("Invalid leader portrait binding");
            for(const auto& entry:node["backgrounds"].object) {
                if(rules.government(entry.first)<0 || !entry.second.isArray() || entry.second.size()!=2 ||
                    !m.backgrounds.emplace(entry.first,std::array<std::string,2>{string(entry.second.at(0)),string(entry.second.at(1))}).second)
                    throw std::runtime_error("Invalid meeting background binding");
            }
            if (!m.councilAtlas.empty()) {
                for (const auto& p:m.portraits) if (!m.faces.count(p.second)) throw std::runtime_error("Missing leader face position");
                for (const auto& b:m.backgrounds) for (const auto& file:b.second)
                    if (!m.courts.count(file)) throw std::runtime_error("Missing council positions");
            }
        }
        if (!root.isObject() || number(root["schema_version"]) != 1) throw std::runtime_error("Unsupported visual schema");
        next.civilization = string(root["civilization"]);
        if (!root["civilization_colors"].isObject()) throw std::runtime_error("Missing civilization colors");
        if (root["civilization_colors"].contains("barbarians")) {
            const auto& color=root["civilization_colors"]["barbarians"];
            if (!color.isArray() || color.size()!=2) throw std::runtime_error("Invalid barbarian palette pair");
            next.civilizationColors["barbarians"]={number(color.at(0),255),number(color.at(1),255)};
        }
        for (const auto& c:rules.civilizations) {
            const auto& color=root["civilization_colors"][c.id.c_str()];
            if (!color.isArray() || color.size()!=2) throw std::runtime_error("Missing civilization palette pair: "+c.id);
            next.civilizationColors[c.id]={number(color.at(0),255),number(color.at(1),255)};
        }
        const auto& tint = root["remembered_tint"];
        if (!tint.isArray() || tint.size() != 3) throw std::runtime_error("Invalid remembered tint");
        for (size_t i = 0; i < 3; ++i) next.unexploredTint[i] = number(tint.at(i), 255);
        std::unordered_set<std::string> atlasIds;
        if (!root["atlases"].isArray() || root["atlases"].array.empty()) throw std::runtime_error("Missing visual atlases");
        for (const auto& node : root["atlases"].array) {
            AtlasRule a; a.id = string(node["id"]); a.palette = string(node["palette"]); a.transparent = number(node["transparent_index"], 255, -1);
            if (!atlasIds.insert(a.id).second) throw std::runtime_error("Duplicate visual atlas");
            if (!node["remap"].isArray()) throw std::runtime_error("Invalid palette remap");
            std::unordered_set<int> sources;
            for (const auto& pair : node["remap"].array) {
                if (!pair.isArray() || pair.size() != 2) throw std::runtime_error("Invalid palette remap pair");
                const int from = number(pair.at(0), 255), to = number(pair.at(1), 255);
                if (!sources.insert(from).second) throw std::runtime_error("Duplicate palette remap source");
                a.remap.emplace_back(from, to);
            }
            next.atlases.push_back(a);
        }
        for (const auto& binding:next.panorama.atlases) if (!atlasIds.count(binding.second))
            throw std::runtime_error("Unknown city panorama atlas: "+binding.second);
        auto atlas = [&](const J& n) { const auto id = string(n); if (!atlasIds.count(id)) throw std::runtime_error("Unknown visual atlas: " + id); return id; };
        auto layer = [&](const J& n) {
            SpriteLayer l; l.atlas = atlas(n["atlas"]); l.source = rect(n["region"]);
            if (!l.source.w) throw std::runtime_error("Missing sprite region");
            l.destination = n.has("destination") ? rect(n["destination"]) : Rect{};
            if (l.destination.x > 16 - l.destination.w || l.destination.y > 16 - l.destination.h) throw std::runtime_error("Layer exceeds 16-pixel tile");
            return l;
        };
        if (root.contains("combat_frames")) {
            const auto& frames=root["combat_frames"];
            if (!frames.isArray() || frames.size()!=8) throw std::runtime_error("Expected eight combat frames");
            for (const auto& frame:frames.array) next.combatFrames.push_back(layer(frame));
        }
        if (root.contains("nuclear_frames")) {
            const auto& frames=root["nuclear_frames"];
            if (!frames.isArray() || frames.size()!=28) throw std::runtime_error("Expected 28 blast frames");
            for (const auto& frame:frames.array) next.nuclearFrames.push_back(layer(frame));
        }
        if (root.contains("normal_cursor")) next.normalCursor=layer(root["normal_cursor"]);
        if (root.contains("goto_cursor")) next.targetCursor=layer(root["goto_cursor"]);
        if (root.contains("dialog_pattern")) next.dialogPattern=layer(root["dialog_pattern"]);
        if (root.contains("city_screen")) {
            const auto& screen=root["city_screen"];
            next.cityPattern=layer(screen["pattern"]);
            if (screen.contains("rename_button")) next.cityRenameButton=screen["rename_button"].asBool();
            if (screen.contains("fog_edges")) {
                const auto& edges=screen["fog_edges"];
                if (!edges.isArray() || edges.size()!=4) throw std::runtime_error("Expected four city map fog edges");
                for (const auto& item:edges.array) next.fogEdges.push_back(layer(item));
            }
            if (screen.contains("colors")) {
                if (!screen["colors"].isObject()) throw std::runtime_error("Invalid city palette bindings");
                for (const auto& entry:screen["colors"].object) {
                    if (!next.cityColors.count(entry.first)) throw std::runtime_error("Unknown city palette role");
                    next.cityColors[entry.first]=number(entry.second,255);
                }
            }
            if (!screen["resources"].isObject() || !screen["buildings"].isObject()) throw std::runtime_error("Invalid city screen bindings");
            for (const auto& entry:screen["resources"].object) next.cityResources.emplace(entry.first,layer(entry.second));
            for (const auto& entry:screen["buildings"].object) {
                if (rules.building(entry.first)<0) throw std::runtime_error("Unknown city building icon: "+entry.first);
                next.buildingIcons.emplace(entry.first,layer(entry.second));
            }
        }
        for (const auto& t : rules.terrains) {
            const auto& node = root["terrains"][t.id.c_str()]; TerrainVisual v;
            if (!node.isObject() || !node["base"].isArray() || node["base"].array.empty()) throw std::runtime_error("Missing terrain visual: " + t.id);
            for (const auto& n : node["base"].array) v.base.push_back(layer(n));
            v.connects = ids(node["connects"], rules);
            if (!node["variants"].isArray() || (node["variants"].size() != 0 && node["variants"].size() != 16)) throw std::runtime_error("Terrain requires zero or sixteen variants");
            if (node["variants"].size()) v.atlas = atlas(node["atlas"]);
            for (const auto& n : node["variants"].array) v.variants.push_back(rect(n));
            if (node.contains("alternate_variants")) {
                const auto& variants=node["alternate_variants"];
                if (!variants.isArray() || variants.size()!=16) throw std::runtime_error("Expected sixteen alternate terrain variants");
                for (const auto& n:variants.array) v.alternateVariants.push_back(rect(n));
            }
            if (node.contains("resource")) v.resource=layer(node["resource"]);
            if (node.contains("shield_mark")) v.shieldMark=layer(node["shield_mark"]);
            next.terrains.emplace(t.id, std::move(v));
        }
        for (const auto& u : rules.units) next.units.emplace(u.id, layer(root["units"][u.id.c_str()]));
        const auto& population=root["population"];
        if (!population["workers"].isArray() || population["workers"].size()!=2) throw std::runtime_error("Population requires two worker figures");
        for (size_t i=0;i<2;++i) next.citizens[i]=layer(population["workers"].at(i));
        next.happyCitizens=next.unhappyCitizens=next.citizens;
        for (const auto& mood:{std::string("happy"),std::string("unhappy")}) if (population.contains(mood.c_str())) {
            if (!population[mood.c_str()].isArray() || population[mood.c_str()].size()!=2) throw std::runtime_error("Population mood requires two figures");
            auto& figures=mood=="happy" ? next.happyCitizens : next.unhappyCitizens;
            for (size_t i=0;i<2;++i) figures[i]=layer(population[mood.c_str()].at(i));
        }
        for (const auto role:{Specialist::Entertainer,Specialist::Taxman,Specialist::Scientist})
            next.specialists[size_t(role)]=layer(population["specialists"][specialistName(role)]);
        const auto& improvements=root["improvements"];
        if (!improvements["pollution"].isArray() || improvements["pollution"].array.empty()) throw std::runtime_error("Missing pollution marker layers");
        for (const auto& n:improvements["pollution"].array) {
            const auto r=rect(n["destination"]);
            if (!r.w || r.x>16-r.w || r.y>16-r.h) throw std::runtime_error("Pollution marker exceeds tile");
            next.improvements.pollution.push_back({r,number(n["palette_index"],255)});
        }
        if (!improvements["road"].isArray() || improvements["road"].size()!=8) throw std::runtime_error("Road requires eight directional layers");
        for (size_t i=0;i<8;++i) next.improvements.roads[i]=layer(improvements["road"].at(i));
        if (!improvements["railroad"].isArray() || improvements["railroad"].size()!=8) throw std::runtime_error("Railroad requires eight directional layers");
        for (size_t i=0;i<8;++i) next.improvements.railroads[i]=layer(improvements["railroad"].at(i));
        next.improvements.fortress=layer(improvements["fortress"]);
        if (improvements.contains("pollution_sprite")) next.improvements.pollutionSprite=layer(improvements["pollution_sprite"]);
        if (improvements.contains("hut")) next.improvements.hut=layer(improvements["hut"]);
        const auto& rail=improvements["isolated_railroad"];
        const auto railDot=rect(rail["destination"]);
        if (!railDot.w || railDot.x>16-railDot.w || railDot.y>16-railDot.h) throw std::runtime_error("Isolated railroad exceeds tile");
        next.improvements.isolatedRailroad={railDot,number(rail["palette_index"],255)};
        const auto& isolated=improvements["isolated_road"];
        const auto dot=rect(isolated["destination"]);
        if (!dot.w || dot.x>16-dot.w || dot.y>16-dot.h) throw std::runtime_error("Isolated road exceeds tile");
        next.improvements.isolatedRoad={dot,number(isolated["palette_index"],255)};
        next.improvements.irrigation=layer(improvements["irrigation"]);next.improvements.mine=layer(improvements["mine"]);
        const auto& activity = root["unit_activity"];
        for (const auto* name : {"sentry_tint", "fortify_color"}) {
            const auto& color = activity[name];
            if (!color.isArray() || color.size() != 3) throw std::runtime_error("Invalid unit activity color");
            auto& destination = std::string(name) == "sentry_tint" ? next.unitActivity.sentryTint : next.unitActivity.fortifyColor;
            for (size_t i=0;i<3;++i) destination[i] = number(color.at(i),255);
        }
        if (activity.contains("fortified")) next.unitActivity.fortified=layer(activity["fortified"]);
        if (activity.contains("sentry_indices")) {
            const auto& indices=activity["sentry_indices"];
            if (!indices.isArray() || indices.size()!=3) throw std::runtime_error("Invalid sentry palette indices");
            for (size_t i=0;i<3;++i) next.unitActivity.sentryIndices[i]=number(indices.at(i),255);
        }
        next.unitActivity.fortifyThickness = number(activity["fortify_thickness"],8);
        if (!next.unitActivity.fortifyThickness) throw std::runtime_error("Empty unit fortification border");
        next.city.icon = layer(root["city"]["icon"]); next.city.walls = layer(root["city"]["walls"]);
        const auto& frame = root["city"]["garrison_frame"];
        next.city.garrisonFrame = {rect(frame["destination"]), number(frame["palette_index"], 255)};
        if (next.city.garrisonFrame.destination.x != 0 || next.city.garrisonFrame.destination.y != 0 || next.city.garrisonFrame.destination.w != 16 || next.city.garrisonFrame.destination.h != 16) throw std::runtime_error("Invalid city garrison frame");
        if (!root["city"]["background"].isArray() || root["city"]["background"].array.empty()) throw std::runtime_error("Missing city background");
        for (const auto& n : root["city"]["background"].array) {
            const auto r = rect(n["destination"]);
            if (!r.w || r.x > 16 - r.w || r.y > 16 - r.h) throw std::runtime_error("City background exceeds tile");
            next.city.background.push_back({r, number(n["palette_index"], 255)});
        }
        const auto& pop = root["city"]["population"];
        next.city.populationX = number(pop["x"], 15); next.city.populationY = number(pop["y"], 15); next.city.populationColor = number(pop["palette_index"], 255);
        next.fontAtlas = string(root["font"]["atlas"]); next.fontIndex = number(root["font"]["index"], 65535);
        if (!root["fonts"].isObject()) throw std::runtime_error("Missing UI font roles");
        for (const auto& field : root["fonts"].object) {
            if (field.first.empty()) throw std::runtime_error("Empty UI font role");
            FontVisual font; font.atlas = string(field.second["atlas"]); font.index = number(field.second["index"], 65535);
            if (field.second.contains("codepoints") && !field.second["codepoints"].isObject()) throw std::runtime_error("Invalid font character mapping");
            for (const auto& mapping : field.second["codepoints"].object) {
                uint32_t code;
                const auto result = std::from_chars(mapping.first.data(), mapping.first.data()+mapping.first.size(), code);
                if (result.ec != std::errc{} || result.ptr != mapping.first.data()+mapping.first.size() || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff))
                    throw std::runtime_error("Invalid font Unicode code point");
                if (!font.codepoints.emplace(code, number(mapping.second, 255)).second) throw std::runtime_error("Duplicate font Unicode mapping");
            }
            next.fonts[field.first] = std::move(font);
        }
        for (const auto* role : {"body", "menu", "small"})
            if (!next.fonts.count(role)) throw std::runtime_error("Missing UI font role");
        const auto& coast = root["coast"]; next.waterTerrain = string(coast["water_terrain"]);
        if (rules.terrain(next.waterTerrain) < 0 || rules.terrains[rules.terrain(next.waterTerrain)].land) throw std::runtime_error("Invalid coastal water terrain");
        next.coastAtlas = atlas(coast["atlas"]); next.rivers = ids(coast["rivers"], rules);
        if (!coast["quadrants"].isArray() || coast["quadrants"].size() != 4) throw std::runtime_error("Coast requires four quadrants");
        for (const auto& node : coast["quadrants"].array) {
            CoastQuadrant q; q.destination = rect(node["destination"]);
            if (q.destination.w != 8 || q.destination.h != 8 || q.destination.x > 8 || q.destination.y > 8) throw std::runtime_error("Invalid coast quadrant destination");
            if (!node["bits"].isArray() || node["bits"].size() != 3 || !node["variants"].isArray() || node["variants"].size() != 8) throw std::runtime_error("Invalid coast quadrant lookup");
            for (size_t i = 0; i < 3; ++i) { q.bits[i] = number(node["bits"].at(i), 128); if (!q.bits[i] || (q.bits[i] & (q.bits[i] - 1))) throw std::runtime_error("Invalid neighbor bit"); }
            for (size_t i = 0; i < 8; ++i) { q.variants[i] = rect(node["variants"].at(i)); if (q.variants[i].w && (q.variants[i].w != 8 || q.variants[i].h != 8)) throw std::runtime_error("Invalid coast source size"); }
            next.quadrants.push_back(q);
        }
        if (!coast["corners"].isArray()) throw std::runtime_error("Invalid coast corners");
        for (const auto& n : coast["corners"].array) next.corners.push_back({unsigned(number(n["required"], 255)), unsigned(number(n["forbidden"], 255)), layer(n)});
        if (!coast["river_mouths"].isArray() || coast["river_mouths"].size() != 4) throw std::runtime_error("Invalid river mouth list");
        for (size_t i = 0; i < 4; ++i) next.riverMouths[i] = layer(coast["river_mouths"].at(i));
        if (root.contains("civilization_atlases")) {
            if (!root["civilization_atlases"].isObject()) throw std::runtime_error("Invalid civilization atlas bindings");
            std::set<std::string> destinations;
            for (const auto& nation:root["civilization_atlases"].object) {
                if (!next.civilizationColors.count(nation.first) || !nation.second.isObject())
                    throw std::runtime_error("Invalid civilization atlas owner");
                for (const auto& binding:nation.second.object) {
                    const auto base=std::find_if(next.atlases.begin(),next.atlases.end(),[&](const auto& a){return a.id==binding.first;});
                    if (base==next.atlases.end() || binding.second.type!=J::Type::String || binding.second.str.empty() ||
                        !destinations.insert(binding.second.str).second ||
                        std::any_of(next.atlases.begin(),next.atlases.end(),[&](const auto& a){return a.id==binding.second.str;}))
                        throw std::runtime_error("Invalid civilization atlas variant");
                    next.civilizationAtlases[nation.first][binding.first]=binding.second.str;
                }
            }
        }
        *this = std::move(next); error.clear(); return true;
    } catch (const std::exception& e) { error = std::string("visuals.json: ") + e.what(); return false; }
}
bool Visuals::selectCivilization(const std::string& id) {
    const auto it=civilizationColors.find(id);if (it==civilizationColors.end()) return false;
    const auto light=it->second[0],dark=it->second[1];
    if (civilizationBaseBackground.empty()) civilizationBaseBackground=city.background;
    city.background=civilizationBaseBackground;
    for (auto& atlas:atlases) {
        if (atlas.id=="civ1_units") {
            auto remap=[&](int from,int to) {
                for (auto& pair:atlas.remap) if (pair.first==from) {pair.second=to;return;}
                atlas.remap.emplace_back(from,to);
            };
            remap(15,light==15 ? 11 : 15);
            remap(7,light==7 ? 3 : 7);
        }
        if (atlas.id=="civ1_units") for (auto& remap:atlas.remap) {
            if (remap.first==10) remap.second=light;
            if (remap.first==2) remap.second=dark;
        }
        if (atlas.id=="civ1_city") for (auto& remap:atlas.remap) if (remap.first==5) remap.second=dark;
    }
    for (size_t i=1;i<city.background.size();++i) {
        auto& layer=city.background[i];
        if (layer.palette==15) layer.palette=light;
        else if (layer.palette==7) layer.palette=dark;
    }
    return true;
}
bool Visuals::load(const Rules& rules, std::string& error) { J root; return scrp::loadConfig("data/visuals.json", root, &error) && parse(root, rules, error); }
std::vector<SpriteLayer> Visuals::tileLayers(const std::string& terrain, const std::array<std::string, 8>& neighbors,bool alternate) const {
    const auto& v = terrains.at(terrain); auto layers = v.base;
    unsigned mask = 0;
    if (!v.variants.empty()) {
        for (size_t i = 0; i < 4; ++i) if (includes(v.connects, neighbors[i])) mask |= 1u << i;
        const auto& r = (alternate && !v.alternateVariants.empty() ? v.alternateVariants : v.variants)[mask]; if (r.w) layers.push_back({v.atlas, r, {}});
    }
    if (terrain == waterTerrain) {
        mask = 0;
        for (size_t i = 0; i < 8; ++i) if (!neighbors[i].empty() && neighbors[i] != waterTerrain) mask |= 1u << i;

        for (const auto& q : quadrants) {
            unsigned index = 0; for (size_t i = 0; i < 3; ++i) if (mask & q.bits[i]) index |= 1u << i;
            if (q.variants[index].w) layers.push_back({coastAtlas, q.variants[index], q.destination});
        }
        for (const auto& c : corners) if ((mask & c.required) == c.required && !(mask & c.forbidden)) { layers.push_back(c.layer);break; }
        for (size_t i = 0; i < 4; ++i) if (includes(rivers, neighbors[i])) layers.push_back(riverMouths[i]);
    }
    return layers;
}
std::vector<SpriteLayer> Visuals::allLayers() const {
    std::vector<SpriteLayer> layers{city.icon, city.walls};
    layers.insert(layers.end(),combatFrames.begin(),combatFrames.end());
    layers.insert(layers.end(),nuclearFrames.begin(),nuclearFrames.end());
    if (!normalCursor.atlas.empty()) layers.push_back(normalCursor);
    if (unitActivity.fortified) layers.push_back(*unitActivity.fortified);
    if (improvements.pollutionSprite) layers.push_back(*improvements.pollutionSprite);
    if (!targetCursor.atlas.empty()) layers.push_back(targetCursor);
    if (!dialogPattern.atlas.empty()) layers.push_back(dialogPattern);
    if (!cityPattern.atlas.empty()) layers.push_back(cityPattern);
    layers.insert(layers.end(),fogEdges.begin(),fogEdges.end());
    for (const auto& entry:cityResources) layers.push_back(entry.second);
    for (const auto& entry:buildingIcons) layers.push_back(entry.second);
    layers.insert(layers.end(),citizens.begin(),citizens.end());layers.insert(layers.end(),specialists.begin(),specialists.end());
    layers.insert(layers.end(),happyCitizens.begin(),happyCitizens.end());layers.insert(layers.end(),unhappyCitizens.begin(),unhappyCitizens.end());
    layers.insert(layers.end(),improvements.roads.begin(),improvements.roads.end());
    layers.insert(layers.end(),improvements.railroads.begin(),improvements.railroads.end());
    layers.push_back(improvements.fortress);
    if (improvements.hut) layers.push_back(*improvements.hut);
    layers.push_back(improvements.irrigation);layers.push_back(improvements.mine);
    for (const auto& u : units) layers.push_back(u.second);
    for (const auto& entry:terrains) {
        const auto& t=entry.second;layers.insert(layers.end(),t.base.begin(),t.base.end());
        for (const auto* variants:{&t.variants,&t.alternateVariants})
            for (const auto& r:*variants) if (r.w) layers.push_back({t.atlas,r,{}});
        if (t.resource) layers.push_back(*t.resource);
        if (t.shieldMark) layers.push_back(*t.shieldMark);
    }
    for (const auto& q : quadrants) for (const auto& r : q.variants) if (r.w) layers.push_back({coastAtlas, r, q.destination});
    for (const auto& c : corners) layers.push_back(c.layer);
    layers.insert(layers.end(), riverMouths.begin(), riverMouths.end()); return layers;
}
} // namespace firstdawn
