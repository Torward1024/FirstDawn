#include "Game.h"
#include "HallOfFame.h"
#include "core/civ1/DosSave.h"
#include "core/civ1/PicDecoder.h"
#include "scrp/Config.h"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace firstdawn {
namespace {
constexpr int width=80,height=50,citySlots=128,unitSlots=128;
void check(bool valid,const std::string& message) {
    if (!valid) throw std::runtime_error("DOS save: "+message);
}
bool onMap(int x,int y) {return x>=0 && x<width && y>=0 && y<height;}
int signedByte(uint8_t value) {return value<128 ? value : int(value)-256;}
uint8_t improvements(unsigned flags) {
    return uint8_t(((flags&8)>>3) | (flags&6) | ((flags&64)>>3) | (flags&48));
}
std::string cityName(const std::vector<uint8_t>& bytes,int slot) {
    auto name=civ1::dosName(bytes.data()+0x6970 + 13*slot,13);
    while (!name.empty() && name.back()==' ') name.pop_back();
    return name;
}
}

class DosCampaignReader {
    Game& g;
    const std::vector<uint8_t>& bytes;
    const scrp::IndexedImage& page;
    civ1::DosSaveHeader header;
    std::vector<int> units,buildings,governments;
    std::array<int,16> terrains{};
    std::array<City*,citySlots> towns{};
    std::array<std::string,8> nations{};
    int byte(size_t at) const {return bytes.at(at);}
    int word(size_t at) const {return byte(at)+256*byte(at+1);}
    int integer(size_t at) const {const int n=word(at);return n<32768 ? n : n-65536;}
    uint32_t dword(size_t at) const {return uint32_t(word(at)) | (uint32_t(word(at+2))<<16);}
    int owner(int slot) const {
        check(slot>=0 && slot<8,"invalid civilization slot");
        return slot==header.human ? 0 : slot ? slot : g.barbarianOwner();
    }
    int pixel(int x,int y) const {return page.pixels[size_t(y)*page.width+x];}
    int tileFlags(int x,int y) const {return pixel(x,y+100) | (pixel(x,y+150)<<4);}
    const std::string& tech(int slot) const {
        const auto& order=g.rules_.research.offerOrder;
        check(slot>=0 && size_t(slot)<order.size() && order[slot]>=0,"unknown advance");
        return g.rules_.technologies.at(size_t(order[slot])).id;
    }
    const std::string& building(int slot) const {
        check(slot>=1 && size_t(slot)<=buildings.size(),"unknown improvement");
        return g.rules_.buildings.at(size_t(buildings[size_t(slot-1)])).id;
    }
    void loadCatalog();
    void world();
    void players();
    void cities();
    void armies();
    void diplomacy();
    void spaceAndPower();
    void replay();
public:
    DosCampaignReader(Game& game,const std::vector<uint8_t>& state,const scrp::IndexedImage& image)
        :g(game),bytes(state),page(image),header(civ1::dosSaveHeader(state)) {}
    void read();
};

void DosCampaignReader::loadCatalog() {
    scrp::JsonValue catalog,earth;
    std::string error;
    if (!scrp::loadConfig("data/dos_saves.json",catalog,&error) || !scrp::loadConfig("data/earth.json",earth,&error))
        throw std::runtime_error(error);
    const auto& rules=g.rules_;
    auto ids=[&](const char* name,size_t count,auto lookup) {
        std::vector<int> values;
        const auto& list=catalog[name];check(list.isArray() && list.size()==count,std::string("invalid binding for ")+name);
        for (const auto& v:list.array) {
            int id=(rules.*lookup)(v.str);check(id>=0,"unknown catalog ID "+v.str);values.push_back(id);
        }
        return values;
    };
    units=ids("units",28,&Rules::unit);buildings=ids("buildings",45,&Rules::building);
    governments=ids("governments",6,&Rules::government);
    check(earth["terrain_by_color"].size()==terrains.size() && rules.research.offerOrder.size()==72 &&
          rules.competition.slots.size()==7 && rules.economy.workerScan.size()==20,"incompatible classic rules");
    for (size_t i=0;i<terrains.size();++i) terrains[i]=rules.terrain(earth["terrain_by_color"].at(i).asString());
}

