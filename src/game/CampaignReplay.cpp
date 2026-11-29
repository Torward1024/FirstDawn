#include "CampaignReplay.h"
#include "Game.h"
#include "scrp/Utf8.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace firstdawn {
namespace {
using J=scrp::JsonValue;
using K=HistoryKind;
constexpr std::array<const char*,14> names{{"existing","found","capture","destroy","transfer","war","peace",
    "discovery","first_unit","government","wonder","census","standings","elimination"}};
J stringValue(const std::string& s) {J v;v.type=J::Type::String;v.str=s;return v;}
J number(int n) {J v;v.type=J::Type::Number;v.number=n;return v;}
J array() {J v;v.type=J::Type::Array;return v;}
int integer(const J& v,int low,int high) {
    if (v.type!=J::Type::Number || !std::isfinite(v.number) || std::floor(v.number)!=v.number ||
        v.number<low || v.number>high) throw std::runtime_error("Invalid replay integer");
    return int(v.number);
}
uint64_t counter(const J& v) {
    uint64_t n;
    if (!scrp::Json::readUInt64(v,n)) throw std::runtime_error("Invalid replay counter");
    return n;
}
std::string cleanText(const J& v) {
    if (v.type!=J::Type::String || !scrp::Utf8::valid(v.str) ||
        std::any_of(v.str.begin(),v.str.end(),[](unsigned char c){return c<32 || c==127;}))
        throw std::runtime_error("Invalid replay text");
    return v.str;
}
std::string decimalSum(uint64_t a,uint64_t b) {
    if (a<=UINT64_MAX-b) return std::to_string(a+b);
    // The extended replay calendar can outlive the largest exact turn counter.
    std::string value=std::to_string(a);
    for (size_t i=value.size();i && b;) {
        --i;b+=unsigned(value[i]-'0');value[i]=char('0'+b%10);b/=10;
    }
    return b ? std::to_string(b)+value : value;
}
}

bool HistoryEvent::changesMap() const {return kind==K::Existing || kind==K::Found || kind==K::Capture || kind==K::Destroy || kind==K::Transfer;}
bool HistoryEvent::visible() const {return kind!=K::Existing && kind!=K::Transfer && kind!=K::Standings;}

HistoryEvent Game::historicalEvent(K kind,int owner,const std::string& detail) const {
    HistoryEvent e(kind,turn_);e.detail=detail;
    if (owner==barbarianOwner()) {e.slot=0;e.nation="barbarians";}
    else if (const auto* player=participant(owner)) {e.slot=player->slot;e.nation=player->civilization;}
    else {
        e.nation=owner ? rules_.civilizations.at(size_t(owner)).id : civilization_;
        const auto& slots=rules_.competition.slots;
        const auto it=std::find_if(slots.begin(),slots.end(),[&](const auto& pair){return pair[0]==e.nation || pair[1]==e.nation;});
        e.slot=it==slots.end() ? owner+1 : int(it-slots.begin())+1;
    }
    return e;
}
void Game::recordCity(K kind,const City& city) {
    auto e=historicalEvent(kind,city.owner,city.name);e.x=city.x;e.y=city.y;
    history_.events.push_back(std::move(e));
}
void Game::recordCensus() {
    auto census=historicalEvent(K::Census,0);
    census.population=0;
    for (const auto& city:cities_) if (!city.owner) {
        ++census.cities;
        if (census.population) census.population=populationWithCity(*census.population,city.population,rules_.economy.populationPerStep);
    }
    history_.events.push_back(std::move(census));
    auto ranks=historicalEvent(K::Standings,0);
    std::vector<std::pair<int,std::string>> ranked;
    for (const auto& p:participants_) if (!eliminated(p.owner) && powerRanking(p.owner)>0)
        ranked.emplace_back(powerRanking(p.owner),p.civilization);
    std::stable_sort(ranked.begin(),ranked.end(),[](const auto& a,const auto& b){return a.first>b.first;});
    for (auto& p:ranked) ranks.standings.push_back(std::move(p.second));
    if (!ranks.standings.empty()) history_.events.push_back(std::move(ranks));
}

