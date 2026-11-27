#pragma once
#include "CampaignDialog.h"
#include "core/civ1/Resources.h"
#include "data/Rules.h"
#include "scrp/Localization.h"
#include <array>

namespace firstdawn {
// Native topic indices are distinct from the mod's catalog order.
class Civilopedia {
public:
    Civilopedia(const Rules&,const scrp::Localization&,const scrp::JsonValue& bindings);
    void index(CampaignDialog&);
    void setLongText(bool show) {longText_=show;}
    bool hasHelp(const std::string& topic) const;
    void note(CampaignDialog&,const std::string& topic);
    void help(CampaignDialog&,const std::string& topic={});
    void article(CampaignDialog&,int kind,const std::string& id,std::function<void()> back={});
private:
    struct Entry {std::string id,name;};
    const Rules& rules_;
    const scrp::Localization& locale_;
    scrp::JsonValue bindings_;
    bool longText_=true;
    std::array<std::vector<Entry>,6> entries_;
    std::array<civ1::TextSections,6> texts_;
    void category(CampaignDialog&,int kind);
};
}
