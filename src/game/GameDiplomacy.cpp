#include "Game.h"
#include "PeaceMeeting.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
bool sightContactEligible(Domain moving,Domain other,bool land,bool otherLand) {
    return moving==Domain::Land && other!=Domain::Air && land && otherLand;
}
bool Game::requestSightContact(const Unit& moving) {
    if(!rules_.contactScheduling || !rules_.diplomacy.enabled || moving.transport || audience_.owner>=0 || conquestChoice()) return false;
    const auto& from=*tile(moving.x,moving.y);
    if(!rules_.terrains[size_t(from.terrain)].land || rules_.units[size_t(moving.type)].domain!=Domain::Land) return false;
    for(const auto& d:rules_.rivalOpening.directions) {
        const int x=wrap(int64_t(moving.x)+d.first),y=moving.y+d.second;
        const auto* cell=tile(x,y);if(!cell || !rules_.terrains[size_t(cell->terrain)].land) continue;
        const auto* other=stackHeadAt(x,y);
        if (!other || other->owner==moving.owner || (moving.owner && other->owner) ||
            !sightContactEligible(rules_.units[size_t(moving.type)].domain,rules_.units[size_t(other->type)].domain,true,true)) continue;
        const int owner=moving.owner ? moving.owner : other->owner;
        if(!contactDue(owner) || !canMeet(owner)) continue;
        audience_={owner,false};sightProbe_=moving.id;return true;
    }
    return false;
}
void Game::resumeContact() {
    const auto probe=sightProbe_;sightProbe_=0;
    if(turnPending()) {
        worldActions_.clear();continueTurn();
    } else {
        if (const auto* moving=unit(probe); moving && requestSightContact(*moving)) return;
        worldActions_.clear();advanceGoTo();
    }
}
bool Game::contactDue(int owner) const {
    if (!rules_.diplomacy.enabled || owner<=0 || size_t(owner)>=rules_.civilizations.size()) return false;
    const auto found=contacts_.find(owner);
    // Subtraction keeps the boundary safe even at the largest turn counter.
    if(found==contacts_.end()) {
        const auto current=generation(owner);
        const auto* war=succession(owner,current);
        if (!war || std::any_of(replacements_.begin(),replacements_.end(),[&](const auto& r){return r.owner==owner && r.generation==current;})) return true;
        const auto lead=uint64_t(rules_.civilWar.contactLead);
        return rules_.diplomacy.contactInterval<=lead || turn_-war->turn>=rules_.diplomacy.contactInterval-lead;
    }
    const auto& contact=found->second;
    return turn_>=contact.turn && turn_-contact.turn>=rules_.diplomacy.contactInterval &&
        turn_-contact.turn-rules_.diplomacy.contactInterval>=contact.defer;
}
bool Game::canMeet(int owner) const {
    if(eliminated(owner)) return false;
    if (!rules_.diplomacy.enabled || owner<=0 || size_t(owner)>=rules_.civilizations.size()) return false;
    for (const auto& agent:units_) if (!agent.owner && !agent.transport && rules_.units[size_t(agent.type)].ability=="diplomat") {
        for (const auto& city:cities_)
            if (city.owner==owner && mapDistance(agent.x,agent.y,city.x,city.y)==1) return true;
    }
    return std::any_of(units_.begin(),units_.end(),[&](const Unit& unit) {
        const auto* cell=tile(unit.x,unit.y);
        if (unit.owner!=owner || unit.transport || !cell || !cell->visible || !rules_.terrains[size_t(cell->terrain)].land) return false;
        const auto domain=rules_.units[size_t(unit.type)].domain;
        if (domain==Domain::Land) return true;
        if (domain!=Domain::Sea || !cityAt(unit.x,unit.y)) return false;
        return std::any_of(units_.begin(),units_.end(),[&](const Unit& visitor){
            return !visitor.owner && !visitor.transport && rules_.units[size_t(visitor.type)].domain==Domain::Land &&
                rules_.terrains[size_t(tile(visitor.x,visitor.y)->terrain)].land &&
                civilWarDistance(rules_,visitor.x,visitor.y,unit.x,unit.y)==1;
        });
    });
}
bool Game::diplomaticAudience(const Command& command,std::string& message) {
    auto fail=[&](const char* key){message=key;return false;};
    if (!rules_.diplomacy.enabled) return fail("notice.unsupported_order");
    if (command.name=="diplomat") {
        if (turnPending() || governmentChoice_ || conquestChoice() || audience_.owner>=0) return fail("notice.finish_audience");
        auto agent=std::find_if(units_.begin(),units_.end(),[&](const Unit& v){return v.id==command.unit && !v.owner;});
        if (agent==units_.end() || command.dx<-1 || command.dx>1 || command.dy<-1 || command.dy>1)
            return fail("notice.mission_unavailable");
        const int x=wrap(int64_t(agent->x)+command.dx),y=agent->y+command.dy;
        const auto choices=missionsAt(*agent,x,y);
        if (std::none_of(choices.begin(),choices.end(),[](const MissionOption& o){return o.order==Order::Audience && o.enabled;}))
            return fail("notice.mission_unavailable");
        agent->moves=0;agent->goTo.reset();audience_={cityAt(x,y)->owner,false};message="notice.audience_requested";return true;
    }
    if (command.name=="request") {
        if (conquestChoice()) return fail("notice.choose_captured_technology");
        if (audience_.owner>=0) return fail("notice.finish_audience");
        if (!canMeet(command.dx)) return fail("notice.no_emissary");
        if (!contactDue(command.dx)) return fail("notice.audience_recent");
        audience_={command.dx,false};message="notice.audience_requested";return true;
    }
    if (audience_.owner<0 || command.dx!=audience_.owner) return fail("notice.no_audience");
    if (command.name=="receive" && !audience_.received) {
        Game next=*this;
        try {next.audience_.received=true;next.prepareMeeting();}
        catch(const std::exception&) {return fail("notice.diplomacy_overflow");}
        *this=std::move(next);message="notice.audience_received";return true;
    }
    if(command.name=="leave" && audience_.received && (audience_.offer=="peace" || audience_.offer=="tribute"))
        return peaceResponse({Order::Peace,0,audience_.owner,0,"reject"},message);
    if(command.name=="leave" && (audience_.offer=="signed" || audience_.offer=="senate")) {
        audience_={};message="notice.audience_ended";return true;
    }
    if ((command.name=="decline" && !audience_.received) || (command.name=="leave" && audience_.received)) {
        auto& contact=contacts_[audience_.owner];contact.turn=turn_;contact.received=contact.received || audience_.received;contact.defer=0;
        message=audience_.received ? "notice.audience_ended" : "notice.audience_declined";
        audience_={};return true;
    }
    return fail("notice.invalid_audience_choice");
}
void Game::prepareMeeting() {
    if(!rules_.peaceMeeting.enabled) return;
    const int owner=audience_.owner;
    if(atPeace(0,owner)) {audience_.offer="existing";return;}
    MeetingContext context;context.money=money_;context.difficulty=difficulty_;context.first=!contacts_.count(owner);
    context.rivalSenate=rules_.peaceMeeting.senate.count(government(owner))!=0;
    std::vector<int> terrain;for(const auto& cell:tiles_) terrain.push_back(cell.terrain);
    const auto regions=worldRegions(rules_,terrain);std::map<size_t,MeetingRegion> forces;
    auto plus=[](uint64_t a,uint64_t b){if(b>uint64_t(INT64_MAX)-a) throw std::overflow_error("Meeting force overflow");return a+b;};
    for(const auto& unit:units_) if(unit.owner==0 || unit.owner==owner) {
        const auto& spec=rules_.units[size_t(unit.type)];const bool human=unit.owner==0;
        auto& power=human ? context.humanPower : context.rivalPower;
        power=plus(power,uint64_t(spec.attack)+uint64_t(spec.defense));
        if(spec.ability=="nuclear") ++(human ? context.humanNuclear : context.rivalNuclear);
        const size_t index=size_t(unit.y)*rules_.width+unit.x;
        if(rules_.terrains[size_t(terrain[index])].land) {
            auto& force=human ? forces[regions[index]].human : forces[regions[index]].rival;
            force.attack=int64_t(plus(uint64_t(force.attack),uint64_t(spec.attack)));
            force.defense=int64_t(plus(uint64_t(force.defense),uint64_t(spec.defense)));
        }
    }
    for(const auto& city:cities_) if(city.owner==0 || city.owner==owner) {
        auto& force=city.owner==0 ? forces[regions[size_t(city.y)*rules_.width+city.x]].human : forces[regions[size_t(city.y)*rules_.width+city.x]].rival;
        ++force.cities;if(city.owner) ++context.rivalCities;
        else if(cityEffect(city,"peace_offer")) context.forcedPeace=true;
    }
    for(const auto& entry:forces) context.regions.push_back(entry.second);
    const auto assessment=assessMeeting(rules_.peaceMeeting,context);
    audience_.offer=assessment.hostile ? (money_>assessment.tribute ? "tribute" : "refused") : "peace";
    audience_.gold=audience_.offer=="tribute" ? assessment.tribute : 0;
}
bool Game::peaceResponse(const Command& command,std::string& message) {
    auto fail=[&](const char* key){message=key;return false;};
    if(!rules_.peaceMeeting.enabled) return fail("notice.unsupported_order");
    if(conquestChoice()) return fail("notice.choose_captured_technology");
    if(!audience_.received || audience_.owner!=command.dx ||
        (audience_.offer!="peace" && audience_.offer!="tribute")) return fail("notice.no_peace_offer");
    if(command.name!="accept" && command.name!="reject") return fail("notice.invalid_audience_choice");
    const bool accepting=command.name=="accept",tribute=audience_.offer=="tribute";
    const bool senate=!accepting && !tribute && rules_.peaceMeeting.senate.count(government_)!=0;
    Game next=*this;const int owner=audience_.owner;
    if(accepting && tribute) {
        const auto gold=audience_.gold,treasury=money(owner);
        if(!gold || money_<=gold) return fail("notice.tribute_unavailable");
        if(gold>UINT64_MAX-treasury || !Limits::allows(limits_.money,treasury+gold)) return fail("notice.money_limit");
        next.money_-=gold;next.foreignTreasuries_[owner]=treasury+gold;
        next.audience_.offer="peace";next.audience_.gold=0;message="notice.tribute_paid";
    } else {
        auto& contact=next.contacts_[owner];contact.turn=turn_;contact.received=true;contact.defer=0;
        if(accepting || senate) {
            if (next.peaceTreaties_.insert(std::minmax(0,owner)).second) {
                const auto* partner=participant(owner);
                const auto& identity=partner ? partner->civilization : rules_.civilizations.at(size_t(owner)).id;
                next.history_.events.push_back(next.historicalEvent(HistoryKind::Peace,0,identity));
            }
            if (!difficulty_ && campaignTurns_) next.clearPeaceFrontier(owner);
            contact.defer=rules_.peaceMeeting.treatyDelay;
            next.audience_.offer=senate ? "senate" : "signed";next.audience_.gold=0;
            message=senate ? "notice.senate_peace" : "notice.peace_signed";
        } else {next.audience_={};message="notice.peace_rejected";}
    }
    *this=std::move(next);return true;
}
} // namespace firstdawn
