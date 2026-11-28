#define SDL_MAIN_HANDLED
#include "game/Game.h"
#include "game/EndgameView.h"
#include "scrp/Vfs.h"
#include "scrp/Json.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
namespace {
using J=scrp::JsonValue;
int checks=0;
void check(bool value,const std::string& what) {++checks;if (!value) throw std::runtime_error(what);}
J parse(const std::string& text) {J j;check(scrp::Json::parse(text,j),"parse");return j;}
J read(const char* file) {J j;check(scrp::Json::parseAsset(file,j),file);return j;}
J& put(J& value,const char* key,J item) {
    for (auto& [name,v]:value.object) if (name==key) {v=std::move(item);return v;}
    value.object.emplace_back(key,std::move(item));return value.object.back().second;
}
void restore(Game& game,const J& state) {std::string e;if (!game.restore(state,e)) throw std::runtime_error(e);}
void order(Game& game,Command c) {std::string e;if (!game.apply(c,e)) throw std::runtime_error(e);}
void roundTrip(Game& g) {const auto s=g.snapshot();restore(g,s);}
void replay(Game& g,const J& j,bool setup=false) {std::string e;if (!g.scenario(j,e,setup)) throw std::runtime_error(e);}
void assembly(Game& game,const J& fixture,const J& start) {
    for (const auto& steps:fixture["assemblies"].array) {
        restore(game,start);
        for (const auto& step:steps.array) {
            const int slot=step.at(0).asInt(),index=step.at(1).asInt();order(game,{Order::ShipPart,0,slot});
            const auto& p=game.rules().rivalShipLayout.at(size_t(index));
            const auto* hull=game.spacecraft();
            check(hull && hull->parts.at({p[0],p[1]})==p[2],"mount "+std::to_string(index));
            const auto stats=game.shipStatistics();
            for (int k=0;k<9;++k) check(stats.connected[k]==step.at(2+k).asInt(),"connected mounts");
            check(stats.mass==step.at(11).asInt() && stats.flightTenths==step.at(12).asInt() &&
                  stats.success==step.at(13).asInt() && game.canLaunch()==bool(step.at(14).asInt()),"DOS flight calculation");
        }
        roundTrip(game);check(!game.canFitShipPart(-1),"invalid fitting");
    }
}
void gates(Game& game,const J& fixture,const J& start) {
    for (const auto& row:fixture["arrivals"].array) {
        const int mask=row.at(0).asInt(),due=row.at(1).asInt(),expected=row.at(2).asInt();
        auto state=start;J fleet=parse("[]");
        for (const auto& p:game.participants()) {
            const int bit=1<<p.slot;if (!(mask&bit)) continue;
            auto ship=parse("{\"parts\":[[11,5,1]],\"launched\":true,\"departure\":1970}");
            put(ship,"owner",parse(std::to_string(p.owner)));
            put(ship,"arrival",scrp::Json::uint64Value((due&bit) ? 1981 : 1982));
            if (p.owner) fleet.array.push_back(ship);
            else {put(state,"spaceship",parse("[1,0,0,0,0,0]"));put(state,"player_spacecraft",ship);}
        }
        put(state,"rival_spacecraft",std::move(fleet));restore(game,state);order(game,{Order::EndTurn});
        const auto& result=game.spaceArrival();
        check(expected<0 ? !result : result && game.participant(result->owner)->slot==expected,"arrival mask "+std::to_string(mask)+"/"+std::to_string(due));
        if (result) {
            const bool won=!result->owner;roundTrip(game);const auto score=game.finalScore();
            check(score.has_value() && game.awaitingYearLimitChoice(),"arrival scoring");
            auto pending=game.snapshot();order(game,{Order::YearLimitChoice,0,0,0,"finish"});roundTrip(game);
            check(game.outcome()==(won ? GameOutcome::SpaceVictory : GameOutcome::SpaceLoss),"winner");
            restore(game,pending);order(game,{Order::YearLimitChoice,0,0,0,"continue"});
            check(!game.gameOver() && !game.awaitingYearLimitChoice() && game.finalScore()==score,"continued score");roundTrip(game);
        }
    }
}
void dockDrawing(Game& game,const J& scene,const J& reference) {
    replay(game,scene,true);
    const auto campaign=read("assets/data/campaign.json");
    const auto config=read("assets/data/game.json");
    const auto& geometry=reference["dock"];
    scrp::Localization locale;std::string error;
    check(locale.load("data/localization.json",&error,"en"),"dock language");
    size_t boxes=0,labels=0,sprites=0;
    EndgameInk ink{
        [](SDL_Rect,int){},
        [&](SDL_Rect r,int color) {
            const auto& sample=geometry["boxes"].at(boxes++);
            check(r.x==sample.at(0).asInt() && r.y==sample.at(1).asInt() && r.w-1==sample.at(2).asInt() &&
                  r.h-1==sample.at(3).asInt() && color==sample.at(4).asInt(),"dock outline");
        },
        [&](int x,int y,const std::string&,int color,bool centered,const char*) {
            const auto& sample=geometry["labels"].at(labels++);
            check(x==sample.at(0).asInt() && y==sample.at(1).asInt() && color==sample.at(2).asInt() &&
                  centered==bool(sample.at(3).asInt()),"dock label");
        },
        [&](const std::string&,SDL_Rect from,SDL_Rect dest,bool mask) {
            const auto& call=geometry["sprites"].at(sprites++);
            const auto& src=geometry["tiles"].at(size_t(call.at(2).asInt()));
            check(mask && dest.x==call.at(0).asInt() && dest.y==call.at(1).asInt() &&
                  from.x==src.at(0).asInt() && from.y==src.at(1).asInt() &&
                  from.w==src.at(2).asInt() && from.h==src.at(3).asInt() && dest.w==from.w && dest.h==from.h,"dock sprite");
        }};
    EndgameView view;view.open(EndgameView::Dock);
    view.draw(game,locale,campaign["endgame"],ink,15,ReplayStyle(config["historical_replay"]),{},0);
    check(boxes==geometry["boxes"].size() && labels==geometry["labels"].size() && sprites==geometry["sprites"].size(),"complete dock frame");
    view.input(game,SDLK_UNKNOWN,true,256,191);
    const auto dialog=view.menu(game,locale,[](const std::string& s){return int(s.size())*4;});
    view.input(game,SDLK_UNKNOWN,true,dialog.x-1,dialog.rowY(1),&dialog);
    check(view.page==EndgameView::Confirm && !game.launched(),"click outside confirmation");
    view.input(game,SDLK_UNKNOWN,true,dialog.x+5,dialog.rowY(1),&dialog);
    check(game.launched() && view.page==EndgameView::Launch,"measured confirmation row");
}
void capitalLoss(const Rules& rules,const Limits& limits) {
    for (int mode=0;mode<3;++mode) {
        Game game(rules,limits);game.newGame(1,"romans",0,"",std::nullopt,7);
        auto scene=read("tests/scenarios/conquest.json");
        auto& setup=put(scene,"setup",scene["setup"]);
        auto towns=setup["cities"];
        towns.array.push_back(parse(R"({"id":80,"name":"Ur","owner":2,"x":11,"y":23,"population":2})"));
        if (mode==2) put(towns.array[1],"production",parse(R"("palace")"));
        else put(towns.array[1],"buildings",parse(R"(["palace"])"));
        put(setup,"cities",towns);
        auto fleet=parse(R"([{"owner":2,"parts":[[11,5,1]],"launched":false,"arrival":2010}])");
        if (mode==1) put(fleet.array[0],"launched",parse("true"));
        put(setup,"rival_spacecraft",fleet);
        replay(game,scene,true);order(game,{Order::Move,1,1,0});roundTrip(game);
        check(!game.eliminated(2) && bool(game.spacecraft(2))==(mode==2),"captured palace or construction site");
    }
}
void laterDeadline(Game& game,const J& scene) {
    replay(game,scene,true);order(game,{Order::EndTurn});
    check(game.awaitingYearLimitChoice() && game.spaceArrival(),"colony choice");
    const auto result=game.finalScore();order(game,{Order::YearLimitChoice,0,0,0,"continue"});
    auto s=game.snapshot();
    put(s,"year",parse(std::to_string(game.rules().retirement.finalYear(game.difficulty())-1)));
    restore(game,s);order(game,{Order::EndTurn});roundTrip(game);
    check(game.awaitingYearLimitChoice() && game.finalScore()==result,"deadline after continuing spaceflight");
    EndgameView view;
    for (auto page:{EndgameView::ArrivalNews,EndgameView::Conquerors}) {
        view.open(page);view.finalBanner=true;view.input(game,SDLK_RETURN,false,0,0);
        check(view.page==EndgameView::Dynasty,"coincident ending newspapers");
    }
    order(game,{Order::YearLimitChoice,0,0,0,"finish"});roundTrip(game);
    check(game.outcome()==GameOutcome::YearLimit && game.finalScore()==result,"frozen colony result at retirement");
}
void journey(Game& game,J scene) {
    replay(game,scene,true);order(game,{Order::EndTurn});check(game.unfittedParts()[0]==1,"construction");
    EndgameView view;view.fitting(game,0);check(view.page==EndgameView::Dock && game.canLaunch(),"automatic structural");
    view.input(game,SDLK_l,false,0,0);check(view.page==EndgameView::Confirm,"launch control");
    view.input(game,SDLK_ESCAPE,false,0,0);check(!game.launched(),"cancel launch");
    view.input(game,SDLK_UNKNOWN,true,260,192);view.input(game,SDLK_DOWN,false,0,0);
    view.input(game,SDLK_RETURN,false,0,0);check(view.page==EndgameView::Launch && game.launched(),"confirmed launch");
    roundTrip(game);const auto eta=*game.spacecraft()->arrival;const auto flight=game.projectedLanding();
    check(!game.canProduce(10,"ss_component") && !game.canLaunch(),"launch freezes fittings");
    while (game.year()<eta) order(game,{Order::EndTurn});
    check(game.spaceArrival() && !game.spaceArrival()->owner,"human flight through arrival");
    check(game.recordedScore() && game.recordedScore()->shipPopulation==flight->population && game.recordedScore()->shipSuccess==flight->success,"colony score");
    order(game,{Order::YearLimitChoice,0,0,0,"finish"});roundTrip(game);
}
}
int spaceflightUI();
int main(int argc,char** argv) {try {
    if (argc==2 && std::string(argv[1])=="--ui") return spaceflightUI();
    scrp::Vfs::mountDir(".");scrp::Vfs::mountDir("assets");
    Rules rules;Limits limits;std::string e;check(rules.load(e)&&limits.load(e),e);
    Game game(rules,limits);game.newGame(1,"romans",0,"",std::nullopt,7);
    const auto scene=read("tests/scenarios/spaceflight.json");replay(game,scene,true);
    auto state=game.snapshot();put(state,"spaceship",parse("[0,0,0,0,0,0]"));
    state.object.erase(std::remove_if(state.object.begin(),state.object.end(),[](const auto& p){return p.first=="player_spacecraft";}),state.object.end());
    put(state,"unfitted_ship_parts",parse("[40,20,20]"));
    const auto reference=read("tests/fixtures/spaceflight.json");assembly(game,reference,state);
    gates(game,reference,state);game.newGame(1,"romans",0,"",std::nullopt,7);journey(game,scene);
    game.newGame(1,"romans",0,"",std::nullopt,7);dockDrawing(game,scene,reference);
    capitalLoss(rules,limits);game.newGame(1,"romans",0,"",std::nullopt,7);
    laterDeadline(game,read("tests/scenarios/alpha_centauri.json"));
    std::cout<<"Spaceflight: "<<checks<<" checks passed\n";return 0;
} catch(const std::exception& e) {std::cerr<<"Spaceflight: "<<e.what()<<'\n';return 1;}}
