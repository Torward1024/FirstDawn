#include "Game.h"
#include <algorithm>

namespace firstdawn {
int Game::fitRivalShip(int owner,int kind,int& success) {
    auto& ship=rivalShips_[owner];const auto& layout=rules_.rivalShipLayout;
    const bool approaching=ship.arrival && year_>*ship.arrival-15 && (!spaceshipLanding_ || *ship.arrival<spaceshipLanding_->year);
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
    const auto frame=[&](int x,int y) {
        const auto found=ship.parts.find({x,y});return found!=ship.parts.end() && found->second<3;
    };
    std::array<int,9> counts{};
    // Both halves of the DOS layout contribute their repeated mounting points.
    for (const auto& p:layout) {
        const auto found=ship.parts.find({p[0],p[1]});if (found==ship.parts.end()) continue;
        const int type=found->second;bool connected=type<3;
        for (int dx=0;!connected && dx<(type==3 || type>=6 ? 2 : 1);++dx)
            for (int dy=0;!connected && dy<(type>=6 ? 2 : 1);++dy) {
                const int x=p[0]+dx,y=p[1]+dy;
                connected=frame(x-1,y) || frame(x+1,y) || frame(x,y-1) || frame(x,y+1);
            }
        if (connected) ++counts[size_t(type)];
    }
    int mass=0;for (size_t i=0;i<counts.size();++i) mass+=counts[i]*rules_.rivalShipMasses[i];
    const int flight=50*mass/(10*std::min(counts[3],counts[4])+1);
    const int energy=200*counts[8]/std::max(1,counts[6]+counts[7]);
    success=std::clamp(std::min(100,energy)-std::max(0,flight-150)/10,0,100);
    const auto years=flight/10;
    ship.arrival=year_>INT64_MAX-years ? INT64_MAX : year_+years;
    return 0;
}
void Game::buildRivalShip(City& city,uint64_t cost,int kind) {
    const int owner=city.owner;
    city.shields=0;city.inheritedProduction=false;
    chooseRivalProduction(city);
    int success=0,result=fitRivalShip(owner,kind,success);
    if (result && kind<2) {
        city.shields=cost;
        const int product=rules_.building(city.production);
        if (product>=0 && rules_.buildings[size_t(product)].category=="spaceship")
            city.production=kind==0 ? "ss_component" : "ss_module";
        --result;
    }
    auto& ship=rivalShips_.at(owner);
    const bool racing=knows("space_flight") && (success>75 || powerRanking()>powerRanking(owner) ||
        (spaceshipLanding_ && ship.arrival && *ship.arrival<=spaceshipLanding_->year));
    if (!ship.launched && ship.arrival && (result || (success>=40 && racing))) {
        ship.launched=true;
        turnEvents_.push_back({"world.rival_launch",{{"civilization",participant(owner)->civilization},{"year",std::to_string(*ship.arrival)}}});
    }
}
} // namespace firstdawn
