#include "Game.h"
#include "ProductionChoice.h"
#include "Research.h"
#include <algorithm>

namespace firstdawn {
const std::vector<size_t>& Game::councilRegions() const {
    if (!councilRegions_) {
        std::vector<int> terrain;terrain.reserve(tiles_.size());
        for (const auto& cell:tiles_) terrain.push_back(cell.terrain);
        councilRegions_=std::make_shared<const std::vector<size_t>>(worldRegions(rules_,terrain));
    }
    return *councilRegions_;
}
bool Game::hasContact(int first,int second) const {
    if (first==second) return false;
    if (!first || !second) return contacts_.count(first ? first : second)!=0;
    return pairContacts_.count(std::minmax(first,second))!=0;
}

bool Game::grudge(int observer,int other) const {
    auto entry=hostilities_.find({observer,other});
    return entry!=hostilities_.end() && entry->second.grudge;
}
int64_t Game::militaryPower(int owner) const {
    int64_t total=0;
    for (const auto& u:units_) if (u.owner==owner) {
        const auto& type=rules_.units[size_t(u.type)];
        if (type.ability!="nuclear") total+=int64_t(type.attack)+type.defense;
    }
    return total;
}
bool Game::seekWarSupport(int owner) {
    const auto& policy=rules_.rivalCouncil;
    const auto* sender=participant(owner);
    if (!campaignCouncil() || !sender || !owner ||
        turn_%uint64_t(policy.interventionPeriod)!=uint64_t(sender->slot)*policy.interventionSpacing) return false;
    for (int slot=1;slot<=int(rules_.competition.slots.size());++slot) {
        auto entry=hostilities_.find({owner,slot});
        if (entry==hostilities_.end() || !entry->second.battle) continue;
        entry->second.battle=false;
        if (!entry->second.grudge) hostilities_.erase(entry);
        const auto againstHuman=hostilities_.find({owner,0});
        if (!participant(slot) || eliminated(slot) || !atPeace(0,slot) ||
            (againstHuman!=hostilities_.end() && againstHuman->second.battle)) continue;
        const auto power=militaryPower(owner),opponent=militaryPower(slot);
        if (power>=opponent) continue;
        const bool needsAid=power*2<opponent;
        const auto amount=needsAid ? std::clamp<uint64_t>(money(owner)/100,1,10)*50 : 0;
        audience_={owner,false,needsAid ? "aid" : "crusade",amount,slot};
        return true;
    }
    auto human=hostilities_.find({owner,0});
    if (human!=hostilities_.end()) {human->second.battle=false;if (!human->second.grudge) hostilities_.erase(human);}
    return false;
}
int Game::exchangeAdvance(int recipient,int donor,bool weighted) const {
    if (weighted && recipient && participant(recipient)) {
        static const std::set<std::string> empty;
        const auto from=foreignKnowledge_.find(donor),to=foreignKnowledge_.find(recipient);
        const auto& offered=!donor ? known_ : from==foreignKnowledge_.end() ? empty : from->second;
        const auto& known=to==foreignKnowledge_.end() ? empty : to->second;
        const auto bias=rules_.rivalResearch.personalities.at(participant(recipient)->civilization);
        return selectCapturedAdvance(rules_,known,offered,bias);
    }
    for (auto it=rules_.research.offerOrder.rbegin();it!=rules_.research.offerOrder.rend();++it) {
        if (*it<0) continue;
        const auto& advance=rules_.technologies[size_t(*it)];
        if (!advance.repeatable && knows(advance.id,donor) && !knows(advance.id,recipient)) return *it;
    }
    return -1;
}

bool Game::favorsWar(int judge,int other,const std::vector<size_t>& regions) const {
    if (rules_.peaceMeeting.senate.count(government(judge))) return false;
    if (std::any_of(cities_.begin(),cities_.end(),[&](const City& c){return c.owner==other && cityEffect(c,"peace_offer");})) return false;
    struct Forces {ContinentForce own,opponent;};
    std::map<size_t,Forces> areas;
    auto region=[&](int x,int y){return regions.at(size_t(y)*rules_.width+x);};
    uint64_t humanPower=0,ownPower=0,otherPower=0,ownNuclear=0,otherNuclear=0;
    for (const auto& u:units_) {
        if (u.owner && u.owner!=judge && u.owner!=other) continue;
        const auto& spec=rules_.units.at(size_t(u.type));
        if (spec.ability=="nuclear") {
            if (u.owner==judge) ++ownNuclear;
            if (u.owner==other) ++otherNuclear;
            continue;
        }
        const auto strength=uint64_t(spec.attack)+uint64_t(spec.defense);
        if (!u.owner) {humanPower+=strength;continue;}
        const bool own=u.owner==judge;
        (own ? ownPower : otherPower)+=strength;
        if (!rules_.terrains[size_t(tile(u.x,u.y)->terrain)].land) continue;
        auto& f=areas[region(u.x,u.y)];auto& army=own ? f.own : f.opponent;
        army.attack+=spec.attack;army.defense+=spec.defense;
    }
    if (ownNuclear<otherNuclear ||
        (hasContact(judge,0) && !atPeace(judge,0) && otherPower<humanPower) ||
        (hasContact(other,0) && !atPeace(other,0) && ownPower<humanPower)) return false;
    for (const auto& c:cities_) if (c.owner==judge) ++areas[region(c.x,c.y)].own.cities;
    int wars=atPeace(judge,other) ? 1 : 0;
    for (const auto& p:participants_) if (p.owner!=judge && p.owner!=other && hasContact(judge,p.owner) && !atPeace(judge,p.owner)) ++wars;
    const auto& civ=rules_.civilizations.at(size_t(rules_.civilization(participant(judge)->civilization)));
    int64_t attack=0,resistance=1;bool confrontsCity=false;
    for (const auto& area:areas) {
        const auto& a=area.second.own;const auto& b=area.second.opponent;
        if (a.cities && a.attack/2+a.defense<b.attack) return false;
        if (a.attack && b.defense) {
            attack+=a.attack;resistance+=b.attack/2+b.defense;
            if (a.cities) confrontsCity=true;
        }
    }
    const auto ratio=rules_.rivalCouncil.warRatio;
    return !confrontsCity || attack*ratio/resistance>=wars-leaderTraits(civ)[0]+ratio;
}

void Game::setRivalAccord(int first,int second,bool peace) {
    const auto pair=std::minmax(first,second);
    const bool wasPeace=peaceTreaties_.count(pair)!=0;
    if (!first || !second) surpriseAttacks_.erase(first ? first : second);
    if (peace) {
        peaceTreaties_.try_emplace(pair,false);
        for (const auto& key:{std::pair<int,int>{first,second},{second,first}}) {
            auto entry=hostilities_.find(key);
            if (entry!=hostilities_.end()) {entry->second.battle=false;if (!entry->second.grudge) hostilities_.erase(entry);}
        }
    } else peaceTreaties_.erase(pair);
    const auto* firstPlayer=participant(first);const auto* secondPlayer=participant(second);
    if (!firstPlayer || !secondPlayer) return;
    const auto& a=firstPlayer->civilization;const auto& b=secondPlayer->civilization;
    if (peace!=wasPeace) history_.events.push_back(historicalEvent(peace ? HistoryKind::Peace : HistoryKind::War,first,b));
    if (first && second && (embassies_.count(first) || embassies_.count(second)))
        turnEvents_.push_back({peace ? "world.rival_peace" : wasPeace ? "world.rival_cancel" : "world.rival_war",
            {{"civilization",a},{"donor",b}}});
}

void Game::meetRivals(int first,int second) {
    const auto key=std::minmax(first,second);
    const bool fresh=pairContacts_.try_emplace(key).second;
    pairContacts_.at(key).recent=true;
    const auto period=uint64_t(rules_.rivalCouncil.reviewPeriod);
    if (!fresh && (turn_%period+participant(first)->slot+participant(second)->slot)%period) return;
    if (grudge(first,second) || grudge(second,first)) return;
    const auto& regions=councilRegions();
    if (favorsWar(first,second,regions) || favorsWar(second,first,regions)) {
        if (fresh || atPeace(first,second)) setRivalAccord(first,second,false);
        return;
    }
    const int forFirst=exchangeAdvance(first,second),forSecond=exchangeAdvance(second,first);
    if (forFirst>=0 && forSecond>=0) {
        discover(rules_.technologies[size_t(forFirst)].id,first,second);
        discover(rules_.technologies[size_t(forSecond)].id,second,first);
    }
    if (!atPeace(first,second)) setRivalAccord(first,second,true);
}

void Game::launchRivalMissile(const Unit& missile) {
    const int owner=missile.owner;
    if (!nuclearWarnings_.count(owner) || atPeace(owner,0)) return;
    const auto& p=rules_.rivalCouncil;
    int64_t ourPower=0,theirPower=0;size_t reserves=0;bool enemyMissiles=false;
    for (const auto& u:units_) if (!u.owner || u.owner==owner) {
        const auto& spec=rules_.units[size_t(u.type)];
        if (spec.ability=="nuclear") {
            if (u.owner) ++reserves;else enemyMissiles=true;
        } else (u.owner ? ourPower : theirPower)+=int64_t(spec.attack)+spec.defense;
    }
    if (reserves<=size_t(p.missileReserve) || (!grudge(owner,0) && ourPower*3>=theirPower*2 && (enemyMissiles || ourPower>=theirPower*2))) return;
    const City* target=nullptr;int64_t best=p.missileScore;
    for (const auto& c:cities_) {
        if (c.owner || c.population<uint64_t(p.missileCitySize) || cityEffect(c,"nuclear_defense")) continue;
        if (std::none_of(cities_.begin(),cities_.end(),[&](const City& base){return base.owner==owner && mapDistance(base.x,base.y,c.x,c.y)<=p.missileRange;})) continue;
        int64_t score=int64_t(c.population/2);
        for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
            const auto x=wrap(int64_t(c.x)+dx),y=c.y+dy;
            const auto* town=cityAt(x,y);const auto* stack=stackHeadAt(x,y);
            if (town || stack) {
                const int occupant=town ? town->owner : stack->owner;
                score+=!occupant ? 1 : occupant==owner ? -2 : -99;
            }
        }
        if (score<best || (score==best && target && target->planningSlot<c.planningSlot)) continue;
        best=score;target=&c;
    }
    if (!target) return;
    for (const auto& [dx,dy]:rules_.rivalOpening.directions) {
        const auto x=wrap(int64_t(target->x)+dx),y=target->y+dy;
        if (!tile(x,y) || cityAt(x,y) || stackHeadAt(x,y)) continue;
        const auto id=missile.id;
        enterStack(*editableUnit(id),x,y);
        std::string message;moveWithReplay(id,-dx,-dy,message);
        return;
    }
}

void Game::reviewContacts(int owner) {
    auto surprise=surpriseAttacks_.find(owner);
    if (surprise!=surpriseAttacks_.end() && !surprise->second && !random(rules_.rivalCouncil.surpriseRange)) surprise->second=true;
    if (turn_%uint64_t(rules_.rivalCouncil.contactPeriod)) return;
    for (auto it=pairContacts_.begin();it!=pairContacts_.end();) {
        const auto [a,b]=it->first;
        if (a!=owner && b!=owner) {++it;continue;}
        if (!it->second.recent) {
            if (!atPeace(a,b) && (embassies_.count(a) || embassies_.count(b)))
                turnEvents_.push_back({"world.rival_armistice",{{"civilization",participant(a)->civilization},{"donor",participant(b)->civilization}}});
            it=pairContacts_.erase(it);
        } else {it->second.recent=false;++it;}
    }
}
}
