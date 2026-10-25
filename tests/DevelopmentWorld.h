#pragma once
#include "data/Rules.h"

// Economy/order fixtures require a fixed cleared start; world-generation tests
// exercise the actual native terrain and first-player placement independently.
// Fixed economy fixtures retain zero initial money and explicit rival rates;
// budget-policy tests enable and exercise the automatic policies separately.
inline void useDevelopmentWorld(firstdawn::Rules& rules) {
    for (auto& field:rules.source.object) if (field.first=="generator")
        for (auto& option:field.second.object) if (option.first=="algorithm") option.second.str="development";
    rules.generation.native=false;
    rules.rivalResearch.enabled=false;
    for (auto& field:rules.source.object) if (field.first=="rival_research")
        for (auto& option:field.second.object) if (option.first=="enabled") option.second.boolean=false;
    rules.financePolicy.initialEnabled=false;rules.financePolicy.rivalRatesEnabled=false;
    for (auto& field:rules.source.object) if (field.first=="finance_policy")
        for (auto& section:field.second.object) if (section.first=="initial" || section.first=="rival_rates")
            for (auto& option:section.second.object) if (option.first=="enabled") option.second.boolean=false;
}