void DosCampaignReader::world() {
    check(page.width==320 && page.height==200 && page.valid(),"map page must be 320 by 200");
    check(Limits::allows(g.limits_.mapWidth,width) && Limits::allows(g.limits_.mapHeight,height) &&
          Limits::allows(g.limits_.mapTiles,width*height),"map exceeds configured limits");
    g.rules_.width=width;g.rules_.height=height;
    g.worldSettings_=g.rules_.generation.defaults;
    g.worldSettings_.width=width;g.worldSettings_.height=height;
    g.tiles_.resize(width*height);
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        const size_t index=size_t(y)*width+x;
        auto& t=g.tiles_[index];
        const int color=pixel(x,y);
        check(color<16 && terrains[color]>=0,"unknown terrain at "+std::to_string(x)+","+std::to_string(y));
        t.terrain=terrains[color];
        const int flags=tileFlags(x,y);
        t.road=flags&8;t.irrigation=flags&2;t.mine=flags&4;t.railroad=flags&16;
        t.fortress=flags&32;t.pollution=flags&64;t.alternateRiver=(flags&128) && t.terrain==g.rules_.terrain("river");
        t.lastSeenImprovements=improvements(tileFlags(x+width,y));
        const int occupant=pixel(x+2*width,y);
        if (occupant) t.landClaim=owner(occupant&7);
        const int explored=byte(0x56c0 + x*height+y);
        t.explored=explored&(1<<header.human);
        for (const auto& p:g.participants_) if (p.owner && (header.alive&explored&(1<<p.slot))) g.rivalExploration_[p.owner].insert(index);
        if (g.rules_.huts.enabled && !(explored&1) && g.rules_.terrains[t.terrain].land && worldHut(g.seed_,x,y,height)) {
            g.huts_.insert(index);
            if ((pixel(x+width,y)&7)<g.rules_.huts.minimumQuality) g.reducedHutSites_.insert(index);
        }
    }
}

void DosCampaignReader::players() {
    g.dosTribeFlags_=word(0x93de)&255;
    g.barbarianSlotActive_=(header.alive&1)!=0;
    for (int slot=1;slot<8;++slot) {
        int tribe=integer(0x778 + slot*2);
        if (tribe==-1 && !(header.alive&(1<<slot))) continue;
        check((tribe>=1 && tribe<=7) || (tribe>=9 && tribe<=15),"invalid tribe identity");
        nations[slot]=g.rules_.competition.slots[(tribe&7)-1][tribe>=8];
        const int id=owner(slot);
        check((tribe&7)==slot,"tribe in an incompatible color slot");
        g.participants_.push_back({id,slot,0,0,nations[slot]});
        if (!(header.alive&(1<<slot))) continue;
        if (id && g.rules_.rivalMissions.enabled && g.rules_.rivalMissions.settlementSitePriority) {
            const int limit=g.rules_.rivalMissions.settlementSiteLimit;
            for (int i=0;i<16 && (!limit || i<limit);++i) {
                const size_t offset=16*slot+i;
                const int role=byte(0x6660+offset);
                if (!byte(0x66e0+offset)) continue;
                check(role==0 || role==255,"invalid remembered settlement role");
                auto& sites=g.settlementSites_[id];sites.resize(size_t(i)+1);
                if (role==255) {sites[i]={Game::SettlementSite::Cleared};continue;}
                const int x=byte(0x6760+offset),y=byte(0x67e0+offset);
                check(onMap(x,y),"invalid remembered settlement site");
                sites[i]={Game::SettlementSite::Active,x,y};
            }
        }
        const int government=word(0x538 + 2*slot),tax=integer(0x738 + 2*slot),science=integer(0x8bb0 + 2*slot);
        check(government<int(governments.size()) && tax>=0 && science>=0 && tax+science<=10,"invalid economy");
        const auto& gov=g.rules_.governments[governments[government]].id;
        const std::array<int,3> rates{10-tax-science,tax,science};
        auto& known=id ? g.foreignKnowledge_[id] : g.known_;
        int discovered=integer(0x4d8 + 2*slot);
        check(discovered>=0,"invalid discovery count");
        for (int t=0;t<67;++t) if (word(0x4e8 + 10*slot+2*(t/16))&(1<<(t%16))) {
            const auto& name=tech(t);known.insert(name);
            const int source=signedByte(bytes[0x885e + slot*72+t]);
            if (source>=-2 && source<8 && source!=-1)
                g.technologySources_[id][name]=source==0 ? Game::Independent : source==-2 ? Game::GreatLibrary : owner(source);
        }
        const unsigned future=id ? unsigned(std::max(0,discovered-int(known.size())-int(g.rules_.research.initialCount))) : word(0x8bac);
        const int difference=discovered-int(known.size())-int(future)-int(g.rules_.research.initialCount);
        if (difference) g.dosResearchAdjustment_[id]=difference;
        if (future) known.insert(tech(71));
        if (!id) {
            g.civilization_=nations[slot];g.leader_=header.leader;
            g.tribeName_=header.tribe;g.government_=gov;g.tradeRates_=rates;
            g.research_=word(0x148 + 2*slot);g.money_=word(0x138 + 2*slot);g.roundTreasury_=g.money_;
            g.futureTechnologies_=future;
        } else {
            g.foreignEconomies_[id]={gov,rates,government==0 && bool(word(0x648 + 16*slot)&4)};
            g.foreignResearch_[id]={unsigned(word(0x148 + 2*slot)),future};
            g.foreignTreasuries_[id]=word(0x138 + 2*slot);
        }
        for (int t=0;t<28;++t) if (int n=word(0x869e + 2*(28*slot+t))) g.combatLosses_[{id,units[t]}]=unsigned(n);
    }
    g.competition_=1+integer(0x93bc);
    check(g.competition_>=1 && g.competition_<=7,"invalid initial opponent count");
    for (size_t t=0;t<g.rules_.research.offerOrder.size();++t) {
        const int discoverer=word(0x6860+2*t)&7;
        if (discoverer && g.rules_.research.offerOrder[t]>=0)
            g.discoveryOrigins_[tech(int(t))]=owner(discoverer);
    }
    if (header.research>=0) g.researchTarget_=tech(header.research);
    const int meridian=integer(0x768 + 2*header.human);
    if (meridian>=0 && meridian<width) g.mapMeridian_=meridian;
}

