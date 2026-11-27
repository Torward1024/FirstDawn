#include "Civilopedia.h"
#include "scrp/Vfs.h"
#include <cctype>
#include <sstream>

namespace firstdawn {
namespace {
const char* const headings[]={"pedia.advances","pedia.improvements","pedia.units","pedia.terrain","pedia.concepts","pedia.help","pedia.wonders"};
std::string lookupKey(const std::string& input) {
    std::string result;
    for (unsigned char c:input) if (std::isalnum(c)) result+=char(std::toupper(c));
    return result;
}
void paragraphs(std::vector<CampaignDialog::Row>& rows,std::string text) {
    std::replace(text.begin(),text.end(),'^','\n');
    std::istringstream content(text);std::string paragraph;
    while (std::getline(content,paragraph)) {
        std::istringstream words(paragraph);std::string word,line;
        while (words>>word) {
            if (line.size()+word.size()+1>50 && !line.empty()) {rows.push_back({line});line.clear();}
            if (!line.empty()) line+=' ';
            line+=word;
        }
        if (!line.empty()) rows.push_back({line});
    }
}
}
Civilopedia::Civilopedia(const Rules& rules,const scrp::Localization& locale,const scrp::JsonValue& bindings)
    :rules_(rules),locale_(locale),bindings_(bindings) {
    for (const auto& t:rules.technologies) entries_[0].push_back({t.id,t.name});
    for (const auto& b:rules.buildings) entries_[1].push_back({b.id,b.name});
    for (const auto& u:rules.units) entries_[2].push_back({u.id,u.name});
    for (const auto& t:rules.terrains) entries_[3].push_back({t.id,t.name});
    for (size_t kind=0;kind<texts_.size();++kind) {
        std::vector<uint8_t> bytes;
        if (!scrp::Vfs::read(bindings_["text_files"].at(kind).asString(),bytes)) continue;
        for (const auto& entry:civ1::decodeTextSections(bytes)) {
            texts_[kind].emplace(lookupKey(entry.first),entry.second);
            if (kind>=4 && entry.first.back()!='2') entries_[kind].push_back({entry.first,entry.first});
        }
    }
    for (auto& entries:entries_) std::stable_sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.name<b.name;});
}
void Civilopedia::index(CampaignDialog& dialog) {
    std::vector<CampaignDialog::Row> rows;
    for (int kind:{0,1,6,2,3,4,5}) rows.push_back({locale_.text(headings[kind]),[this,&dialog,kind](){category(dialog,kind);}});
    dialog.show(locale_.text("menu.civilopedia"),std::move(rows));
}
bool Civilopedia::hasHelp(const std::string& topic) const {return texts_[5].count(lookupKey(topic))!=0;}
void Civilopedia::note(CampaignDialog& dialog,const std::string& topic) {
    const auto found=texts_[5].find(lookupKey(topic));
    if (found==texts_[5].end()) return;
    std::vector<CampaignDialog::Row> rows;
    paragraphs(rows,found->second);
    dialog.show(locale_.text("setup.civ_note"),std::move(rows));
    dialog.note=true;
}
void Civilopedia::help(CampaignDialog& dialog,const std::string& topic) {
    if (topic.empty() || !texts_[5].count(lookupKey(topic))) category(dialog,5);
    else article(dialog,5,topic,[](){});
}
void Civilopedia::category(CampaignDialog& dialog,int kind) {
    std::vector<CampaignDialog::Row> rows;
    for (const auto& entry:entries_[kind==6 ? 1 : kind]) {
        if (kind==1 || kind==6) {
            const bool wonder=rules_.buildings.at(size_t(rules_.building(entry.id))).category=="wonder";
            if (wonder!=(kind==6)) continue;
        }
        rows.push_back({entry.name,[this,&dialog,kind,id=entry.id](){article(dialog,kind,id);}});
    }
    dialog.show(locale_.text(headings[kind]),std::move(rows),[this,&dialog](){index(dialog);});
}
void Civilopedia::article(CampaignDialog& dialog,int section,const std::string& id,std::function<void()> back) {
    const int kind=section==6 ? 1 : section;
    const auto& entries=entries_.at(size_t(kind));
    const auto entry=std::find_if(entries.begin(),entries.end(),[&](const Entry& e){return e.id==id;});
    if (entry==entries.end()) return;
    if (!back) back=[this,&dialog,section](){category(dialog,section);};
    std::vector<CampaignDialog::Row> rows;
    const auto key=lookupKey(entry->name);
    if (longText_ || kind>=4) for (const auto& name:{key,key+"2"}) {
        const auto text=texts_[kind].find(name);
        if (text!=texts_[kind].end()) paragraphs(rows,text->second);
    }
    auto link=[&](int group,const std::string& target,const char* relation) {
        const auto& items=entries_[group];
        const auto t=std::find_if(items.begin(),items.end(),[&](const Entry& e){return e.id==target;});
        if (t!=items.end()) rows.push_back({locale_.text(relation,{{"item",t->name}}),[this,&dialog,group,target,section,id,back](){
            article(dialog,group,target,[this,&dialog,section,id,back](){article(dialog,section,id,back);});
        }});
    };
    auto stats=[&](const ProductionRule& spec) {
        rows.push_back({locale_.text("pedia.cost",{{"cost",std::to_string(spec.cost)}})});
        for (const auto& required:spec.required) link(0,required,"pedia.requires");
        if (!spec.obsolete.empty()) link(0,spec.obsolete,"pedia.obsolete");
    };
    if (kind==0) {
        const auto& advance=rules_.technologies.at(size_t(rules_.technology(id)));
        for (const auto& required:advance.required) link(0,required,"pedia.requires");
        auto unlocks=[&](const auto& items,int group) {
            for (const auto& item:items) if (std::find(item.required.begin(),item.required.end(),id)!=item.required.end()) link(group,item.id,"pedia.allows");
        };
        unlocks(rules_.technologies,0);unlocks(rules_.buildings,1);unlocks(rules_.units,2);
    } else if (kind==1) {
        const auto& b=rules_.buildings.at(size_t(rules_.building(id)));stats(b);
        rows.push_back({locale_.text("pedia.upkeep",{{"gold",std::to_string(b.upkeep)}})});
    } else if (kind==2) {
        const auto& u=rules_.units.at(size_t(rules_.unit(id)));stats(u);
        rows.push_back({locale_.text("pedia.adm",{{"attack",std::to_string(u.attack)},{"defense",std::to_string(u.defense)},{"moves",std::to_string(u.movement/3)}})});
    } else if (kind==3) {
        const auto& t=rules_.terrains.at(size_t(rules_.terrain(id)));
        rows.push_back({locale_.text("pedia.yields",{{"food",std::to_string(t.yield[0])},{"shields",std::to_string(t.yield[1])},{"trade",std::to_string(t.yield[2])}})});
    }
    dialog.show(entry->name,std::move(rows),std::move(back));
    if (kind<5) {
        const auto& picture=bindings_["pictures"].at(size_t(kind))[id.c_str()];
        if (picture.isArray() && picture.size()==6) {
            dialog.image=picture.at(0).asString();dialog.palette=picture.at(1).asString();
            for (size_t i=0;i<4;++i) dialog.crop[i]=picture.at(i+2).asInt();
        }
    }
}
}
