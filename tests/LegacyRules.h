#pragma once
#include "scrp/Json.h"
#include <algorithm>

// Reconstruct the default engineering fields written by versions 0.7-0.9.
inline void legacyEngineering(scrp::JsonValue& rules) {
    using J=scrp::JsonValue;
    auto number=[](int value) {J n;n.type=J::Type::Number;n.number=value;return n;};
    for (auto& f:rules.object) {
        if (f.first=="improvements") {
            auto& fields=f.second.object;
            fields.erase(std::remove_if(fields.begin(),fields.end(),[](const auto& p){return p.first=="bridge_terrains";}),fields.end());
            for (auto& p:fields) {
                if (p.first=="railroad_turns") p.second=number(2);
                if (p.first=="fortress_turns") p.second=number(3);
            }
        }
        if (f.first=="terrains") for (auto& t:f.second.array) if (t["id"].asString()=="river")
            for (auto& w:t.object) if (w.first=="work") for (auto& job:w.second.object) if (job.first=="road")
                for (auto& value:job.second.object) if (value.first=="turns") value.second=number(0);
    }
}