void DosCampaignReader::cities() {
    g.cities_.reserve(citySlots);
    for (int slot=0;slot<citySlots;++slot) {
        const size_t at=0x1508 + 28*slot;
        const int status=byte(at+6);
        if (status==255) continue;
        City c;
        c.id=++g.nextId_;c.planningSlot=slot;c.x=byte(at+4);c.y=byte(at+5);c.owner=owner(byte(at+11));
        c.name=cityName(bytes,byte(at+22));c.population=byte(at+7);
        check(onMap(c.x,c.y) && c.population && c.population<128 && !c.name.empty() &&
              (g.participant(c.owner) || c.owner==g.barbarianOwner()),"invalid city record");
        check(tileFlags(c.x,c.y)&1,"SVE city missing on companion MAP");
        c.lastSeenPopulation=byte(at+8);c.lastLocalTrade=byte(at+10);
        const int food=integer(at+12);
        c.food=std::max(0,food);c.foodDeficit=std::max(0,-food);c.shields=word(at+14);
        c.disorderTurns=status&1;c.autoProduction=status&16;c.technologyStolen=status&32;c.celebrating=status&64;
        if (status&128) {c.hasSoldBuilding=true;c.soldTurn=g.turn_;}
        const auto mask=dword(at);
        for (int b=0;b<21;++b) if (mask&(1u<<b)) c.buildings.insert(building(b+1));
        c.walls=c.buildings.count("city_walls");
        if (!c.owner && c.buildings.count("palace")) g.capital_=c.id;
        int product=signedByte(bytes[at+9]);
        check(product<28 && product>=-45,"unknown production");
        c.production=product>=0 ? g.rules_.units[units[product]].id : building(-product);
        c.inheritedProduction=c.owner && c.production=="palace";
        const auto workers=dword(at+16);
        for (size_t i=0;i<20;++i) if (workers&(1u<<i)) {
            auto [dx,dy]=g.rules_.economy.workerScan[i];c.workers.emplace_back(g.wrap(c.x+dx),c.y+dy);
        }
        check(c.workers.size()<=c.population,"too many working citizens");
        const auto specialists=c.population-c.workers.size();
        c.manualWorkers=specialists>0;
        for (size_t i=0;i<specialists;++i) {
            const int role=i>=8 ? 1 : (word(at+20)>>(2*i))&3;
            if (role==1 || role==2) c.specialistRoles[i]=role==1 ? Specialist::Taxman : Specialist::Scientist;
        }
        g.cities_.push_back(std::move(c));towns[slot]=&g.cities_.back();
    }
    for (int slot=0;slot<citySlots;++slot) if (auto* c=towns[slot]) {
        for (int j=0;j<3;++j) {
            int target=byte(0x1508 + 28*slot+23+j);if (target==255) continue;
            check(target<citySlots && towns[target],"unknown trade route");c->tradeRoutes.push_back(towns[target]->id);
        }
    }
    for (int wonder=1;wonder<=21;++wonder) {
        int slot=integer(0x8672 + 2*wonder);
        if (slot==-1) continue;
        const auto& id=building(wonder+24);g.builtWonders_.insert(id);
        if (slot>=0) {check(slot<citySlots && towns[slot],"invalid wonder city");towns[slot]->buildings.insert(id);}
    }
    for (auto& p:g.participants_) {
        auto city=std::find_if(g.cities_.begin(),g.cities_.end(),[&](const City& c){return c.owner==p.owner && c.buildings.count("palace");});
        if (city==g.cities_.end()) city=std::find_if(g.cities_.begin(),g.cities_.end(),[&](const City& c){return c.owner==p.owner;});
        if (city!=g.cities_.end()) {p.x=city->x;p.y=city->y;}
    }
}

