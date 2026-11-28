#include "Game.h"
#include "scrp/WeightedPath.h"
#include <algorithm>
#include <unordered_set>

namespace firstdawn {
int Game::pathDirection(const Unit& unit,size_t next) const {
    const auto& directions=rules_.rivalOpening.directions;
    const int x=int(next%rules_.width), y=int(next/rules_.width);
    for (size_t i=0;i<directions.size();++i)
        if (wrap(int64_t(unit.x)+directions[i].first)==x && unit.y+directions[i].second==y) return int(i);
    return -1;
}

std::vector<size_t> Game::travelPath(const Unit& u,int gx,int gy,int posture,bool freeRail) const {
    const int width=rules_.width, height=rules_.height, allowance=unitMovement(u);
    const auto domain=rules_.units[size_t(u.type)].domain;
    const bool human=u.owner==0;
    auto cell=[width](int x,int y) {return size_t(y)*width+x;};
    auto deltaX=[&](int x) {
        int dx=gx-x;
        if (rules_.wrapX && std::abs(dx)>width/2) dx+=dx>0 ? -width : width;
        return dx;
    };
    const auto start=cell(u.x,u.y), goal=cell(gx,gy);
    const auto& directions=rules_.rivalOpening.directions;
    std::unordered_set<size_t> towns,blocked,controlled,occupied;
    const bool checksControl=obeysLandControl(u);
    for (const auto& city:cities_) {
        const auto i=cell(city.x,city.y);
        if (human && city.owner && !tiles_[i].explored) continue;
        towns.insert(i);
        if (city.owner!=u.owner && (human || domain==Domain::Sea || i!=goal || atPeace(u.owner,city.owner))) blocked.insert(i);
    }
    for (const auto& other:units_) {
        const auto i=cell(other.x,other.y);
        if (other.owner==u.owner) {occupied.insert(i);continue;}
        if (other.transport) continue;
        if ((human || (domain==Domain::Sea && rules_.coastalSight.enabled)) && !seesUnit(u.owner,other)) continue;
        occupied.insert(i);
        if (human || domain==Domain::Sea || i!=goal) blocked.insert(i);
        if (checksControl && rules_.terrains[size_t(tiles_[i].terrain)].land) {
            for (const auto& d:directions) {
                const int x=wrap(int64_t(other.x)+d.first),y=other.y+d.second;
                if (x>=0 && x<width && y>=0 && y<height) controlled.insert(cell(x,y));
            }
        }
    }
    for (auto i:towns) controlled.erase(i);
    if (blocked.count(goal)) return {};
    // Put the direction toward the goal first among equally cheap, equally short paths.
    std::array<std::vector<int>,9> order;
    std::vector<bool> firstAllowed(directions.size(),true);
    if (!human && domain==Domain::Land) for (size_t i=0;i<directions.size();++i) firstAllowed[i]=rivalRouteStep(u,int(i),posture);
    for (int sy=-1;sy<=1;++sy) for (int sx=-1;sx<=1;++sx) {
        auto& indices=order[size_t((sy+1)*3+sx+1)];
        for (size_t i=0;i<directions.size();++i) indices.push_back(int(i));
        auto deviation=[&](int i){return std::abs(sx-directions[size_t(i)].first)+std::abs(sy-directions[size_t(i)].second);};
        std::stable_sort(indices.begin(),indices.end(),[&](int a,int b){return deviation(a)<deviation(b);});
    }
    auto neighbors=[&](size_t at,const auto& emit) {
        const int x=int(at%width),y=int(at/width),dx=deltaX(x);
        const int sx=(dx>0)-(dx<0), sy=(gy>y)-(gy<y);
        for (const int i:order[size_t((sy+1)*3+sx+1)]) {
            if (at==start && !firstAllowed[size_t(i)]) continue;
            const auto d=directions[size_t(i)];
            const int nx=wrap(int64_t(x)+d.first), ny=y+d.second;
            if (nx<0 || nx>=width || ny<0 || ny>=height) continue;
            const auto next=cell(nx,ny);
            if (blocked.count(next) || (!occupied.count(next) && controlled.count(at) && controlled.count(next))) continue;
            const auto& to=tiles_[next];
            const bool known=!human || to.explored;
            if (known) {
                const bool land=rules_.terrains[size_t(to.terrain)].land;
                if ((domain==Domain::Land && !land) || (domain==Domain::Sea && land && !towns.count(next))) continue;
                if (!human && domain==Domain::Sea && land && next!=goal) continue;
            }
            const int cost=known && (!human || tiles_[at].explored) ? travelCost(u,tiles_[at],to,human) : 3;
            if (!rules_.allowFirstStep && cost>allowance) continue;
            emit(next,uint64_t(std::min(allowance,cost)));
        }
    };
    // Rival rail travel can cost zero. Ordered human rail travel uses the road rate.
    auto estimate=[&](size_t at)->uint64_t {
        return freeRail ? 0 : std::max(std::abs(deltaX(int(at%width))),std::abs(gy-int(at/width)));
    };
    std::vector<size_t> path;
    scrp::PathFinder::findWeighted(start,goal,neighbors,estimate,path);
    return path;
}

bool Game::followGoTo(EntityId id,std::string& message) {
    auto found=std::find_if(units_.begin(),units_.end(),[&](const Unit& unit){return unit.id==id;});
    if (found==units_.end() || !found->goTo) return false;
    const auto goal=*found->goTo;
    bool moved=false;
    while (found!=units_.end() && found->moves>0) {
        std::vector<size_t> path;
        if (!rules_.improvedHumanRoutes && rules_.units[found->type].domain==Domain::Land) {
            const int dir=classicRouteDirection(*found,goal.first,goal.second,0);
            if (dir>=0) {
                const auto step=rules_.rivalOpening.directions[size_t(dir)];
                path.push_back(size_t(found->y+step.second)*rules_.width+wrap(int64_t(found->x)+step.first));
            }
        } else path=travelPath(*found,goal.first,goal.second,0);
        if (path.empty()) {found->goTo.reset();message="notice.goto_unreachable";return moved;}
        for (const auto next:path) {
            auto& u=*found;
            const int direction=pathDirection(u,next);
            const auto d=rules_.rivalOpening.directions.at(size_t(direction));
            const int nx=int(next%rules_.width),ny=int(next/rules_.width);
            const auto& tile=tiles_[next];
            const auto* city=cityAt(nx,ny);
            const auto domain=rules_.units[size_t(u.type)].domain;
            const bool land=rules_.terrains[size_t(tile.terrain)].land;
            const bool enemy=(city && city->owner) || std::any_of(units_.begin(),units_.end(),[&](const Unit& v){
                return v.owner && !v.transport && v.x==nx && v.y==ny;
            });
            if (enemy || (domain==Domain::Land && !land) || (domain==Domain::Sea && land && !city)) {
                // Replan with what the unit discovered along the previous steps.
                if (next!=path.front() && tile.explored) break;
                u.goTo.reset();message="notice.goto_unreachable";return moved;
            }
            WorldAction action;action.actor=id;action.dx=d.first;action.dy=d.second;
            action.x=nx;action.y=ny;action.visible=true;
            const auto before=moveObservers(u,nx,ny);
            if (!moveUnit({Order::GoTo,id,d.first,d.second},message)) {u.goTo.reset();return moved;}
            // A tribal encounter can add units or grant a city during the step.
            found=std::find_if(units_.begin(),units_.end(),[&](const Unit& v){return v.id==id;});
            if (found==units_.end()) return true;
            if (found->x!=nx || found->y!=ny) {message="notice.goto_travelling";return true;}
            moved=true;
            const bool arrived=found->x==goal.first && found->y==goal.second;
            if (arrived || audience_.owner>=0) found->goTo.reset();
            recordMove(action,before);
            worldActions_.push_back(std::move(action));
            if (pendingTribe_ || audience_.owner>=0) return true;
            if (arrived) {message="notice.goto_arrived";return true;}
            if (!found->goTo && domain==Domain::Air) {message="notice.air_landed";return true;}
            if (!found->moves) {message="notice.goto_travelling";return true;}
        }
    }
    message="notice.goto_travelling";return true;
}

void Game::advanceGoTo() {
    std::vector<EntityId> ordered;
    for (const auto& u:units_)
        if (!u.owner && u.moves && (u.goTo || u.returningToBase)) ordered.push_back(u.id);
    for (const auto id:ordered) {
        if (pendingTribe_ || audience_.owner>=0 || governmentChoice_ || conquestChoice()) break;
        const auto* u=unit(id);
        if (!u || !u->moves) continue;
        std::string message;
        if (u->returningToBase) {
            if (!returnToBase(id,message)) turnEvents_.push_back({message,{}});
        } else if (u->goTo) {
            followGoTo(id,message);
            if (message=="notice.goto_unreachable") turnEvents_.push_back({message,{}});
        }
        finishUnitMovement(id,message);
    }
}
} // namespace firstdawn
