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
bool Game::audienceCanNegotiate() const {
    if (!campaignCouncil() || !audience_.received || !participant(audience_.owner) || !atPeace(0,audience_.owner)) return false;
    return audience_.offer=="signed" || audience_.offer=="senate" || audience_.offer=="existing" || audience_.offer=="settled";
}
std::vector<std::pair<std::string,std::string>> Game::treatyChoices() const {
    std::vector<std::pair<std::string,std::string>> choices;
    if (audience_.offer!="terms" && audience_.offer!="partners") return choices;
    choices.emplace_back("leave","peace.continue");
    for (const auto& p:participants_) if (p.owner && p.owner!=audience_.owner && !eliminated(p.owner)) {
        if (audience_.offer=="terms") {choices.emplace_back("hire","peace.hire");break;}
        choices.emplace_back(p.civilization,"civilization."+p.civilization);
    }
    if (audience_.offer=="terms" && !rules_.peaceMeeting.senate.count(government_)) {
        const auto it=contacts_.find(audience_.owner);
        if (it==contacts_.end() || (turn_>=it->second.turn && turn_-it->second.turn>=rules_.peaceMeeting.treatyDelay))
            choices.emplace_back("levy","peace.levy");
    }
    return choices;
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
        Game next=*this;
        auto envoy=std::find_if(next.units_.begin(),next.units_.end(),[&](const Unit& u){return u.id==command.unit;});
        envoy->moves=0;envoy->goTo.reset();next.audience_={cityAt(x,y)->owner,true};
        next.audience_.diplomatVisit=true;
        try {next.prepareMeeting();next.audience_.greetingVariant=next.random(4);}
        catch(const std::overflow_error&) {return fail("notice.diplomacy_overflow");}
        *this=std::move(next);message="notice.audience_received";return true;
    }
    if (command.name=="request") {
        if (conquestChoice()) return fail("notice.choose_captured_technology");
        if (audience_.owner>=0) return fail("notice.finish_audience");
        if (!canMeet(command.dx)) return fail("notice.no_emissary");
        if (!contactDue(command.dx)) return fail("notice.audience_recent");
        audience_={command.dx,false};message="notice.audience_requested";return true;
    }
    if (audience_.owner<0 || command.dx!=audience_.owner) return fail("notice.no_audience");
    if (command.name=="terms" && audienceCanNegotiate()) {audience_.offer="terms";message="notice.audience_received";return true;}
    if (audience_.offer=="partners" && command.name=="back") {
        audience_.offer="terms";message="notice.audience_received";return true;
    }
    if (audience_.offer=="terms" || audience_.offer=="partners") {
        const auto choices=treatyChoices();
        if (std::none_of(choices.begin(),choices.end(),[&](const auto& x){return x.first==command.name;})) return fail("notice.invalid_audience_choice");
        const int owner=audience_.owner;
        if (command.name=="leave") {audience_={};message="notice.audience_ended";return true;}
        if (command.name=="hire") {audience_.offer="partners";message="notice.audience_received";return true;}
        if (command.name=="levy") {
            const auto assessment=assessMeeting(rules_.peaceMeeting,meetingContext(owner));
            const auto amount=std::min(assessment.mercy,money(owner)/50)*50;
            if (amount>UINT64_MAX-money_ || !Limits::allows(limits_.money,money_+amount)) return fail("notice.money_limit");
            if (amount) {
                foreignTreasuries_[owner]=money(owner)-amount;money_+=amount;contacts_[owner]={turn_,true,0};
                noticeArguments_={{"gold",std::to_string(amount)}};message="notice.levy_paid";
            } else if (assessment.hostile) {setRivalAccord(owner,0,false);message="notice.treaty_cancelled";}
            else message="notice.levy_ignored";
            audience_={};return true;
        }
        const auto target=std::find_if(participants_.begin(),participants_.end(),[&](const auto& v){return v.civilization==command.name;});
        if (target==participants_.end()) return fail("notice.invalid_audience_choice");
        if (!hasContact(owner,target->owner) || !atPeace(owner,target->owner)) {
            message=hasContact(owner,target->owner) ? "notice.hire_at_war" : "notice.hire_unknown";audience_.offer="terms";return true;
        }
        const auto force=uint64_t(militaryPower(target->owner))/2,funds=money(owner)/100;
        const auto amount=std::min<uint64_t>(499950,force && funds>499950/force ? 499950 : force*funds);
        audience_.offer="hire_quote";audience_.target=target->owner;audience_.gold=std::max<uint64_t>(100,amount/50*50);
        message="notice.audience_received";return true;
    }
    if (audience_.offer=="hire_quote") {
        if (command.name!="accept" && command.name!="leave") return fail("notice.invalid_audience_choice");
        const int partner=audience_.owner;const uint64_t gold=audience_.gold;
        if (command.name=="accept" && money_>=gold) {
            if (gold>UINT64_MAX-money(partner) || !Limits::allows(limits_.money,money(partner)+gold)) return fail("notice.money_limit");
            money_-=gold;foreignTreasuries_[partner]=money(partner)+gold;message="notice.hire_paid";
        } else message=command.name=="accept" ? "notice.hire_funds" : "notice.audience_ended";
        audience_={};return true;
    }
    if (audience_.offer=="aid" || audience_.offer=="crusade") {
        if (!audience_.received && command.name=="receive") {audience_.received=true;audience_.greetingVariant=random(4);message="notice.audience_received";return true;}
        if (command.name=="decline" || (audience_.received && command.name=="leave")) {audience_={};message="notice.audience_ended";return true;}
        if (!audience_.received || command.name!="accept") return fail("notice.invalid_audience_choice");
        const int owner=audience_.owner,target=audience_.target;
        const uint64_t amount=audience_.gold;
        if (amount>UINT64_MAX-money_ || amount>UINT64_MAX-money(owner) ||
            !Limits::allows(limits_.money,money_+amount) || !Limits::allows(limits_.money,money(owner)+amount))
            return fail("notice.money_limit");
        // The DOS aid settlement credits both treasuries.
        if (amount) {foreignTreasuries_[owner]=money(owner)+amount;money_+=amount;}
        setRivalAccord(owner,0,true);setRivalAccord(target,0,false);
        hostilities_[{target,0}].grudge=true;
        dosRivalTreaties_.erase(owner);
        auto& contact=contacts_[owner];contact.received=true;contact.turn=turn_;
        contact.defer=amount ? 0 : rules_.peaceMeeting.treatyDelay;
        audience_={};message="notice.intervention_accepted";return true;
    }
    if (audience_.received && (audience_.offer=="cancel_pact" || audience_.offer=="demand_advance" ||
        audience_.offer=="gift_advance" || audience_.offer=="gift_cash" || audience_.offer=="surrender")) {
        if (command.name!="accept" && command.name!="leave") return fail("notice.invalid_audience_choice");
        const bool yes=command.name=="accept";const int owner=audience_.owner;
        const auto offer=audience_.offer;
        if (offer=="cancel_pact") {
            if (yes) {
                setRivalAccord(0,audience_.target,false);
                hostilities_[{audience_.target,0}].grudge=true;
            }
            prepareMeeting(false,false);
            if (yes && random(2) && (audience_.offer=="tribute" || audience_.offer=="refused")) {
                audience_.offer=atPeace(owner,0) ? "existing" : "peace";audience_.gold=0;
            }
        } else if (offer=="demand_advance") {
            if (yes) {
                const int index=audienceTechnology();if (index<0) return fail("notice.invalid_audience_choice");
                discover(rules_.technologies[size_t(index)].id,owner,0);
            }
            const bool hostile=!audience_.waiveTribute && assessMeeting(rules_.peaceMeeting,meetingContext(owner)).hostile;
            if (!yes && hostile && atPeace(owner,0)) setRivalAccord(0,owner,false);
            audience_.offer=!yes && hostile ? "refused" : atPeace(0,owner) ? "existing" : "peace";
        } else if (yes) {
            const auto gold=audience_.gold;
            if (gold>money(owner) || gold>UINT64_MAX-money_ || !Limits::allows(limits_.money,money_+gold))
                return fail("notice.money_limit");
            if (offer=="gift_advance") {
                const int index=audienceTechnology();if (index<0) return fail("notice.invalid_audience_choice");
                discover(rules_.technologies[size_t(index)].id,0,owner);
            } else if (offer=="surrender") for (const int index:audienceAdvances())
                discover(rules_.technologies[size_t(index)].id,0,owner);
            foreignTreasuries_[owner]=money(owner)-gold;money_+=gold;
            setRivalAccord(0,owner,true);contacts_[owner]={turn_,true,0};
            audience_.offer="settled";audience_.gold=0;
        } else if (offer=="surrender" || !offerConcession(owner,offer=="gift_advance" ? 1 : 2)) {
            contacts_[owner]={turn_,true,0};audience_={};
        }
        message="notice.audience_received";return true;
    }
    if (command.name=="receive" && !audience_.received) {
        Game next=*this;
        try {next.audience_.received=true;next.prepareMeeting();next.audience_.greetingVariant=next.random(4);}
        catch(const std::exception&) {return fail("notice.diplomacy_overflow");}
        *this=std::move(next);message="notice.audience_received";return true;
    }
    if (audience_.offer=="exchange" || audience_.offer=="advances") {
        if (audience_.offer=="exchange" && (command.name=="leave" || command.name=="decline")) {
            prepareMeeting(false);message="notice.audience_received";return true;
        }
        if (audience_.offer=="exchange" && command.name=="trade") {
            const int payment=exchangeAdvance(audience_.owner,0,true);
            audience_.exchangePayment=payment>=0 ? rules_.technologies[size_t(payment)].id : std::string{};
            audience_.offer="advances";message="diplomacy.choose_advance";return true;
        }
        if (audience_.offer=="advances" && command.name=="acknowledge" && audience_.paymentNotice()) {
            discover(*audience_.exchangePayment,audience_.owner,0);
            audience_.exchangePayment=std::string{};
            message="diplomacy.choose_advance";return true;
        }
        const int index=rules_.technology(command.name);
        const auto choices=audienceAdvances();
        if (audience_.offer!="advances" || index<0 || std::find(choices.begin(),choices.end(),index)==choices.end())
            return fail("notice.invalid_audience_choice");
        const int partner=audience_.owner;
        const int payment=audience_.exchangePayment ? rules_.technology(*audience_.exchangePayment) : exchangeAdvance(partner,0,true);
        if (payment>=0) discover(rules_.technologies[size_t(payment)].id,partner,0);
        discover(command.name,0,partner,false,true);
        audience_.exchangePayment.reset();
        prepareMeeting();message="notice.advance_exchanged";return true;
    }
    if(command.name=="leave" && audience_.received && (audience_.offer=="peace" || audience_.offer=="tribute"))
        return peaceResponse({Order::Peace,0,audience_.owner,0,"reject"},message);
    if(command.name=="leave" && (audience_.offer=="signed" || audience_.offer=="senate" || audience_.offer=="settled")) {
        audience_={};message="notice.audience_ended";return true;
    }
    if ((command.name=="decline" && !audience_.received) || (command.name=="leave" && audience_.received)) {
        dosRivalTreaties_.erase(audience_.owner);
        auto& contact=contacts_[audience_.owner];contact.turn=turn_;contact.received=contact.received || audience_.received;contact.defer=0;
        message=audience_.received ? "notice.audience_ended" : "notice.audience_declined";
        audience_={};return true;
    }
    return fail("notice.invalid_audience_choice");
}
std::vector<int> Game::audienceAdvances() const {
    std::vector<int> result;
    if (audience_.owner<0) return result;
    for (auto slot=rules_.research.offerOrder.rbegin();slot!=rules_.research.offerOrder.rend();++slot) {
        const int i=*slot;
        if (i<0) continue;
        const auto& t=rules_.technologies[size_t(i)];
        if (!t.repeatable && !knows(t.id) && knows(t.id,audience_.owner)) result.push_back(i);
    }
    return result;
}
MeetingContext Game::meetingContext(int owner) const {
    MeetingContext context;context.money=money_;context.difficulty=difficulty_;context.first=!contacts_.count(owner);
    context.rivalSenate=rules_.peaceMeeting.senate.count(government(owner))!=0;
    std::vector<int> terrain;for(const auto& cell:tiles_) terrain.push_back(cell.terrain);
    const auto regions=worldRegions(rules_,terrain);std::map<size_t,MeetingRegion> forces;
    auto plus=[](uint64_t a,uint64_t b){if(b>uint64_t(INT64_MAX)-a) throw std::overflow_error("Meeting force overflow");return a+b;};
    for(const auto& unit:units_) if(unit.owner==0 || unit.owner==owner) {
        const auto& spec=rules_.units[size_t(unit.type)];const bool human=unit.owner==0;
        auto& power=human ? context.humanPower : context.rivalPower;
        if (!campaignCouncil() || spec.ability!="nuclear") power=plus(power,uint64_t(spec.attack)+uint64_t(spec.defense));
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
    if (campaignCouncil() && participant(owner)) {
        context.grudge=grudge(owner,0);context.rivalRank=powerRanking(owner);
        context.dominantHuman=turn_>200 && powerRanking()==7 && context.rivalCities>1 &&
            std::count_if(cities_.begin(),cities_.end(),[](const City& c){return !c.owner;})>4 && !context.humanNuclear;
    }
    return context;
}
int Game::audienceTechnology() const {
    if (audience_.offer=="demand_advance") return exchangeAdvance(audience_.owner,0,true);
    if (audience_.offer=="gift_advance" || audience_.offer=="exchange") return exchangeAdvance(0,audience_.owner);
    return -1;
}
bool Game::offerConcession(int owner,int first) {
    if (!campaignCouncil() || atPeace(0,owner) || grudge(owner,0)) return false;
    const auto context=meetingContext(owner);
    const auto mercy=assessMeeting(rules_.peaceMeeting,context).mercy;
    if (!mercy) return false;
    const auto treasury=money(owner);
    audience_.gold=0;
    if (!first && mercy>=4 && exchangeAdvance(0,owner)>=0) audience_.offer="gift_advance";
    else if (first<=1 && mercy>2 && treasury>=50) {
        audience_.offer="gift_cash";audience_.gold=std::min(treasury/50,(mercy-2)*2)*50;
    } else if (context.rivalCities<=1) {audience_.offer="surrender";audience_.gold=treasury;}
    else return false;
    return true;
}
void Game::prepareMeeting(bool exchanges,bool checkAllies) {
    if(!rules_.peaceMeeting.enabled) return;
    const int owner=audience_.owner;audience_.gold=0;audience_.target=-1;audience_.pactDemand=false;
    const auto context=meetingContext(owner);
    if (campaignCouncil() && participant(owner) && context.rivalNuclear) nuclearWarnings_.insert(owner);
    auto assessment=assessMeeting(rules_.peaceMeeting,context);
    if (campaignCouncil() && participant(owner) && !context.dominantHuman && !audience_.waiveTribute) {
        const auto& nation=rules_.civilizations.at(size_t(rules_.civilization(participant(owner)->civilization)));
        int pressure=(context.grudge ? -2 : 0)-leaderTraits(nation)[0]-(context.humanPower<context.rivalPower);
        for (const auto& third:participants_) if (third.owner && third.owner!=owner && !eliminated(third.owner) &&
            hasContact(owner,third.owner) && !atPeace(owner,third.owner)) {
            const auto force=uint64_t(militaryPower(third.owner));
            pressure+=int(force>context.rivalPower/4)+int(force>context.rivalPower);
        }
        if (pressure>int(!atPeace(owner,0))) audience_.waiveTribute=random(2)!=0;
    }
    if (audience_.waiveTribute) {
        assessment.hostile=assessment.senateFalls=false;
        if (*audience_.waiveTribute) assessment.tribute=0;
    }
    if (campaignCouncil() && atPeace(0,owner) && assessment.hostile &&
        (context.rivalPower<context.humanPower || context.grudge)) {
        surpriseAttacks_.try_emplace(owner,false);
        audience_.offer="existing";return;
    }
    const auto memory=hostilities_.find({owner,0});
    const bool recentBattle=memory!=hostilities_.end() && memory->second.battle;
    if (exchanges && campaignCouncil() && participant(owner)) {
        const auto foreign=foreignKnowledge_.find(owner);
        const size_t count=foreign==foreignKnowledge_.end() ? 0 : foreign->second.size();
        if (known_.size()>=count && ((!recentBattle && !assessment.hostile) || count<=size_t(rules_.rivalCouncil.earlyExchange)) &&
            !audienceAdvances().empty()) {audience_.offer="exchange";return;}
    }
    if (campaignCouncil() && participant(owner)) {
        const bool canDemand=(assessment.hostile || !allied(0,owner)) && !assessment.mercy && (assessment.hostile || !recentBattle);
        if (assessment.senateFalls && !rules_.campaignDifficulty.governments[2].empty())
            setRivalGovernment(owner,rules_.campaignDifficulty.governments[2]);
        if (checkAllies && canDemand) {
            for (const auto& p:participants_) if (p.owner && p.owner!=owner && hasContact(owner,p.owner) &&
                !atPeace(owner,p.owner) && atPeace(0,p.owner)) {
                if (audience_.target<0 || participant(audience_.target)->slot<p.slot) audience_.target=p.owner;
            }
            if (audience_.target>=0) {
                audience_.offer="cancel_pact";
                audience_.pactDemand=assessment.hostile;
                return;
            }
        }
        if (canDemand && !(assessment.hostile && money_>assessment.tribute) && exchangeAdvance(owner,0,true)>=0) {
            audience_.offer="demand_advance";return;
        }
    }
    if(atPeace(0,owner)) {
        if (!campaignCouncil()) {audience_.offer="existing";return;}
        if (assessment.hostile && money_>assessment.tribute) {
            audience_.offer="tribute";audience_.gold=assessment.tribute;
        } else if (assessment.hostile && assessment.tribute>uint64_t(rules_.peaceMeeting.priceUnit)) {
            setRivalAccord(0,owner,false);audience_.offer="provoked";
        } else audience_.offer=audience_.diplomatVisit && !assessment.hostile ? "peace" : "existing";
        return;
    }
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
        next.audience_.offer=next.atPeace(0,owner) && !audience_.diplomatVisit ? "existing" : "peace";
        next.audience_.gold=0;message="notice.tribute_paid";
    } else {
        auto& contact=next.contacts_[owner];contact.turn=turn_;contact.received=true;contact.defer=0;
        if(accepting || senate) {
            next.dosRivalTreaties_.erase(owner);
            if (next.peaceTreaties_.try_emplace(std::minmax(0,owner),false).second) {
                const auto* partner=participant(owner);
                const auto& identity=partner ? partner->civilization : rules_.civilizations.at(size_t(owner)).id;
                next.history_.events.push_back(next.historicalEvent(HistoryKind::Peace,0,identity));
            }
            if (next.campaignCouncil()) {
                for (const auto& key:{std::pair<int,int>{owner,0},{0,owner}}) {
                    auto it=next.hostilities_.find(key);
                    if (it!=next.hostilities_.end()) {it->second.battle=false;if (!it->second.grudge) next.hostilities_.erase(it);}
                }
            }
            if (!difficulty_ && campaignTurns_) next.clearPeaceFrontier(owner);
            contact.defer=rules_.peaceMeeting.treatyDelay;
            next.audience_.offer=senate ? "senate" : "signed";next.audience_.gold=0;
            message=senate ? "notice.senate_peace" : "notice.peace_signed";
        } else if (next.atPeace(0,owner)) {
            next.setRivalAccord(0,owner,false);
            next.audience_.offer="provoked";next.audience_.gold=0;
            if (contacts_.count(owner)) next.contacts_[owner]=contacts_.at(owner);else next.contacts_.erase(owner);
            message="notice.treaty_cancelled";
        } else if (!tribute && next.offerConcession(owner,0)) {
            if (contacts_.count(owner)) next.contacts_[owner]=contacts_.at(owner);else next.contacts_.erase(owner);
            message="notice.audience_received";
        } else {next.audience_={};message="notice.peace_rejected";}
    }
    *this=std::move(next);return true;
}
} // namespace firstdawn
