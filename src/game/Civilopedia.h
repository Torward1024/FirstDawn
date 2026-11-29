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
    void setArticleMeasure(std::function<int(const std::string&)> measure) {measure_=std::move(measure);}
    void setLongText(bool show) {longText_=show;}
    void commandHelp(CampaignDialog&);
    bool hasHelp(const std::string& topic) const;
    void note(CampaignDialog&,const std::string& topic,const std::string& subject={},bool error=false);
    void help(CampaignDialog&,const std::string& topic={});
    void article(CampaignDialog&,int kind,const std::string& id,std::function<void()> back={},bool textOnly=false);
private:
    struct Entry {std::string id,name;};
    const Rules& rules_;
    const scrp::Localization& locale_;
    scrp::JsonValue bindings_;
    bool longText_=true;
    std::function<int(const std::string&)> measure_=[](const std::string& s){return int(s.size())*4;};
    std::array<std::vector<Entry>,6> entries_;
    std::array<civ1::TextSections,7> texts_;
    void category(CampaignDialog&,int kind,int page=0,int cursor=0);
    void showArticle(CampaignDialog&,int kind,const std::string& id,std::function<void()> back,bool facts,bool textOnly=false);
    std::string passage(int kind,const std::string& id,const std::string& section,bool facts=false) const;
    std::string entryName(int kind,const Entry&) const;
};
}
