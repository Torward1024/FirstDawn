#pragma once
#include "scrp/SaveStore.h"
#include <array>

namespace firstdawn {
struct CampaignPreferences {
    enum Option { AutoSave, EndTurn, Animations, EnemyMoves, PediaText, Sound, Count };
    static constexpr std::array<const char*,Count> names={"autosave","end_turn","animations","enemy_moves","civilopedia_text","sound"};
    std::array<bool,Count> on={false,false,true,true,true,true};
    int scale=2;
    static int autoSlot(uint64_t turn) {
        return turn && turn%50==0 ? 4+int((turn/50-1)%6) : -1;
    }
    bool load(const scrp::SaveStore& store,std::string& error) {
        if (!store.exists("preferences.json")) return true;
        scrp::JsonValue root;
        if (!store.read("preferences.json",root,&error)) return false;
        if (!root.isObject()) {error="Invalid preferences object";return false;}
        auto values=on;
        for (size_t i=0;i<names.size();++i) if (root.contains(names[i])) {
            const auto& value=root[names[i]];
            if (value.type!=scrp::JsonValue::Type::Bool) {error="Invalid preference: "+std::string(names[i]);return false;}
            values[i]=value.boolean;
        }
        if (root.contains("scale")) {
            const auto& n=root["scale"];
            if (n.type!=scrp::JsonValue::Type::Number || !(n.number>=1 && n.number<=8) || n.number!=int(n.number)) {
                error="Invalid preference: scale";return false;
            }
            scale=int(n.number);
        }
        on=values;return true;
    }
    bool save(const scrp::SaveStore& store) const {
        scrp::JsonValue root;root.type=scrp::JsonValue::Type::Object;
        for (size_t i=0;i<names.size();++i) {
            scrp::JsonValue value;value.type=scrp::JsonValue::Type::Bool;value.boolean=on[i];
            root.object.emplace_back(names[i],value);
        }
        scrp::JsonValue zoom;zoom.type=scrp::JsonValue::Type::Number;zoom.number=scale;root.object.emplace_back("scale",zoom);
        std::string data;
        return scrp::Json::stringify(root,data) && store.writeAtomic("preferences.json",data);
    }
};
}