J Game::writeHistory() const {
    J result;result.type=J::Type::Object;
    J partial;partial.type=J::Type::Bool;partial.boolean=history_.partial;
    auto rows=array(),produced=array();
    for (const auto& id:producedTypes_) produced.array.push_back(stringValue(id));
    for (const auto& e:history_.events) {
        J row;row.type=J::Type::Object;
        row.object={{"kind",stringValue(names.at(size_t(e.kind)))},{"turn",scrp::Json::uint64Value(e.turn)},
            {"nation",stringValue(e.nation)},{"slot",number(e.slot)}};
        if (!e.detail.empty()) row.object.emplace_back("detail",stringValue(e.detail));
        if (e.changesMap()) {row.object.emplace_back("x",number(e.x));row.object.emplace_back("y",number(e.y));}
        if (e.kind==K::Census) {
            row.object.emplace_back("cities",scrp::Json::uint64Value(e.cities));
            row.object.emplace_back("population",e.population ? scrp::Json::uint64Value(*e.population) : J{});
        }
        if (e.kind==K::Standings) {
            auto order=array();for (const auto& id:e.standings) order.array.push_back(stringValue(id));
            row.object.emplace_back("order",std::move(order));
        }
        rows.array.push_back(std::move(row));
    }
    result.object={{"start",scrp::Json::uint64Value(history_.start)},{"partial",partial},
        {"produced",std::move(produced)},{"events",std::move(rows)}};
    if (history_.dosEntries) result.object.emplace_back("dos_entries",scrp::Json::uint64Value(history_.dosEntries));
    return result;
}

void Game::readHistory(const J& root) {
    history_={};producedTypes_.clear();
    if (!root.contains("campaign_history")) {
        history_.start=turn_;history_.partial=turn_!=0 || !cities_.empty();
        for (const auto& c:cities_) recordCity(K::Existing,c);
        for (const auto& u:units_) if (u.home) producedTypes_.insert(rules_.units.at(size_t(u.type)).id);
        return;
    }
    const auto& v=root["campaign_history"];
    history_.start=counter(v["start"]);
    if (history_.start>turn_ || v["partial"].type!=J::Type::Bool || !v["events"].isArray() || !v["produced"].isArray())
        throw std::runtime_error("Invalid campaign replay");
    history_.partial=v["partial"].boolean;
    if (v.contains("dos_entries")) {
        uint64_t entries=counter(v["dos_entries"]);
        if (entries>v["events"].size() || entries>4096/3) throw std::runtime_error("Invalid DOS replay length");
        history_.dosEntries=size_t(entries);
    }
    if (history_.start && !history_.partial) throw std::runtime_error("Incomplete replay baseline");
    for (const auto& id:v["produced"].array) if (rules_.unit(cleanText(id))<0 || !producedTypes_.insert(id.str).second)
        throw std::runtime_error("Invalid replay production history");
    uint64_t last=history_.start;
    bool baseline=true;
    std::set<std::string> firstUnits;
    for (const auto& row:v["events"].array) {
        const auto it=std::find(names.begin(),names.end(),row["kind"].asString());
        if (it==names.end()) throw std::runtime_error("Unknown replay event");
        HistoryEvent e(K(it-names.begin()),counter(row["turn"]));
        e.nation=cleanText(row["nation"]);e.slot=integer(row["slot"],e.nation=="barbarians" ? 0 : 1,int(rules_.civilizations.size()));
        if (row.contains("detail")) e.detail=cleanText(row["detail"]);
        const bool dos=history_.events.size()<history_.dosEntries;
        if ((!dos && e.turn<last) || e.turn>turn_ || (e.nation=="barbarians" ? e.slot!=0 : rules_.civilization(e.nation)<0)) throw std::runtime_error("Invalid replay date or nation");
        last=e.turn;
        if (e.changesMap()) {
            e.x=integer(row["x"],0,rules_.width-1);e.y=integer(row["y"],0,rules_.height-1);
            if (e.detail.empty() || (e.kind==K::Existing && (!baseline || !history_.partial || e.turn!=history_.start)))
                throw std::runtime_error("Invalid historical city");
        }
        baseline=baseline && e.kind==K::Existing;
        if ((e.kind==K::Discovery && rules_.technology(e.detail)<0) ||
            (e.kind==K::Government && rules_.government(e.detail)<0) ||
            (e.kind==K::FirstUnit && (!producedTypes_.count(e.detail) || (!firstUnits.insert(e.detail).second && !dos))) ||
            (e.kind==K::Wonder && (rules_.building(e.detail)<0 || rules_.buildings[size_t(rules_.building(e.detail))].category!="wonder")) ||
            ((e.kind==K::Peace || e.kind==K::War || (e.kind==K::Elimination && !e.detail.empty())) && rules_.civilization(e.detail)<0))
            throw std::runtime_error("Invalid historical event subject");
        if (e.kind==K::Census) {
            e.cities=counter(row["cities"]);
            if (!row.contains("population")) throw std::runtime_error("Missing historical population");
            if (!row["population"].isNull()) e.population=counter(row["population"]);
        }
        if (e.kind==K::Standings) {
            if (!row["order"].isArray() || !row["order"].size()) throw std::runtime_error("Missing historical standings");
            std::set<std::string> seen;
            for (const auto& nation:row["order"].array) {
                if (rules_.civilization(cleanText(nation))<0 || !seen.insert(nation.str).second) throw std::runtime_error("Invalid historical standings");
                e.standings.push_back(nation.str);
            }
        }
        history_.events.push_back(std::move(e));
    }
}

