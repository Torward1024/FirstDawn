#pragma once
#include "data/Rules.h"

// Economy/order fixtures require a fixed cleared start; world-generation tests
// exercise the actual native terrain and first-player placement independently.
inline void useDevelopmentWorld(firstdawn::Rules& rules) {
    for (auto& field:rules.source.object) if (field.first=="generator")
        for (auto& option:field.second.object) if (option.first=="algorithm") option.second.str="development";
    rules.generation.native=false;
}
