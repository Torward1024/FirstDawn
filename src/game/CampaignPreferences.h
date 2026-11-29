#pragma once
#include "scrp/SaveStore.h"
#include <array>

namespace firstdawn {
struct CampaignPreferences {
    enum Option { Advice, AutoSave, EndTurn, Animations, Sound, EnemyMoves, PediaText, Palace, Count };
    static constexpr std::array<const char*,Count> names={"advice","autosave","end_turn","animations","sound","enemy_moves","civilopedia_text","palace"};
    std::array<bool,Count> on={true,true,false,true,true,true,true,true};
    int scale=2,volume=100;
    bool explicitAdvice=false;
    bool advice(int difficulty) const {return explicitAdvice ? on[Advice] : difficulty==0;}
    static int autoSlot(uint64_t turn) {
        return turn && turn%50==0 ? 4+int((turn/50-1)%6) : -1;
    }
    bool load(const scrp::SaveStore& store,std::string& error) {
        if (!store.exists("preferences.json")) return true;
        scrp::JsonValue root;
        if (!store.read("preferences.json",root,&error)) return false;
        if (!root.isObject()) {error="Invalid preferences object";return false;}
        const bool adviceSaved=root.contains(names[Advice]);
        auto values=on;
        for (size_t i=0;i<names.size();++i) if (root.contains(names[i])) {
            const auto& value=root[names[i]];
            if (value.type!=scrp::JsonValue::Type::Bool) {error="Invalid preference: "+std::string(names[i]);return false;}
            values[i]=value.boolean;
        }
        int zoom=scale,loudness=volume;
        if (root.contains("scale")) {
            const auto& n=root["scale"];
            if (n.type!=scrp::JsonValue::Type::Number || !(n.number>=1 && n.number<=8) || n.number!=int(n.number)) {
                error="Invalid preference: scale";return false;
            }
            zoom=int(n.number);
        }
        if (root.contains("volume")) {
            const auto& n=root["volume"];
            if (n.type!=scrp::JsonValue::Type::Number || !(n.number>=0 && n.number<=100) || n.number!=int(n.number)) {
                error="Invalid preference: volume";return false;
            }
            loudness=int(n.number);
        }
        on=values;scale=zoom;volume=loudness;explicitAdvice=adviceSaved;return true;
    }
    bool save(const scrp::SaveStore& store) const {
        scrp::JsonValue root;root.type=scrp::JsonValue::Type::Object;
        for (size_t i=0;i<names.size();++i) {
            if (i==Advice && !explicitAdvice) continue;
            scrp::JsonValue value;value.type=scrp::JsonValue::Type::Bool;value.boolean=on[i];
            root.object.emplace_back(names[i],value);
        }
        scrp::JsonValue zoom;zoom.type=scrp::JsonValue::Type::Number;zoom.number=scale;root.object.emplace_back("scale",zoom);
        auto loudness=zoom;loudness.number=volume;root.object.emplace_back("volume",loudness);
        std::string data;
        return scrp::Json::stringify(root,data) && store.writeAtomic("preferences.json",data);
    }
};
}
