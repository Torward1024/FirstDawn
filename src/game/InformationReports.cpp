#include "InformationReports.h"
#include <algorithm>
#include <cctype>

namespace firstdawn {
std::vector<std::string> Game::settlerAdvice(const Unit& u,const scrp::JsonValue& binding) const {
    if (u.owner || !rules_.units.at(size_t(u.type)).foundCity) return {};
    const auto& cell=*tile(u.x,u.y);const auto& t=rules_.terrains.at(size_t(cell.terrain));
    if (replacementSites_.quality.size()==tiles_.size() && t.yield[0]+t.yield[1]>=2) {
        const auto q=replacementSites_.quality[size_t(u.y)*rules_.width+u.x];
        bool best=q>=binding["site_quality"].asInt();
        for (const auto& [dx,dy]:rules_.rivalOpening.directions) {
            const auto* near=tile(u.x+dx,u.y+dy);
            if (near && replacementSites_.quality[size_t(near-tiles_.data())]>q) best=false;
        }
        if (best) return {"BUILDCITY"};
    }
    const auto* c=nearestCityBySlot(u.x,u.y);
    if (!c || c->owner || mapDistance(c->x,c->y,u.x,u.y)!=1) return {};
    std::vector<std::string> notes;
    if (t.id==binding["mine"].str && !cell.mine && !cell.irrigation) notes.push_back("MINING");
    if (t.id==binding["irrigate"].str && !cell.mine && !cell.irrigation && irrigationWater(u.x,u.y)) notes.push_back("IRRIGATE");
    else if (t.movement==1 && !cell.road && t.id!=binding["no_road"].str &&
        std::count_if(units_.begin(),units_.end(),[&](const Unit& unit){return !unit.owner && rules_.units[size_t(unit.type)].foundCity;})<2)
        notes.push_back("ROAD");
    return notes;
}

const char* reportName(ReportPage page) {
    switch (page) {
    case ReportPage::Cities:return "city_status";
    case ReportPage::Military:return "military";
    case ReportPage::Losses:return "losses";
    case ReportPage::Attitude:return "attitude";
    case ReportPage::Trade:return "trade";
    case ReportPage::Science:return "science";
    case ReportPage::Intelligence:return "intelligence";
    case ReportPage::Wonders:return "wonders";
    case ReportPage::TopCities:return "top_cities";
    case ReportPage::Score:return "score";
    case ReportPage::WorldMap:return "world_map";
    case ReportPage::Demographics:return "demographics";
    case ReportPage::Spaceships:return "spaceships";
    case ReportPage::Power:return "power";
    default:return "";
    }
}

std::vector<size_t> reportCities(const Game& game,bool domestic) {
    const auto& towns=game.cities();
    std::vector<size_t> slots;
    for (size_t i=0;i<towns.size();++i) if (!domestic || !towns[i].owner) slots.push_back(i);
    std::stable_sort(slots.begin(),slots.end(),[&](size_t a,size_t b){return towns[a].planningSlot<towns[b].planningSlot;});
    return slots;
}

const City* findKnownCity(const Game& game,const std::string& prefix) {
    if (prefix.empty()) return nullptr;
    auto starts=[&](const std::string& s){return s.size()>=prefix.size() &&
        std::equal(prefix.begin(),prefix.end(),s.begin(),[](unsigned char a,unsigned char b){return std::tolower(a)==std::tolower(b);});};
    const City* found=nullptr;
    size_t best=SIZE_MAX;
    // Stock names occupy the civilization name banks before custom names.
    std::map<std::string,size_t> names;
    for (const auto& civ:game.rules().civilizations) for (const auto& name:civ.cityNames) names.emplace(name,names.size());
    for (size_t i:reportCities(game,false)) {
        const auto& c=game.cities()[i];
        if (!starts(c.name)) continue;
        const auto at=names.find(c.name);
        const auto order=at==names.end() ? names.size() : at->second;
        if (!found || order<best) {found=&c;best=order;}
    }
    return found && (!found->owner || game.exploredBy(0,found->x,found->y)) ? found : nullptr;
}

namespace {
int64_t count(uint64_t n) {return int64_t(std::min(n,uint64_t(INT64_MAX)));}
int64_t plus(int64_t a,int64_t b) {
    if (b>0 && a>INT64_MAX-b) return INT64_MAX;
    if (b<0 && a<INT64_MIN-b) return INT64_MIN;
    return a+b;
}
int64_t times(int64_t n,int64_t positive) {
    if (positive && n>INT64_MAX/positive) return INT64_MAX;
    if (positive && n<INT64_MIN/positive) return INT64_MIN;
    return n*positive;
}
}

std::vector<size_t> leadingCities(const Game& game,const std::vector<CityOutput>& outputs) {
    auto slots=reportCities(game,false);
    std::vector<int64_t> scores(outputs.size());
    for (auto i:slots) {
        const auto& c=game.cities()[i];const auto& out=outputs[i];
        scores[i]=plus(count(c.population)-count(out.unhappy),count(out.happy));
        for (const auto& id:c.buildings) {
            const int b=game.rules().building(id);
            if (b>=0 && game.rules().buildings[size_t(b)].category=="wonder") scores[i]=plus(scores[i],10);
        }
    }
    std::stable_sort(slots.begin(),slots.end(),[&](size_t a,size_t b){return scores[a]>scores[b];});
    if (slots.size()>5) slots.resize(5);
    return slots;
}

std::array<Demographic,13> demographics(const Game& game,const std::vector<CityOutput>& outputs,const scrp::JsonValue& binding) {
    struct Totals {int64_t size=1,approval=0,people=0,income=0,shields=0,area=0,schools=0,health=0,smog=0,food=0,units=0,product=0;};
    std::map<int,Totals> all;
    for (size_t i=0;i<outputs.size();++i) {
        const auto& c=game.cities()[i];const auto& o=outputs[i];auto& t=all[c.owner];
        const auto n=count(c.population);
        t.size=plus(t.size,n);t.approval=plus(t.approval,plus(n-count(o.unhappy),count(o.happy)));
        t.people=plus(t.people,n%2 ? times(n,n/2+1) : times(n/2,n+1));
        t.income=plus(t.income,plus(times(count(o.luxuries),2),count(o.taxes)));
        t.food=plus(t.food,plus(count(o.food),-times(n,2)));
        t.shields=plus(t.shields,count(o.shields));t.smog=plus(t.smog,o.pollutionChance);
        t.product=plus(t.product,plus(count(o.food),plus(count(o.shields),count(o.trade))));
        for (const auto& id:binding["health_buildings"].array) if (c.buildings.count(id.str)) t.health=plus(t.health,n);
        for (const auto& id:binding["education_buildings"].array) if (c.buildings.count(id.str)) t.schools=plus(t.schools,n);
    }
    for (const auto& u:game.units()) ++all[u.owner].units;
    const auto& rules=game.rules();
    for (int y=2;y<rules.height-2;++y) for (int x=0;x<rules.width;++x) {
        const auto& cell=game.tiles()[size_t(y)*rules.width+x];
        if (cell.landClaim>=0 && rules.terrains.at(size_t(cell.terrain)).land) ++all[cell.landClaim].area;
    }
    std::vector<std::pair<int,int>> owners;
    for (const auto& p:game.participants()) if (!game.eliminated(p.owner)) owners.emplace_back(p.slot,p.owner);
    if (std::none_of(owners.begin(),owners.end(),[](auto p){return !p.second;})) owners.emplace_back(0,0);
    std::sort(owners.begin(),owners.end());
    std::map<int,std::array<int64_t,13>> values;
    for (auto [slot,owner]:owners) {
        const auto& t=all[owner];const auto size=t.size;
        auto literacy=plus(4,times(t.schools,2)/size);
        for (const auto& id:binding["literacy_advances"].array) if (game.knows(id.str,owner)) literacy*=2;
        auto disease=times(size,50)/plus(size,t.health);
        if (game.knows(binding["medicine"].str,owner)) disease/=2;
        const auto tech=count(game.researchAdvanceCount(owner));
        const auto income=t.income<30000/plus(tech,1) ? times(t.income,tech)/size : times(t.income/size,tech);
        values[owner]={times(t.approval,50)/size,t.people,t.income,t.shields,t.area,std::min<int64_t>(100,literacy),disease,t.smog,
            std::clamp<int64_t>(1500/(disease+20)-times(t.smog,10)/size,20,99),plus(times(t.food,40)/size,20),
            times(t.units,10)/size,income,times(t.product,10)/size};
    }
    std::array<Demographic,13> result{};
    for (size_t i=0;i<result.size();++i) {
        auto& row=result[i];row.value=values.at(0)[i];row.leader=owners.front().second;
        auto rankValue=[&](int owner){auto v=values.at(owner)[i];return i==9 ? v/10 : v;};
        auto better=[&](int64_t a,int64_t b){return i==6 || i==7 ? a<b : a>b;};
        for (auto [slot,owner]:owners) {
            // DOS flips each lower-is-better value in slot order. Until it reaches
            // the player's slot, the player's comparison operand is still positive.
            const bool lower=i==6 || i==7;
            const auto humanSlot=game.participant(0) ? game.participant(0)->slot : 0;
            if (lower && slot<humanSlot ? -rankValue(owner)>rankValue(0) : better(rankValue(owner),rankValue(0))) ++row.rank;
            if (better(rankValue(owner),rankValue(row.leader))) row.leader=owner;
        }
        row.leaderValue=rankValue(row.leader);
    }
    return result;
}
}
