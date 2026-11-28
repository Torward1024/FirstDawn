#include "PeaceMeeting.h"
#include <algorithm>
#include <stdexcept>

namespace firstdawn {
namespace {
int64_t sum(int64_t a,int64_t b) {
    if ((b>0 && a>INT64_MAX-b) || (b<0 && a<INT64_MIN-b)) throw std::overflow_error("Meeting score overflow");
    return a+b;
}
int64_t product(int64_t a,int64_t b) {
    if (a<0 || b<0 || (b && a>INT64_MAX/b)) throw std::overflow_error("Meeting force overflow");
    return a*b;
}
int64_t signedValue(uint64_t n) {
    if(n>uint64_t(INT64_MAX)) throw std::overflow_error("Meeting counter overflow");
    return int64_t(n);
}
}
MeetingAssessment assessMeeting(const PeaceMeetingRules& p,const MeetingContext& c) {
    int64_t pressure=0,mercy=0;bool hostile=false;
    for(const auto& region:c.regions) {
        const auto& h=region.human;const auto& r=region.rival;
        if (h.attack<0 || h.defense<0 || r.attack<0 || r.defense<0 || h.cities<0 || r.cities<0)
            throw std::overflow_error("Negative meeting force");
        if (r.cities>(c.rivalCities>1 ? 1 : 0) && h.attack>r.defense) {
            mercy=sum(mercy,product(h.attack,c.difficulty ? p.normalMercy : p.chieftainMercy)/sum(r.defense,1));continue;
        }
        if(h.defense && r.defense) hostile=true;
        pressure=sum(pressure,h.cities ? (r.cities>1 ? r.attack-h.attack : r.attack) :
            r.cities ? (r.defense-h.attack)/2 : (r.attack-h.attack)/4);
    }
    if (!c.humanNuclear && (c.dominantHuman || (c.grudge && product(signedValue(c.rivalPower),3)>signedValue(c.humanPower)))) {
        hostile=true;mercy=0;pressure=std::max<int64_t>(pressure,10*c.rivalRank);
    }
    if(c.rivalNuclear && !c.humanNuclear) {hostile=true;pressure=std::max<int64_t>(100,pressure);}
    if(c.humanNuclear) {
        if(!c.rivalNuclear) mercy=4;
        else pressure=product(std::max<int64_t>(0,pressure/2),signedValue(c.rivalNuclear))/signedValue(c.humanNuclear);
    }
    if(mercy) hostile=false;
    if(c.forcedPeace) hostile=false;
    if(c.grudge) pressure=sum(pressure,pressure);
    else if(c.first && !c.forcedPeace) pressure/=p.firstDivisor;
    // Preserve division and denomination rounding before comparing affordability.
    const auto steps=std::clamp<int64_t>(pressure<=0 ? 0 : product(pressure,c.difficulty+1)/p.priceDivisor,0,p.maximumSteps);
    uint64_t tribute=uint64_t(product(steps,p.priceUnit));
    if(tribute>c.money && tribute-c.money<=c.money && c.money>=uint64_t(p.priceUnit)) tribute=c.money/uint64_t(p.priceUnit)*uint64_t(p.priceUnit);
    if(!tribute || product(signedValue(c.rivalPower),p.powerRatio)<signedValue(c.humanPower)) hostile=false;
    bool senateFalls=false;
    if(c.rivalSenate && hostile && !c.grudge) {
        if (!c.dominantHuman && product(signedValue(c.humanPower),3)>product(signedValue(c.rivalPower),2)) hostile=false;
        else senateFalls=true;
    }
    return {tribute,hostile,uint64_t(mercy),senateFalls};
}
}
