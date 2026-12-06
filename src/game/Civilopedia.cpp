#include "Civilopedia.h"
#include "scrp/Vfs.h"
#include <cctype>
#include <sstream>
#include <string_view>

namespace firstdawn {
namespace {
const char* const headings[]={"pedia.advances","pedia.improvements","pedia.units","pedia.terrain","pedia.concepts","pedia.help"};
std::string lookupKey(const std::string& input) {
    std::string result;
    for (unsigned char c:input) if (std::isalnum(c)) result+=char(std::toupper(c));
    return result;
}
void paragraphs(std::vector<CampaignDialog::Row>& rows,std::string text,int width,const std::function<int(const std::string&)>& measure) {
    std::replace(text.begin(),text.end(),'^','\n');
    std::istringstream content(text);std::string paragraph;
    while (std::getline(content,paragraph)) {
        std::istringstream words(paragraph);std::string word,line;
        while (words>>word) {
            if (measure(line+" "+word)>width && !line.empty()) {rows.push_back({line});line.clear();}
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
    for (const auto& c:bindings_["concepts"].array) entries_[4].push_back({c.str,c.str});
    for (size_t kind=0;kind<texts_.size();++kind) {
        std::vector<uint8_t> bytes;
        if (!scrp::Vfs::read(bindings_["text_files"].at(kind).asString(),bytes)) continue;
        for (const auto& entry:civ1::decodeTextSections(bytes)) {
            texts_[kind].emplace(lookupKey(entry.first),entry.second);
            if (kind==5 && entry.first.back()!='2') entries_[kind].push_back({entry.first,entry.first});
        }
    }
    for (auto& entries:entries_) std::stable_sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.name<b.name;});
}
std::string Civilopedia::entryName(int kind,const Entry& e) const {
    static const char* const prefix[]={"technology.","building.","unit.","terrain.","concept.","help."};
    const auto key=prefix[kind]+e.id,translated=locale_.text(key);
    return translated==key ? e.name : translated;
}
void Civilopedia::index(CampaignDialog& dialog) {
    std::vector<CampaignDialog::Row> rows;
    for (int kind=-1;kind<=4;++kind)
        rows.push_back({locale_.text(kind<0 ? "pedia.complete" : headings[kind]),[this,&dialog,kind](){category(dialog,kind);}});
    dialog.show(locale_.text("menu.civilopedia"),std::move(rows));dialog.choiceAt={182,8};dialog.barMenu=true;
}
void Civilopedia::commandHelp(CampaignDialog& dialog) {
    if (!hasHelp("HELP1")) {help(dialog);return;}
    note(dialog,"HELP1");
    dialog.back=[this,&dialog](){note(dialog,"HELP2");};
}
std::string Civilopedia::passage(int kind,const std::string& id,const std::string& section,bool facts) const {
    const char* groups[]={"technology","building","unit","terrain","concept","help","error"};
    const std::string key=std::string("pedia.")+groups[kind]+"."+id+(facts ? ".facts" : ".text");
    const auto translated=locale_.text(key);
    if (translated!=key) return translated;
    const auto found=texts_[kind].find(lookupKey(section)+(facts ? "2" : ""));
    return found==texts_[kind].end() ? std::string{} : found->second;
}
bool Civilopedia::hasHelp(const std::string& topic) const {return !passage(5,topic,topic).empty();}
void Civilopedia::note(CampaignDialog& dialog,const std::string& topic,const std::string& subject,bool error) {
    auto body=passage(error ? 6 : 5,topic,topic);
    if (body.empty()) return;
    std::vector<CampaignDialog::Row> rows;
    for (auto at=body.find("$US");at!=std::string::npos;at=body.find("$US",at+subject.size())) body.replace(at,3,subject);
    std::replace(body.begin(),body.end(),'^','\n');
    std::istringstream lines(body);std::string line;
    while (std::getline(lines,line)) {
        if (!line.empty() && line.front()==' ') line.erase(0,1);
        rows.push_back({line});
    }
    dialog.show(locale_.text("setup.civ_note"),std::move(rows));
    dialog.note=true;dialog.errorNote=error;
}
void Civilopedia::help(CampaignDialog& dialog,const std::string& topic) {
    if (topic.empty() || !hasHelp(topic)) category(dialog,5);
    else article(dialog,5,topic,[](){});
}
void Civilopedia::category(CampaignDialog& dialog,int kind,int page,int cursor) {
    struct Topic {int group;Entry entry;std::string label;};
    std::vector<Topic> topics;
    for (int group=0;group<int(entries_.size());++group) {
        if (kind<0 ? group==5 : group!=kind) continue;
        for (const auto& entry:entries_[group]) {
            if (!group && rules_.technologies.at(size_t(rules_.technology(entry.id))).repeatable) continue;
            topics.push_back({group,entry,entryName(group,entry)});
        }
    }
    auto folded=[](std::string s){for (auto& c:s) c=char(std::tolower(static_cast<unsigned char>(c)));return s;};
    std::stable_sort(topics.begin(),topics.end(),[&](const Topic& a,const Topic& b){return folded(a.label)<folded(b.label);});
    topics.erase(std::unique(topics.begin(),topics.end(),[&](const Topic& a,const Topic& b){return folded(a.label)==folded(b.label);}),topics.end());
    const int perPage=kind<=0 ? 78 : 52;
    const int pages=std::max(1,(int(topics.size())+perPage-1)/perPage);
    page%=pages;
    std::vector<CampaignDialog::Row> rows;
    for (int i=page*perPage;i<std::min(int(topics.size()),(page+1)*perPage);++i) {
        const auto& t=topics[size_t(i)];
        rows.push_back({t.label,[this,&dialog,kind,page,index=i%perPage,group=t.group,id=t.entry.id](){
            article(dialog,group,id,[this,&dialog,kind,page,index](){category(dialog,kind,page,index);});
        }});
    }
    dialog.show(locale_.text("pedia.title"),std::move(rows));
    dialog.book=CampaignDialog::Book::Index;dialog.column=kind<=0 ? 100 : 150;
    dialog.selected=std::clamp(cursor,0,std::max(0,int(dialog.rows.size())-1));
    if (kind<0 || pages>1) dialog.more=[this,&dialog,kind,page](){category(dialog,kind,page+1);};
}
void Civilopedia::article(CampaignDialog& dialog,int section,const std::string& id,std::function<void()> back,bool textOnly) {
    const int kind=section==6 ? 1 : section;
    if (!back) back=[this,&dialog,kind](){category(dialog,kind);};
    showArticle(dialog,kind,id,std::move(back),false,textOnly);
}
void Civilopedia::showArticle(CampaignDialog& dialog,int kind,const std::string& id,std::function<void()> back,bool facts,bool textOnly) {
    const auto& entries=entries_.at(size_t(kind));
    const auto entry=std::find_if(entries.begin(),entries.end(),[&](const Entry& e){return e.id==id;});
    if (entry==entries.end()) return;
    std::vector<CampaignDialog::Row> rows;
    auto body=passage(kind,id,entry->name);
    const bool reading=!facts && (longText_ || kind==5) && !body.empty();
    if (!reading) body=passage(kind,id,entry->name,true);
    if ((reading || kind) && !body.empty()) {
        paragraphs(rows,body,reading ? 296 : 288,measure_);
        for (auto& row:rows) row.advance=9;
    }
    if (!reading) rows.push_back({""});
    auto link=[&](int group,const std::string& target,std::string relation,int x,const std::string& partner={}) {
        const auto& items=entries_[group];
        const auto t=std::find_if(items.begin(),items.end(),[&](const Entry& e){return e.id==target;});
        if (t==items.end()) return;
        auto text=entryName(group,*t);
        if (!partner.empty()) {
            const auto other=std::find_if(entries_[0].begin(),entries_[0].end(),[&](const Entry& e){return e.id==partner;});
            if (other!=entries_[0].end()) text=locale_.text("pedia.with",{{"item",text},{"other",entryName(0,*other)}});
        }
        rows.push_back({relation.empty() ? text : locale_.text(relation,{{"item",text}}),[this,&dialog,group,target,kind,id,back,textOnly](){
            article(dialog,group,target,[this,&dialog,kind,id,back,textOnly](){showArticle(dialog,kind,id,back,true,textOnly);});
        },true,x,group==1 ? 2 : group==2 ? 12 : 9,group ? target : "",group && kind==0 ? 12 : 8});
    };
    if (!reading && kind==0) {
        const auto& advance=rules_.technologies.at(size_t(rules_.technology(id)));
        for (const auto& required:advance.required) link(0,required,"pedia.requires",32);
        if (advance.required.empty()) rows.push_back({""});
        rows.back().advance=16;
        const size_t heading=rows.size();rows.push_back({locale_.text("pedia.allows_heading"),{},true,32});
        for (const int index:rules_.research.offerOrder) if (index>=0) {
            const auto& next=rules_.technologies.at(size_t(index));const auto& req=next.required;
            if (next.repeatable || std::find(req.begin(),req.end(),id)==req.end()) continue;
            auto other=std::find_if(req.begin(),req.end(),[&](const auto& t){return t!=id;});
            link(0,next.id,"",40,other==req.end() ? "" : *other);
        }
        rows.back().advance+=4;
        for (const auto& u:rules_.units) if (std::find(u.required.begin(),u.required.end(),id)!=u.required.end()) link(2,u.id,"pedia.unit_link",60);
        for (const auto& b:rules_.buildings) if (std::find(b.required.begin(),b.required.end(),id)!=b.required.end())
            link(1,b.id,b.category=="wonder" ? "pedia.wonder_link" : "pedia.improvement_link",60);
        if (rows.size()==heading+1) rows.pop_back();
    } else if (!reading && (kind==1 || kind==2)) {
        const auto& spec=*rules_.product(id);const int x=kind==2 ? 100 : 12;
        for (const auto& required:spec.required) link(0,required,"pedia.requires",x);
        rows.push_back({locale_.text(kind==2 ? "pedia.unit_cost" : "pedia.cost",{{"cost",std::to_string(spec.cost)}}),{},true,x,9});
        if (kind==1) {
            const auto& b=rules_.buildings.at(size_t(rules_.building(id)));
            rows.push_back({locale_.text("pedia.upkeep",{{"gold",std::to_string(b.upkeep)}}),{},true,x,12});
        } else {
            const auto& u=rules_.units.at(size_t(rules_.unit(id)));
            for (const auto& [key,value]:{std::pair{"pedia.attack",u.attack},std::pair{"pedia.defense",u.defense},std::pair{"pedia.movement",u.movement/3}})
                rows.push_back({locale_.text(key,{{"v",std::to_string(value)}}),{},true,x,std::string_view(key)=="pedia.movement" ? 0 : 12});
            for (const auto& wonder:u.requiredWonders) link(1,wonder,"pedia.requires",x);
        }
        if (!spec.obsolete.empty()) link(0,spec.obsolete,"pedia.obsolete",x);
    } else if (!reading && kind==3) {
        const auto& t=rules_.terrains.at(size_t(rules_.terrain(id)));
        auto yield=[&](const std::string& title,uint64_t food,uint64_t shields,uint64_t trade) {
            rows.push_back({title});
            auto line=[&](const char* key,const std::string& value) {
                rows.push_back({locale_.text(key,{{"v",value}}),{},true,16,9});
            };
            auto amount=[](uint64_t value){return std::to_string(value)+(value>=3 ? "*" : "");};
            if (food || t.work[1].bonus) {
                auto value=amount(food);
                if (t.work[1].bonus) value+=locale_.text("pedia.with_irrigation",{{"n",amount(food+t.work[1].bonus)}});
                line("pedia.food_line",value);
            }
            if (shields || t.work[2].bonus) {
                auto value=(t.shieldPattern[2] ? "0/" : "")+std::to_string(shields);
                if (t.work[2].bonus) value+=locale_.text("pedia.with_mining",{{"n",amount(shields+t.work[2].bonus)}});
                line("pedia.production_line",value);
            }
            if (trade || t.work[0].bonus) {
                auto value=std::to_string(trade)+(trade ? "%" : "")+(trade>=3 ? "*" : "");
                if (t.work[0].bonus) value+=locale_.text("pedia.with_roads",{{"n",std::to_string(trade+t.work[0].bonus)}});
                line("pedia.trade_line",value);
            }
            if (rows.back().text==title) rows.push_back({locale_.text("pedia.nothing"),{},true,16,9});
            rows.back().advance+=4;
        };
        yield(entryName(kind,*entry),t.yield[0],t.yield[1],t.yield[2]);
        if (t.resource) {
            const auto& v=t.resource->yield;yield(locale_.text("resource."+t.resource->id),v[0],v[1],v[2]);
        }
        rows.push_back({locale_.text("pedia.yield_penalty"),{},true,16,9});
        rows.push_back({locale_.text("pedia.trade_bonus"),{},true,16,9,{},12});
        rows.push_back({locale_.text("pedia.terrain_move",{{"n",std::to_string(t.movement)}}),{},true,12,12});
        rows.push_back({locale_.text("pedia.terrain_defense",{{"n",std::to_string(t.defensePercent-100)}}),{},true,12,12});
    }
    dialog.show(entryName(kind,*entry),std::move(rows),back);
    dialog.section=kind;dialog.subject=id;dialog.textOnly=textOnly;dialog.book=reading ? CampaignDialog::Book::Reading : CampaignDialog::Book::Facts;
    if (reading && kind!=5) dialog.more=[this,&dialog,kind,id,back,textOnly](){showArticle(dialog,kind,id,back,true,textOnly);};
    if (kind<5 && !textOnly) {
        const auto& picture=bindings_["pictures"].at(size_t(kind))[id.c_str()];
        if (picture.isArray() && picture.size()==6) {
            dialog.image=picture.at(0).asString();dialog.palette=picture.at(1).asString();
            for (size_t i=0;i<4;++i) dialog.crop[i]=picture.at(i+2).asInt();
        }
    }
}
}