void DosCampaignReader::armies() {
    // Reserve pointers before linking circular stacks. The last DOS slot is pathfinding scratch.
    g.units_.reserve(8*unitSlots+2*citySlots);
    std::map<std::tuple<int,int,int>,std::vector<std::pair<Unit*,int>>> stacks;
    for (int civ=0;civ<8;++civ) for (int slot=0;slot<127;++slot) {
        const size_t at=0x26c0 + (unitSlots*civ+slot)*12;
        int kind=byte(at+3);if (kind==255) continue;
        const int status=byte(at);
        Unit u;u.owner=owner(civ);u.id=++g.nextId_;u.rosterSlot=slot;u.x=byte(at+1);u.y=byte(at+2);
        check(onMap(u.x,u.y) && kind<28 && (!civ || g.participant(u.owner)),"invalid unit record");
        u.type=units[kind];const auto& spec=g.rules_.units[u.type];
        u.moves=std::max(0,signedByte(bytes[at+4]));u.veteran=status&32;
        const int direction=byte(at+8);
        if (u.owner && direction>=1 && direction<=8) {
            if (spec.foundCity) u.settlementHeading=direction-1;
            else if (spec.domain==Domain::Land) u.landHeading=direction-1;
            else if (g.rules_.navalPatrol.enabled && g.rivalWarship(u)) u.patrolHeading=direction-1;
        }
        if (status&8) u.activity=Activity::Fortified;
        else if (status&4) u.activity=Activity::Fortifying;
        else if (status&1) u.activity=Activity::Sentry;
        if (spec.domain==Domain::Air) {
            u.fuel=std::clamp(signedByte(bytes[at+5])+1,0,spec.fuel);
            u.returningToBase=(status&2) && u.activity==Activity::Active && g.fliesSorties(u);
        }
        if (spec.workPerTurn && (status&0xc2)) {
            const int flags=status&0xc2;
            u.work=flags==0x82 ? Work::Pollution : flags==0xc0 ? Work::Fortress :
                flags&0x80 ? Work::Mine : flags&0x40 ? Work::Irrigation :
                g.tile(u.x,u.y)->road ? Work::Railroad : Work::Road;
            u.workTerrain=g.tile(u.x,u.y)->terrain;
            const auto duration=g.workRule(u.work,u.workTerrain).turns;
            // DOS leaves completed rival orders set until the unit's next dispatch.
            if (duration && !g.obsoleteWork(u)) {
                u.workRemaining=duration-std::min(duration-1,uint64_t(byte(at+5)));
                u.activity=Activity::Working;if (!u.owner) u.moves=0;
            } else {u.work=Work::None;u.workTerrain=-1;}
        }
        int destX=signedByte(bytes[at+6]),destY=signedByte(bytes[at+7]);
        if (u.activity==Activity::Active && !u.returningToBase && onMap(destX,destY) && (destX!=u.x || destY!=u.y)) {
            if (!u.owner || spec.ability=="diplomat" || (spec.domain==Domain::Air && spec.attackExhaustsMovement) ||
                (!civ && (u.type==g.rules_.raids.ship[0] || u.type==g.rules_.raids.ship[1]))) u.goTo={{destX,destY}};
            else if (civ && g.rules_.navalPatrol.enabled && g.rivalWarship(u))
                u.patrolStation=std::make_pair(destX,destY);
            else if (civ && spec.domain==Domain::Land && g.rules_.terrains[g.tile(destX,destY)->terrain].land) {
                auto r=g.rules_.rivalSelection.roles.find(spec.id);
                if (r!=g.rules_.rivalSelection.roles.end() && (r->second==1 || r->second==2 ||
                    (r->second==0 && spec.foundCity && g.rules_.rivalMissions.settlementSitePriority))) {
                    u.landTargetX=destX;u.landTargetY=destY;u.landFieldTarget=true;
                    if (r->second==2) u.landTargetOwner=u.owner;
                }
            }
        }
        const int home=byte(at+11);
        if (home<citySlots && towns[home] && towns[home]->owner==u.owner) u.home=towns[home]->id;
        for (const auto& observer:g.participants_) if (observer.owner!=u.owner && (byte(at+9)&(1<<observer.slot))) u.seenBy.insert(observer.owner);
        g.units_.push_back(u);stacks[{civ,u.x,u.y}].emplace_back(&g.units_.back(),signedByte(bytes[at+10]));
    }
    for (auto& [position,members]:stacks) {
        std::map<int,std::pair<Unit*,int>> bySlot;
        for (const auto& member:members) bySlot.emplace(int(member.first->rosterSlot),member);
        auto next=bySlot.begin();size_t order=0;
        std::map<EntityId,int> loads;
        while (!bySlot.empty()) {
            auto [u,link]=next->second;
            u->stackOrder=order++;
            bySlot.erase(next);next=bySlot.find(link);
            if (next==bySlot.end()) next=bySlot.begin();
        }
        for (auto& member:members) {
            auto& u=*member.first;const auto& type=g.rules_.units[u.type];
            const bool sea=!g.rules_.terrains[g.tile(u.x,u.y)->terrain].land;
            if (type.domain!=Domain::Land || !sea) continue;
            auto it=std::find_if(members.begin(),members.end(),[&](const auto& candidate) {
                const Unit& ship=*candidate.first;const auto& spec=g.rules_.units[ship.type];
                return spec.domain==Domain::Sea && !spec.carrier && loads[ship.id]<spec.capacity;
            });
            check(it!=members.end(),"passenger has no ship");u.transport=it->first->id;++loads[u.transport];
            u.goTo.reset();
        }
    }
    for (int city=0;city<citySlots;++city) if (towns[city]) {
        const City& c=*towns[city];
        for (int j=0;j<2;++j) {
            int stored=byte(0x1508 + 28*city+26+j);
            if (stored==255) continue;
            check((stored&~64)<28,"invalid city reserve type");
            Unit u;u.id=++g.nextId_;u.type=units[stored&~64];u.x=c.x;u.y=c.y;u.owner=c.owner;u.home=c.id;
            u.veteran=stored&64;u.activity=Activity::Fortified;u.cityReserve=true;g.addUnit(std::move(u));
        }
    }
    for (auto& p:g.participants_) if (!p.x && !p.y) {
        const auto it=std::find_if(g.units_.begin(),g.units_.end(),[&](const Unit& u){return u.owner==p.owner;});
        if (it!=g.units_.end()) {p.x=it->x;p.y=it->y;}
    }
}

