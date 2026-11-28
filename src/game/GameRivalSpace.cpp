#include "Game.h"
#include <algorithm>

namespace firstdawn {
const Spacecraft* Game::spacecraft(int owner) const {
    const auto found=spacecraft_.find(owner);
    return found==spacecraft_.end() ? nullptr : &found->second;
}

bool Game::connectedPart(const Spacecraft& ship,int x,int y,int type) const {
    if (type<3) return true;
    const auto frame=[&](int xx,int yy) {
        const auto found=ship.parts.find({xx,yy});return found!=ship.parts.end() && found->second<3;
    };
    const int width=type==3 || type>=6 ? 2 : 1,height=type>=6 ? 2 : 1;
    for (int dx=0;dx<width;++dx) for (int dy=0;dy<height;++dy) {
        const int xx=x+dx,yy=y+dy;
        if (frame(xx-1,yy) || frame(xx+1,yy) || frame(xx,yy-1) || frame(xx,yy+1)) return true;
    }
    return false;
}

ShipStatistics Game::shipStatistics(int owner) const {
    ShipStatistics stats;const auto* ship=spacecraft(owner);
    if (!ship) return stats;
    auto& counts=stats.connected;
    // The two construction sequences share mounts. DOS visits each layout entry.
    for (const auto& p:rules_.rivalShipLayout) {
        const auto found=ship->parts.find({p[0],p[1]});
        if (found!=ship->parts.end() && connectedPart(*ship,p[0],p[1],found->second)) ++counts.at(size_t(found->second));
    }
    for (size_t i=0;i<counts.size();++i) stats.mass+=counts[i]*rules_.rivalShipMasses[i];
    stats.support=100*counts[7]/std::clamp(counts[6],1,99);
    stats.energy=200*counts[8]/std::clamp(counts[6]+counts[7],1,99);
    stats.fuel=100*counts[4]/std::clamp(counts[3],1,99);
    stats.flightTenths=50*stats.mass/(10*std::min(counts[3],counts[4])+1);
    const int support=owner ? 100 : std::min(100,stats.support);
    stats.success=std::clamp(support*std::min(100,stats.energy)/100-std::max(0,stats.flightTenths-150)/10,0,100);
    return stats;
}

const std::array<int,3>* Game::nextShipFitting(const Spacecraft& ship,int slot) const {
    const auto& layout=rules_.rivalShipLayout;
    if (layout.empty() || slot<0 || slot>=6) return nullptr;
    if (slot) {
        const int type=slot<3 ? slot+2 : slot+3;
        for (const auto& p:layout)
            if (p[2]==type && !ship.parts.count({p[0],p[1]})) return &p;
        return nullptr;
    }
    // The original favors the module half on a tie. Built components pull
    // the next structural towards their half even before they are connected.
    std::array<int,2> first{{int(layout.size()),int(layout.size())}},last{{-1,-1}};
    for (size_t i=0;i<layout.size();++i) {
        const auto& p=layout[i];const size_t half=i<rules_.rivalShipModuleStart ? 0 : 1;
        if (ship.parts.count({p[0],p[1]})) {if (p[2]>=3) last[half]=int(i);}
        else if (p[2]<3 && first[half]==int(layout.size())) first[half]=int(i);
    }
    if (first[0]==int(layout.size())) return first[1]==int(layout.size()) ? nullptr : &layout[first[1]];
    if (first[1]==int(layout.size())) return &layout[first[0]];
    return &layout[first[last[1]-first[1]<last[0]-first[0] ? 0 : 1]];
}

bool Game::canFitShipPart(int slot) const {
    if (slot<0 || slot>=6 || launched() || !unfittedParts_[slot==0 ? 0 : slot<3 ? 1 : 2]) return false;
    const auto* ship=spacecraft();
    static const Spacecraft empty;
    return nextShipFitting(ship ? *ship : empty,slot)!=nullptr;
}

bool Game::canLaunch() const {
    return !gameOver() && !awaitingYearLimitChoice() && !launched() && shipStatistics().connected[6]>0;
}

std::optional<SpaceshipLanding> Game::projectedLanding() const {
    if (spaceshipLanding_) return spaceshipLanding_;
    const auto* ship=spacecraft();if (!ship || !ship->arrival) return {};
    const auto stats=shipStatistics();
    return SpaceshipLanding{*ship->arrival,uint64_t(stats.connected[6]),unsigned(stats.success)};
}

bool Game::checkSpaceArrival(bool resumeOwners) {
    if (spaceArrival_ && spaceArrival_->year==year_) return false;
    int winner=-1,winningSlot=-1;
    for (const auto& [owner,ship]:spacecraft_) {
        if (!ship.launched || ship.arrival!=year_) continue;
        const auto* player=participant(owner);
        const int slot=player ? player->slot : owner+1;
        if (slot>winningSlot) {winner=owner;winningSlot=slot;}
    }
    if (winner<0 || gameOver()) return false;
    spaceArrival_=SpaceArrival{winner,year_,true,resumeOwners};
    recordCivilizationScore();
    turnEvents_.push_back({"world.space_arrival",{{"civilization",winner ? participant(winner)->civilization : civilization_},{"year",std::to_string(year_)}}});
    return true;
}

int Game::fitRivalShip(int owner,int kind,int& success) {
    auto& ship=spacecraft_[owner];const auto& layout=rules_.rivalShipLayout;
    const auto human=projectedLanding();
    const bool approaching=ship.arrival && year_>*ship.arrival-15 && (!human || *ship.arrival<human->year);
    size_t slot=kind==2 || approaching ? rules_.rivalShipModuleStart : 0;
    size_t first=layout.size();
    for (;slot<layout.size();++slot) {
        if (kind!=2 && first<layout.size() && slot-first>=4) return 1;
        const auto& p=layout[slot];
        if (ship.parts.count({p[0],p[1]})) continue;
        if (first==layout.size() && p[2]/3>kind) first=slot;
        if (p[2]/3==kind) break;
    }
    if (slot==layout.size()) return first==layout.size() ? 2 : 1;
    const auto& next=layout[slot];ship.parts.emplace(std::make_pair(next[0],next[1]),next[2]);
    const auto stats=shipStatistics(owner);success=stats.success;
    const int years=stats.flightTenths/10;
    ship.arrival=year_>INT64_MAX-years ? INT64_MAX : year_+years;
    return 0;
}
void Game::buildRivalShip(City& city,uint64_t cost,int kind) {
    const int owner=city.owner;
    city.shields=0;city.inheritedProduction=false;
    chooseCityProduction(city);
    int success=0,result=fitRivalShip(owner,kind,success);
    if (result && kind<2) {
        city.shields=cost;
        const int product=rules_.building(city.production);
        if (product>=0 && rules_.buildings[size_t(product)].category=="spaceship")
            city.production=kind==0 ? "ss_component" : "ss_module";
        --result;
    }
    auto& ship=spacecraft_.at(owner);
    const auto human=projectedLanding();
    const bool racing=knows("space_flight") && (success>75 || powerRanking()>powerRanking(owner) ||
        (launched() && human && ship.arrival && *ship.arrival<=human->year));
    if (!ship.launched && ship.arrival && (result || (success>=40 && racing))) {
        ship.launched=true;ship.departure=year_;
        turnEvents_.push_back({"world.rival_launch",{{"civilization",participant(owner)->civilization},{"year",std::to_string(*ship.arrival)}}});
    }
}
} // namespace firstdawn
