#pragma once
#include "Game.h"
#include "scrp/Localization.h"
#include <algorithm>

namespace firstdawn {
// Keep wide modded costs exact, including when cost + output would overflow.
inline uint64_t productionEstimate(uint64_t cost,uint64_t stock,uint64_t output) {
    if (stock>=cost) return 1;
    const auto rate=std::max(uint64_t(1),output),remaining=cost-stock;
    return remaining/rate+(remaining%rate!=0);
}
inline std::string productionChoiceText(const Rules& rules,const std::string& id,uint64_t stock,std::optional<uint64_t> output,const scrp::Localization& locale) {
    const auto* product=rules.product(id);if (!product) return {};
    const int type=rules.unit(id);const auto key=std::string(type>=0 ? "unit." : "building.")+id;
    const auto translated=locale.text(key),name=translated==key ? product->name : translated;
    const auto turns=output ? productionEstimate(product->cost,stock,*output) : 0;
    auto text=locale.text(!output ? "production.choice.unavailable" : turns==1 ? "production.choice.one" : "production.choice.many",{{"name",name},{"turns",std::to_string(turns)}});
    if (type>=0) {
        const auto& u=rules.units[size_t(type)];const auto whole=std::to_string(u.movement/3);
        const auto moves=u.movement%3 ? locale.text("production.fraction",{{"whole",whole},{"fraction",std::to_string(u.movement%3)}}) : whole;
        text+=locale.text("production.choice.adm",{{"attack",std::to_string(u.attack)},{"defense",std::to_string(u.defense)},{"moves",moves}});
    }
    return text+")";
}
// Catalog facts only: this view does not simulate production or unit orders.
inline std::vector<std::string> productionDetails(const Game& game,const std::string& id,int owner,const scrp::Localization& locale) {
    const auto& rules=game.rules();const auto* product=rules.product(id);
    if (!product) return {};
    auto name=[&](const std::string& prefix,const ProductionRule& rule) {
        const auto key=prefix+rule.id,translated=locale.text(key);return translated==key ? rule.name : translated;
    };
    auto technologyName=[&](const std::string& technology) {
        const auto& rule=rules.technologies.at(size_t(rules.technology(technology)));
        const auto key="technology."+technology,translated=locale.text(key);return translated==key ? rule.name : translated;
    };
    std::vector<std::string> lines;
    auto line=[&](const std::string& key,const std::string& value) {lines.push_back(locale.text(key,{{"value",value}}));};
    const int unit=rules.unit(id);
    lines.push_back(name(unit>=0 ? "unit." : "building.",*product));
    line("production.info.cost",std::to_string(product->cost));
    if (unit>=0) {
        const auto& u=rules.units[size_t(unit)];
        line("production.info.domain",locale.text(u.domain==Domain::Land ? "production.domain.land" : u.domain==Domain::Sea ? "production.domain.sea" : "production.domain.air"));
        line("production.info.attack",std::to_string(u.attack));line("production.info.defense",std::to_string(u.defense));
        const auto whole=std::to_string(u.movement/3);
        line("production.info.movement",u.movement%3 ? locale.text("production.fraction",{{"whole",whole},{"fraction",std::to_string(u.movement%3)}}) : whole);
        if (u.capacity) line("production.info.capacity",std::to_string(u.capacity));
        if (u.fuel) line("production.info.fuel",std::to_string(u.fuel));
        if (u.populationCost) line("production.info.population",std::to_string(u.populationCost));
        for (const auto& required:u.requiredWonders)
            line("production.info.wonder",name("building.",rules.buildings.at(size_t(rules.building(required)))));
    } else {
        const auto& b=rules.buildings.at(size_t(rules.building(id)));
        line("production.info.category",locale.text("production.category."+b.category));
        line("production.info.upkeep",std::to_string(buildingMaintenance(b,game.technologyEffect("barracks_maintenance",owner))));
        if (b.location!="any") line("production.info.location",locale.text("production.location."+b.location));
        for (const auto& required:b.requiredBuildings)
            line("production.info.building",name("building.",rules.buildings.at(size_t(rules.building(required)))));
        for (const auto& required:b.requiredWonders)
            line("production.info.wonder",name("building.",rules.buildings.at(size_t(rules.building(required)))));
    }
    for (const auto& required:product->required) line("production.info.technology",technologyName(required));
    if (product->required.empty()) lines.push_back(locale.text("production.info.no_technology"));
    if (!product->obsolete.empty()) line("production.info.obsolete",technologyName(product->obsolete));
    return lines;
}
}