void DosCampaignReader::diplomacy() {
    for (const auto& a:g.participants_) for (const auto& b:g.participants_) {
        if (a.slot==b.slot || !(header.alive&(1<<a.slot)) || !(header.alive&(1<<b.slot))) continue;
        const int flags=word(0x648 + 2*(8*a.slot+b.slot));
        if (flags&0x28) g.hostilities_[{a.owner,b.owner}]={bool(flags&32),bool(flags&8)};
        if (!a.owner) {
            if (flags&64) g.embassies_.insert(b.owner);
            if (flags&128) g.nuclearWarnings_.insert(b.owner);
            const bool contactReview=header.turn%g.rules_.rivalCouncil.contactPeriod==0;
            if ((flags&1) && (!contactReview || (flags&16))) {
                const int met=integer(0x758 + 2*b.slot);
                g.contacts_[b.owner]={uint64_t(std::clamp(met,0,header.turn)),true,uint64_t(std::max(0,met-header.turn))};
            }
        }
        if (a.owner && !b.owner) {
            const int humanFlags=word(0x648+2*(8*b.slot+a.slot));
            const int contact=header.turn%g.rules_.rivalCouncil.contactPeriod || (humanFlags&16) ? humanFlags&1 : 0;
            if ((flags&7)!=((humanFlags&6)|contact)) g.dosRivalTreaties_[a.owner]=flags&0x17;
            if ((flags&0x300) && (flags&2)) g.surpriseAttacks_[a.owner]=bool(flags&0x200);
        }
        if (a.owner>=b.owner) continue;
        if (flags&2) g.peaceTreaties_[{a.owner,b.owner}]=bool(flags&4);
        if (a.owner && (flags&1)) g.pairContacts_[{a.owner,b.owner}]={bool(flags&16)};
    }
}