ReplayStyle::ReplayStyle(const J& c):quickMs(integer(c["quick_ms"],1,60000)),completeMs(integer(c["complete_ms"],1,60000)),
    radius(integer(c["radius"],1,100)),ocean(integer(c["ocean"],0,255)),land(integer(c["land"],0,255)),
    city(integer(c["city"],0,255)),whiteCity(integer(c["white_city"],0,255)),menuAccess(c["game_menu"].asBool()),
    initialYear(integer(c["initial_year"],-1000000,0)) {
    if (c["game_menu"].type!=J::Type::Bool || !c["colors"].isArray() || c["colors"].size()<2 ||
        !c["calendar"].isArray() || !c["calendar"].size() || !c["wonders_with_article"].isArray())
        throw std::runtime_error("Invalid replay configuration");
    for (const auto& v:c["colors"].array) colors.push_back(integer(v,0,255));
    for (const auto& id:c["wonders_with_article"].array) wondersWithArticle.push_back(cleanText(id));
    int last=0;
    for (const auto& pair:c["calendar"].array) {
        if (!pair.isArray() || pair.size()!=2) throw std::runtime_error("Invalid replay calendar segment");
        last=integer(pair.at(0),last+1,1000000);calendar.emplace_back(last,integer(pair.at(1),1,1000000));
    }
}
std::string ReplayStyle::date(uint64_t turn,const scrp::Localization& locale,bool compact) const {
    int64_t year=initialYear;
    uint64_t previous=0;
    for (const auto& [end,step]:calendar) {
        const auto through=std::min(turn,uint64_t(end));
        year+=int64_t(through-previous)*step;previous=through;
        if (through==turn) break;
    }
    const auto remaining=turn-previous;
    const bool bc=year<0 && remaining<uint64_t(-year);
    const auto value=year<0 ? std::to_string(bc ? uint64_t(-year)-remaining : remaining-uint64_t(-year))
                            : decimalSum(remaining,uint64_t(year));
    const auto key=compact ? (bc ? "graph.bc" : "graph.ad") : (bc ? "replay.bc" : "replay.ad");
    return locale.text(key,{{"year",value}});
}

ReplayMap::ReplayMap(const Game& game,const ReplayStyle& style,const std::vector<size_t>& originalRegions)
    :width_(game.rules().width),height_(game.rules().height),style_(style) {
    std::vector<int> terrain;
    const bool cached=originalRegions.size()==game.tiles().size();
    if (!cached) terrain.reserve(game.tiles().size());
    pixels_.reserve(game.tiles().size());land_.reserve(game.tiles().size());
    for (const auto& tile:game.tiles()) {
        if (!cached) terrain.push_back(tile.terrain);
        land_.push_back(game.rules().terrains.at(size_t(tile.terrain)).land);
        pixels_.push_back(uint8_t(land_.back() ? style.land : style.ocean));
    }
    regions_=cached ? originalRegions : worldRegions(game.rules(),terrain);
}
void ReplayMap::apply(const HistoryEvent& e) {
    if (!e.changesMap()) return;
    auto site=std::find_if(sites_.begin(),sites_.end(),[&](const Site& s){return s.slot && s.x==e.x && s.y==e.y;});
    if (e.kind==K::Destroy) {if (site!=sites_.end()) site->slot=0;}
    else {
        if (site==sites_.end()) site=std::find_if(sites_.begin(),sites_.end(),[](const Site& s){return !s.slot;});
        if (site==sites_.end()) sites_.push_back({e.x,e.y,e.slot});
        else *site={e.x,e.y,e.slot};
    }
    const int r=style_.radius;
    // The DOS redraw rectangle is clipped, with exclusive right and bottom edges.
    for (int y=std::max(2,e.y-r);y<std::min<int64_t>(height_-1,int64_t(e.y)+r);++y)
        for (int x=std::max(0,e.x-r);x<std::min<int64_t>(width_,int64_t(e.x)+r);++x) {
            const size_t p=size_t(y)*width_+x;
            if (!land_[p]) continue;
            const Site* nearest=nullptr;int best=r+1;
            for (const auto& s:sites_) if (s.slot) {
                const int delta=std::abs(x-s.x),dx=std::min(delta,width_-delta),dy=std::abs(y-s.y);
                if (dx>r || dy>r) continue;
                const int distance=std::max(dx,dy)+std::min(dx,dy)/2;
                if (distance<best) {best=distance;nearest=&s;}
            }
            int color=style_.land;
            if (nearest && regions_[size_t(nearest->y)*width_+nearest->x]==regions_[p]) {
                const size_t slot=size_t(nearest->slot);
                color=best ? style_.colors[1+(slot-1)%(style_.colors.size()-1)] : (slot==1 ? style_.whiteCity : style_.city);
            }
            pixels_[p]=uint8_t(color);
        }
}

