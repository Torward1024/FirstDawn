#pragma once
#include "scrp/Json.h"
#include <algorithm>

inline void legacyWorkRetarget(scrp::JsonValue& rules) {
    for (auto& f:rules.object) if (f.first=="research") {
        auto& fields=f.second.object;
        fields.erase(std::remove_if(fields.begin(),fields.end(),[](const auto& p){return p.first=="offer_selection";}),fields.end());
    }
    for (auto& f:rules.object) if (f.first=="improvements") {
        auto& fields=f.second.object;
        fields.erase(std::remove_if(fields.begin(),fields.end(),[](const auto& p){return p.first=="terrain_change_work";}),fields.end());
    }
}
inline void legacyRoadContinuation(scrp::JsonValue& rules) {
    legacyWorkRetarget(rules);
    for (auto& f:rules.object) if (f.first=="improvements") {
        auto& fields=f.second.object;
        fields.erase(std::remove_if(fields.begin(),fields.end(),[](const auto& p){return p.first=="road_auto_railroad";}),fields.end());
    }
}
inline void legacyWorkSpeed(scrp::JsonValue& rules) {
    legacyRoadContinuation(rules);
    for (auto& f:rules.object) if (f.first=="technologies") for (auto& tech:f.second.array)
        if (tech["id"].asString()=="explosives") for (auto& property:tech.object)
            if (property.first=="effects" && !property.second.contains("worker_multiplier")) {
                scrp::JsonValue value;value.type=scrp::JsonValue::Type::Number;value.number=2;
                property.second.object.emplace_back("worker_multiplier",value);
            }
}
inline void legacyPillage(scrp::JsonValue& rules) {
    legacyWorkSpeed(rules);
    auto erase=[](scrp::JsonValue& node,const char* key) {
        auto& fields=node.object;
        fields.erase(std::remove_if(fields.begin(),fields.end(),[&](const auto& p){return p.first==key;}),fields.end());
    };
    for (auto& f:rules.object) {
        if (f.first=="improvements") erase(f.second,"pillage_priority");
        if (f.first=="units") for (auto& unit:f.second.array) erase(unit,"can_pillage");
    }
}
// Reconstruct the default engineering fields written by versions 0.7-0.9.
inline void legacyEngineering(scrp::JsonValue& rules) {
    legacyPillage(rules);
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