void DosCampaignReader::spaceAndPower() {
    const int flights=word(0x9172);
    // DOS also uses bit 8 when the player has already visited the Hall of Fame.
    if (flights&0x100) {
        g.continuedAfterLimit_=true;
        const int finalYear=g.rules_.retirement.finalYear(header.difficulty);
        if (g.rules_.retirement.yearLimit && header.year>=finalYear) {
            const int elapsed=header.year-finalYear; // DOS advances one year per turn here.
            if (header.turn>elapsed) g.yearLimitTurn_=header.turn-elapsed;
        }
    }
    for (const auto& p:g.participants_) {
        if (!(header.alive&(1<<p.slot)) || !(flights&((1<<p.slot)|(256<<p.slot)))) continue;
        auto& ship=g.spacecraft_[p.owner];ship.launched=flights&(1<<p.slot);
        for (int x=0;x<15;++x) for (int y=0;y<12;++y) {
            int part=signedByte(bytes[0x8bd2 + (p.slot*15+x)*12+y]);
            if (part==-1) continue;
            check(part>=0 && part<9,"invalid spacecraft part");
            ship.parts[{x,y}]=part;
            if (!p.owner) ++g.spaceship_[part<3 ? 0 : part<5 ? part-2 : part-3];
        }
        int arrival=integer(0x9178 + 2*p.slot);
        if (arrival!=-1) ship.arrival=arrival;
        else if (!ship.parts.empty()) ship.arrival=g.year_+g.shipStatistics(p.owner).flightTenths/10;
        if (ship.launched) ship.departure=integer(0x93ce + 2*p.slot);
    }
    for (int i=1;i<=7;++i) {
        g.powerRankings_.push_back(word(0x728+2*i));
        const int id=owner(i);
        if (g.participant(id)) g.populationCensus_[id]=word(0x708+2*i);
    }
    for (int n=0;n<150 && n<=header.turn/g.rules_.powerStandings.turnsPerSample;++n) {
        auto& values=g.powerHistory_[unsigned(n)];values.assign(bytes.begin()+0xba8 + n*8+1,bytes.begin()+0xba8 + n*8+8);
    }
    for (int i=0;i<12;++i) {
        g.palaceHeights_[i]=integer(0x9188 + 2*i);
        // Garden and brush entries retain a preview coordinate in the DOS style word.
        g.palaceStyles_[i]=i>=1 && i<=7 && g.palaceHeights_[i]>0 ? integer(0x91a0 + 2*i) : 0;
    }
    g.palaceAwards_=word(0x93b8);
    // Loading re-enters the human turn before the map accepts input. Its AD
    // peace tick runs once even though the calendar stays on the saved year.
    g.peaceTurns_=uint16_t(word(0x93ba)+(header.year>0));
    g.climatePressure_=word(0x8aa0);g.warmingEvents_=word(0x8aa2);g.nextHistorianTurn_=word(0x8bc0);
}

