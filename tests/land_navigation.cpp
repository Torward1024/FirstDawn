#include "game/Game.h"
#include "game/LandNavigation.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace firstdawn;
using J=scrp::JsonValue;
int checks=0;
#define CHECK(x) do{++checks;if(!(x))throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__));}while(false)
J& field(J& j,const char* key){for(auto& p:j.object)if(p.first==key)return p.second;throw std::runtime_error(key);}
std::string encoded(const J& j){std::string s;CHECK(scrp::Json::stringify(j,s));return s;}
int coldRoute(const LandNavigationRules& policy,const std::vector<RoutePoint>& directions,int width,int height,bool wrap,
              int x,int y,int targetX,int targetY,bool single,const std::function<LandRouteCell(int,int)>& cell) {
    LandRouteField field;
    return localLandRoute({policy,directions,width,height,wrap,cell},{x,y},{targetX,targetY},single,field).direction;
}
void checkSectors(const Rules& rules) {
    std::ifstream input("tests/fixtures/far_land_routes.json");J sample;
    CHECK(bool(input) && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(input),{}),sample));
    auto point=[](const J& pair)->RoutePoint {return {pair.at(0).asInt(),pair.at(1).asInt()};};
    auto contains=[](const J& rect,int x,int y) {
        return x>=rect.at(0).asInt() && y>=rect.at(1).asInt() && x<=rect.at(2).asInt() && y<=rect.at(3).asInt();
    };
    bool blocked=false;
    const auto& nav=rules.rivalLand.navigation;
    const auto& dirs=rules.rivalOpening.directions;
    const auto obstacle=point(sample["obstacle"]);
    const LandRouteGrid grid{nav,dirs,80,50,true,[&](int x,int y) {
        LandRouteCell c;c.valid=true;
        c.land=contains(sample["land"],x,y) && !contains(sample["lake"],x,y) && !(blocked && RoutePoint(x,y)==obstacle);
        return c;
    }};
    const LandSectors sectors(grid);
    std::vector<unsigned> masks(20*13);
    for (const auto& link:sample["links"].array) masks.at(link.at(0).asInt()*13+link.at(1).asInt())=link.at(2).asInt();
    for (int x=0;x<20;++x) for (int y=0;y<13;++y) CHECK(sectors.links(x,y)==masks[size_t(x)*13+y]);
    for (const auto& row:sample["projected_waypoints"].array) {
        LandRouteField field;
        const auto via=sectors.waypoint(grid,point(row.at(0)),point(row.at(1)),field);
        CHECK(via==point(row.at(2)));
    }
    const RoutePoint target=point(sample["target"]);
    for (const std::string path:{"ordinary","obstructed"}) {
        RoutePoint at=point(sample["source"]);LandRouteField field;
        for (size_t i=0;i<sample[path.c_str()].size();++i) {
            blocked=path=="obstructed" && i>=size_t(sample["block_after"].asInt());
            const bool near=std::max(std::abs(at.first-target.first),std::abs(at.second-target.second))<nav.radius;
            const auto via=near ? target : sectors.waypoint(grid,at,target,field).value();
            CHECK(via==point(sample["waypoints"].at(i)));
            const auto step=localLandRoute(grid,at,via,false,field);
            CHECK(step.direction>=0 && (step.cost==0)==(sample["field_fills"].str.at(i)=='w'));
            at.first+=dirs[step.direction].first;at.second+=dirs[step.direction].second;
            CHECK(at==point(sample[path.c_str()].at(i)));
        }
    }
    const LandRouteGrid flat{nav,dirs,161,101,true,[](int,int){LandRouteCell c;c.valid=c.land=true;return c;}};
    LandRouteField field;
    CHECK(localLandRoute(flat,{56,25},{60,25},true,field,13).direction<0);
    field={};
    CHECK(localLandRoute(flat,{56,25},{60,25},true,field,14).cost==13);
    const LandSectors wide(flat);
    CHECK(wide.waypoint(flat,{160,100},{6,98},field).has_value());
}
int main(){try{
    CHECK(scrp::Vfs::mountDir("assets"));Rules rules;Limits limits;std::string error;
    CHECK(rules.load(error));CHECK(limits.load(error));
    checkSectors(rules);
    std::ifstream f("tests/fixtures/local_land_routes.json");J fixture;
    CHECK(bool(f));CHECK(scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),fixture));
    const auto& p=rules.rivalLand.navigation;const auto& directions=rules.rivalOpening.directions;
    CHECK(fixture.size()==104);
    for(size_t i=0;i<fixture.size();++i) {
        const auto& row=fixture.at(i);
        int tx=row["target"].at(0).asInt(),ty=row["target"].at(1).asInt();
        auto cell=[&](int x,int y) {
            int dx=x-tx;if(dx>40)dx-=80;if(dx<-40)dx+=80;
            LandRouteCell c;c.valid=x>=0 && x<80 && y>=0 && y<50;
            const int code=std::abs(dx)<=7 && std::abs(y-ty)<=7 ? row["map"].at(size_t(y-ty+7)).str[size_t(dx+7)]-'0' : 0;
            c.land=code!=0 && code!=4 && code!=8;c.city=code==4 || code==8;c.road=code>=5;
            c.movement=c.land ? (code-1)%4%3+1 : 1;
            const auto key=std::to_string(x)+","+std::to_string(y);
            if(row["stacks"].contains(key.c_str()))c.stackCount=row["stacks"][key.c_str()].asInt();
            return c;
        };
        CHECK(coldRoute(p,directions,80,50,true,row["source"].at(0).asInt(),row["source"].at(1).asInt(),tx,ty,row["single"].boolean,cell)==row["direction"].asInt());
        if (i==2) {
            const LandRouteGrid grid{p,directions,80,50,true,cell};
            const RoutePoint start{row["source"].at(0).asInt(),row["source"].at(1).asInt()};
            const RoutePoint target{tx,ty};
            LandRouteField shared,fresh;
            const bool single=row["single"].boolean;
            CHECK(localLandRoute(grid,start,target,single,shared).cost>0);
            const auto reused=localLandRoute(grid,start,target,!single,shared);
            CHECK(reused.cost==0 && reused.direction==2);
            CHECK(localLandRoute(grid,start,target,!single,fresh).direction==1);
        }
    }
    auto land=[](int,int){LandRouteCell c;c.valid=c.land=true;return c;};
    auto direction=[&](int dx,int dy){return int(std::find(directions.begin(),directions.end(),std::make_pair(dx,dy))-directions.begin());};
    CHECK(coldRoute(p,directions,160,100,true,159,40,0,40,true,land)==direction(1,0));
    CHECK(coldRoute(p,directions,160,100,false,159,40,2,40,true,land)==-1);
    CHECK(coldRoute(p,directions,80,50,true,10,10,18,10,true,land)==-1);
    CHECK(coldRoute(p,directions,80,50,true,10,10,10,10,true,land)==-1);
    auto water=[](int,int){LandRouteCell c;c.valid=true;return c;};
    CHECK(coldRoute(p,directions,80,50,true,10,10,13,10,true,water)==-1);
    auto altered=p;altered.radius=0;
    bool rejected=false;try{coldRoute(altered,directions,80,50,true,10,10,13,10,true,land);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
    auto duplicate=directions;duplicate[1]=duplicate[0];rejected=false;
    try{coldRoute(p,duplicate,80,50,true,10,10,13,10,true,land);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
    auto enormous=[](int,int){LandRouteCell c;c.valid=c.land=true;c.stackCount=INT64_MAX;return c;};rejected=false;
    try{coldRoute(p,directions,80,50,true,10,10,13,10,true,enormous);}catch(const std::overflow_error&){rejected=true;}CHECK(rejected);
    for(const auto& key:{"radius","queue_budget","cost_limit","road_cost","step_cost","sector_size","sector_link_budget","sector_entry_budget"}) {
        auto source=rules.source;field(field(field(source,"rival_land"),"local_navigation"),key).number=0;Rules bad;CHECK(!bad.parse(source,error));
    }
    auto source=rules.source;field(field(source,"rival_land"),"local_navigation").object.emplace_back("unexpected",J{});Rules bad;CHECK(!bad.parse(source,error));
    source=rules.source;auto& policy=field(field(source,"rival_land"),"local_navigation");policy.object.emplace_back(policy.object.front());CHECK(!bad.parse(source,error));
    Game game(rules,limits);game.newGame(7);auto saved=game.snapshot();
    auto& oldPolicy=field(field(saved,"rules"),"rival_land").object;
    oldPolicy.erase(std::remove_if(oldPolicy.begin(),oldPolicy.end(),[](const auto& item){return item.first=="local_navigation";}),oldPolicy.end());
    Game loaded(rules,limits);CHECK(loaded.restore(saved,error));CHECK(encoded(loaded.snapshot())==encoded(game.snapshot()));
    std::cout<<"Land navigation: "<<checks<<" checks passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