std::string replayLine(const HistoryEvent& e,const ReplayStyle& style,const Game& game,const scrp::Localization& locale) {
    auto name=[&](const char* type,const std::string& id,const std::string& fallback) {
        const auto key=std::string(type)+"."+id,value=locale.text(key);return value==key ? fallback : value;
    };
    const auto& rules=game.rules();
    auto nation=[&](const std::string& id) {return name("civilization",id,rules.civilizations.at(size_t(rules.civilization(id))).name);};
    std::string detail=e.detail,key=std::string("replay.")+names.at(size_t(e.kind));
    if (e.kind==K::Discovery) detail=name("technology",detail,rules.technologies.at(size_t(rules.technology(detail))).name);
    if (e.kind==K::FirstUnit) detail=name("unit",detail,rules.units.at(size_t(rules.unit(detail))).name);
    if (e.kind==K::Government) detail=name("government",detail,rules.governments.at(size_t(rules.government(detail))).name);
    if (e.kind==K::Wonder) {
        if (std::find(style.wondersWithArticle.begin(),style.wondersWithArticle.end(),detail)!=style.wondersWithArticle.end())
            key="replay.wonder_article";
        detail=name("building",detail,rules.buildings.at(size_t(rules.building(detail))).name);
    }
    std::string subject=nation(e.nation);
    if (e.kind==K::Elimination) subject=name("civilization_adjective",e.nation,subject);
    if (e.kind==K::Elimination && detail.empty()) key="replay.collapse";
    else if (e.kind==K::Peace || e.kind==K::War || e.kind==K::Elimination) detail=nation(detail);
    if (e.kind==K::Standings) {
        std::string order;
        for (size_t i=0;i<e.standings.size();++i) {
            if (i) order+=' ';
            order+=locale.text("replay.rank",{{"rank",std::to_string(i+1)},{"nation",nation(e.standings[i])}});
        }
        return locale.text("replay.standings",{{"order",order}});
    }
    auto line=locale.text("replay.line",{{"date",style.date(e.turn,locale)},{"event",locale.text(key,{{"nation",subject},{"detail",detail},
        {"cities",std::to_string(e.cities)},{"population",e.population ? std::to_string(*e.population) : locale.text("replay.unavailable")}})}});
    if (e.nation==game.civilization() && e.kind!=K::Destroy)
        for (char& c:line) if (c>='a' && c<='z') c=char(c-'a'+'A');
    return line;
}

std::string replayReport(const Game& game,const ReplayStyle& style,const scrp::Localization& locale) {
    const int w=game.rules().width,h=game.rules().height;
    std::map<std::pair<int,int>,std::string> places;
    for (const auto& e:game.history().events) if (e.changesMap()) places[{e.y,e.x}]=e.detail;
    for (const auto& c:game.cities()) places[{c.y,c.x}]=c.name;
    std::string report;
    for (int y=0;y<h;++y) {
        std::vector<std::string> row(size_t(w)," ");
        for (int x=0;x<w;++x) if (game.rules().terrains.at(size_t(game.tile(x,y)->terrain)).land) row[size_t(x)]=".";
        for (auto it=places.lower_bound({y,0});it!=places.end() && it->first.first==y;++it) {
            int x=it->first.second;
            row[size_t(x)]=game.cityAt(x,y) ? "*" : "+";
            ++x;
            size_t pos=0;uint32_t code;
            while (x<w && pos<it->second.size()) {
                const auto begin=pos;if (!scrp::Utf8::next(it->second,pos,code)) break;
                row[size_t(x++)]=it->second.substr(begin,pos-begin);
            }
        }
        for (const auto& cell:row) report+=cell;
        report+="\r\n";
    }
    if (game.history().partial) report+=locale.text("replay.baseline",{{"date",style.date(game.history().start,locale)}})+"\r\n";
    for (const auto& e:game.history().events) if (e.visible() || e.kind==K::Standings)
        report+=replayLine(e,style,game,locale)+"\r\n";
    return report;
}
}