void DosCampaignReader::replay() {
    const size_t length=word(0x7670);
    check(length<=4096,"invalid replay length");
    size_t pos=0;
    auto take=[&](){check(pos<length,"truncated historical event");return byte(0x7672 + pos++);};
    int alternate=word(0x93de);
    auto nation=[&](int slot) -> std::string {
        check(slot>=0 && slot<8,"invalid historical civilization");
        if (!slot) return "barbarians";
        if (slot==header.human) return g.civilization_;
        return g.rules_.competition.slots[slot-1][bool(alternate&(1<<slot))];
    };
    std::map<std::pair<int,int>,int> pastCities;
    while (pos<length) {
        const int tag=take(),type=tag>>4,turn=(tag&15)*256+take();
        check(turn<=header.turn,"replay extends beyond the current turn");
        using K=HistoryKind;
        int slot=header.human;
        HistoryEvent event(K::Found,unsigned(turn));
        if (type==1 || type==9) {
            slot=take();const auto name=take();event.x=take();event.y=take();
            check(onMap(event.x,event.y),"invalid historical city position");
            event.detail=cityName(bytes,name);
            const auto at=std::make_pair(event.x,event.y);
            if (slot==255) {event.kind=K::Destroy;slot=pastCities[at];pastCities.erase(at);}
            else {event.kind=type==1 ? K::Found : K::Capture;pastCities[at]=slot;}
            // DOS name-pool entries are allocated in groups of sixteen, including the common pools.
            const auto& order=g.rules_.economy.nationNameOrder;
            if (size_t(name/16)<order.size()) g.allocatedNameSlots_.insert(order[name/16]+"/"+std::to_string(name%16));
            else g.allocatedNameSlots_.insert("common/"+std::to_string(name-16*int(order.size())));
        } else if (type==2 || type==3) {
            const int pair=take();slot=pair>>4;event.kind=type==2 ? K::War : K::Peace;event.detail=nation(pair&15);
        } else if (type==5 || type==6 || type==8 || type==10) {
            slot=take();int id=take();
            if (type==5) {event.kind=K::Discovery;event.detail=tech(id);}
            else if (type==6) {
                check(id<int(units.size()),"invalid historical unit");
                event.kind=K::FirstUnit;event.detail=g.rules_.units[units[id]].id;
                g.producedTypes_.insert(event.detail);
            } else if (type==8) {
                check(id<int(governments.size()),"invalid historical government");
                event.kind=K::Government;event.detail=g.rules_.governments[governments[id]].id;
            } else {event.kind=K::Wonder;event.detail=building(id+24);}
        } else if (type==11) {
            event.kind=K::Census;event.cities=take();
            const int high=take();event.population=uint64_t(high*256+take())*g.rules_.economy.populationPerStep;
        } else if (type==12) {
            event.kind=K::Standings;
            for (int i=0;i<4;++i) {const int pair=take();for (int who:{pair>>4,pair&15}) if (who) event.standings.push_back(nation(who));}
            if (event.standings.empty()) continue;
        } else if (type==13) {
            slot=take();const int captor=take();
            event.kind=K::Elimination;if (captor) event.detail=nation(captor);
        } else throw std::runtime_error("DOS save: unknown replay event "+std::to_string(type));
        event.slot=slot;event.nation=nation(slot);g.history_.events.push_back(std::move(event));
        if (type==13) alternate^=1<<slot;
    }
    g.history_.dosEntries=g.history_.events.size();
    for (const auto& p:g.participants_) if (!(header.alive&(1<<p.slot))) {
        auto loss=std::find_if(g.history_.events.rbegin(),g.history_.events.rend(),[&](const HistoryEvent& e){
            return e.kind==HistoryKind::Elimination && e.slot==p.slot;
        });
        // A full replay buffer can omit the fall. The alive mask remains authoritative.
        g.eliminations_.push_back({p.owner,-1,loss==g.history_.events.rend() ? 0 : loss->turn,"dos",0});
    }
    std::stable_sort(g.eliminations_.begin(),g.eliminations_.end(),[](const auto& a,const auto& b){return a.turn<b.turn;});
}

