#pragma once
#include "UnitMotion.h"
#include "Game.h"
#include <algorithm>
#include <map>

namespace firstdawn {
// Replays sparse presentation deltas after the model publishes an atomic turn.
class WorldReplay {
public:
    void begin(const Game& game,uint64_t now,unsigned moveMs,unsigned battleMs,bool reveal) {
        *this={};actions_=game.worldActions();moveMs_=moveMs;battleMs_=battleMs;reveal_=reveal;
        for (const auto& u:game.units()) units_[u.id]=u;
        for (const auto& c:game.cities()) cities_[c.id]=c;
        for (auto i=actions_.rbegin();i!=actions_.rend();++i) reverse(*i);
        start(now);
    }
    bool active() const {return index_<actions_.size();}
    size_t index() const {return index_;}
    const WorldAction* current() const {return active() ? &actions_[index_] : nullptr;}
    bool advance(uint64_t now) {
        if (!active() || now-started_<duration()) return false;
        apply(actions_[index_++]);start(now);return true;
    }
    UnitMotion motion() const {
        const auto* a=current();return a && (a->kind==WorldActionKind::Move || a->kind==WorldActionKind::Capture) ? UnitMotion{a->actor,started_,moveMs_,a->dx,a->dy} : UnitMotion{};
    }
    const std::vector<Unit>& units() const {return displayUnits_;}
    const std::vector<City>& cities() const {return displayCities_;}
    const City* cityAt(int x,int y) const {
        const auto c=std::find_if(displayCities_.begin(),displayCities_.end(),[&](const City& c){return c.x==x && c.y==y;});
        return c==displayCities_.end() ? nullptr : &*c;
    }
    bool hasGarrison(const City& c) const {
        return std::any_of(displayUnits_.begin(),displayUnits_.end(),[&](const Unit& u){return u.owner==c.owner && u.x==c.x && u.y==c.y && (u.activity==Activity::Sentry || u.activity==Activity::Fortified);});
    }
    bool participant(EntityId id) const {
        const auto* a=current();return a && std::any_of(a->before.begin(),a->before.end(),[&](const Unit& u){
            return u.id==id && (u.id==a->actor || (a->kind==WorldActionKind::Battle && u.x==a->x && u.y==a->y));
        });
    }
    static int battleOffset(int tick,bool attackerWon) {return tick<22 ? tick/2 : (attackerWon ? 16 : 0);}
    static int explosionFrame(int tick) {return tick<22 ? -1 : (tick-22)/4;}
    int blastFrame(uint64_t now) const {
        if (!active() || current()->kind!=WorldActionKind::Nuclear || !battleMs_) return -1;
        const auto frame=std::min<uint64_t>(34,(now-started_)*54/(5*battleMs_));
        return int(frame<28 ? frame : frame-7);
    }
    int battleTick(uint64_t now) const {
        return active() && current()->kind==WorldActionKind::Battle && battleMs_
            ? int(std::min<uint64_t>(53,(now-started_)*54/battleMs_)) : -1;
    }
private:
    std::vector<WorldAction> actions_;
    std::map<EntityId,Unit> units_;
    std::map<EntityId,City> cities_;
    std::vector<Unit> displayUnits_;
    std::vector<City> displayCities_;
    size_t index_=0;
    uint64_t started_=0;
    unsigned moveMs_=0,battleMs_=0;
    bool reveal_=false;
    unsigned duration() const {return current()->kind==WorldActionKind::Nuclear ? (175*battleMs_+53)/54 : current()->kind==WorldActionKind::Battle ? battleMs_ : moveMs_;}
    void reverse(const WorldAction& a) {
        for (const auto& u:a.after) units_.erase(u.id);
        for (const auto& u:a.before) units_[u.id]=u;
        for (const auto& c:a.citiesAfter) cities_.erase(c.id);
        for (const auto& c:a.citiesBefore) cities_[c.id]=c;
    }
    void apply(const WorldAction& a) {
        for (const auto& u:a.before) units_.erase(u.id);
        for (const auto& u:a.after) units_[u.id]=u;
        for (const auto& c:a.citiesBefore) cities_.erase(c.id);
        for (const auto& c:a.citiesAfter) cities_[c.id]=c;
    }
    void start(uint64_t now) {
        started_=now;
        while (active() && ((!current()->visible && !reveal_) || !duration())) apply(actions_[index_++]);
        if (active() && (current()->kind==WorldActionKind::Raid || current()->kind==WorldActionKind::Unload)) apply(*current());
        displayUnits_.clear();displayCities_.clear();
        for (const auto& p:units_) displayUnits_.push_back(p.second);
        for (const auto& p:cities_) displayCities_.push_back(p.second);
        if(active() && (current()->kind==WorldActionKind::Move || current()->kind==WorldActionKind::Capture))
            for(auto& u:displayUnits_) if(u.id==current()->actor)
                for(const auto& after:current()->after) if(after.id==u.id) {u=after;break;}
    }
};
}