void DosCampaignReader::read() {
    loadCatalog();g.turn_=header.turn;g.year_=header.year;g.seed_=header.seed;g.difficulty_=header.difficulty;
    // The file saves the map seed, but not the C library random stream. DOS resumes with a fresh stream.
    g.randomCounter_=header.seed;g.campaignTurns_=true;g.nextId_=0;
    players();world();cities();armies();diplomacy();spaceAndPower();replay();
    auto& troops=g.dosTroopCensus_.emplace();
    auto& power=g.dosMilitaryPower_.emplace();
    for (size_t slot=0;slot<troops.size();++slot) {
        troops[slot]=word(0x6d8+2*slot);
        power[slot]=word(0x718+2*slot);
    }
    // Both the advisor and the rival production chooser use these signed running tallies.
    for (int slot=0;slot<8;++slot) {
        const int id=owner(slot);
        if (slot && !g.participant(id)) continue;
        const auto roster=g.reportedActiveForces(id);
        for (int t=0;t<28;++t) {
            const int delta=integer(0x158+2*(28*slot+t))-int(roster[size_t(units[t])]);
            if (delta) g.dosForceAdjustment_[{id,units[t]}]=delta;
        }
    }
    g.capDosTurnTreasury(0);
    for (auto& u:g.units_) if (!u.owner && u.activity==Activity::Fortifying && u.moves>0) g.finishFortification(u);
    ++g.nextId_;
    for (auto& c:g.cities_) if (!c.owner) c.inheritedProduction=!g.canProduce(c.id,c.production);
    auto& sites=g.replacementSites_;
    std::map<std::pair<bool,int>,size_t> regions;
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        const int rank=pixel(x,y+height);
        const bool land=g.rules_.terrains[g.tile(x,y)->terrain].land;
        auto [region,added]=regions.emplace(std::make_pair(land,rank),regions.size());
        if (added) {
            sites.dosRanks.push_back(rank);
            sites.siteCounts.push_back(land ? word(0x0b88+2*rank) : 0);
            sites.regionAreas.push_back(word(0x0a88+(land ? 0 : 128)+2*rank));
        }
        sites.region.push_back(region->second);sites.quality.push_back(pixel(x+width,y+height));
    }
    sites.indexNorthRow(g.rules_);
    auto& plans=g.dosRegionPlans_.emplace();
    for (size_t slot=0;slot<plans.size();++slot) for (size_t rank=0;rank<plans[slot].size();++rank) {
        const size_t offset=2*(16*slot+rank);
        const int posture=word(0x548+offset);
        check(posture==0 || posture==1 || posture==2 || posture==5,"invalid regional strategy");
        plans[slot][rank]={posture,word(0x788+offset),word(0x888+offset),word(0x988+offset)};
    }
    g.updateVision();
    // The format has no campaign UUID. Use immutable setup and world planes so
    // two checkpoints of one game share their Hall of Fame entry.
    uint64_t hash=14695981039346656037ULL;
    auto add=[&](uint8_t v){hash=(hash^v)*1099511628211ULL;};
    add(uint8_t(header.human));add(uint8_t(header.difficulty));add(uint8_t(g.competition_));
    for (unsigned char v:header.leader) add(v);
    add(0);
    for (unsigned char v:header.tribe) add(v);
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        add(uint8_t(pixel(x,y+height)));add(uint8_t(pixel(x+width,y+height)));
    }
    std::ostringstream id;id<<std::hex<<std::setfill('0')<<std::setw(16)<<g.seed_<<std::setw(16)<<hash;
    g.fameId_=id.str();
}

bool Game::importDosSave(const std::vector<uint8_t>& state,const std::vector<uint8_t>& map,std::string& error) {
    try {
        civ1::PicImage image;
        if (!civ1::decodePic(map,scrp::diagnosticPalette(),image,error)) return false;
        Game next(rules_,limits_);
        DosCampaignReader(next,state,image.image).read();
        // Use the same model invariants and migration path as a subsequent JSON load.
        if (!next.restore(next.snapshot(),error)) return false;
        *this=std::move(next);error.clear();return true;
    } catch (const std::exception& e) {error=e.what();return false;}
}
}
