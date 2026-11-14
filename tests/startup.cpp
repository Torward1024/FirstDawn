#include "game/Startup.h"
#include "scrp/Vfs.h"
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
using J=scrp::JsonValue;
static int checks=0;
#define CHECK(value) do {++checks;if (!(value)) throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #value);} while(false)
J& field(J& value,const std::string& key) {
    for (auto& f:value.object) if (f.first==key) return f.second;
    throw std::runtime_error("Missing fixture field: "+key);
}
std::string encode(const J& value) {
    std::string result;CHECK(scrp::Json::stringify(value,result));return result;
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));
        Rules rules;Limits limits;std::string error;
        CHECK(rules.load(error));CHECK(limits.load(error));
        Game game(rules,limits);game.newGame(73,"",-1,"",std::nullopt,1);
        CHECK(game.difficulty()==rules.research.difficulty && game.leader()=="Caesar");
        const auto baseline=encode(game.snapshot()),rulesBefore=encode(rules.source);
        Game emperor(rules,limits);emperor.newGame(73,"russians",4,"Alexey",std::nullopt,1);
        CHECK(emperor.civilization()=="russians" && emperor.leader()=="Alexey" && emperor.difficulty()==4);
        CHECK(emperor.researchCost()>game.researchCost());
        CHECK(emperor.researchChoices().size()==5 && game.researchChoices().size()==7);
        CHECK(encode(emperor.rules().source)==rulesBefore && encode(rules.source)==rulesBefore);
        Game restored(rules,limits);restored.newGame(9,"greeks",1);
        CHECK(restored.restore(emperor.snapshot(),error));
        CHECK(encode(restored.snapshot())==encode(emperor.snapshot()));
        CHECK(restored.researchCost()==emperor.researchCost() && restored.difficulty()==4);
        CHECK(restored.apply({Order::EndTurn},error));CHECK(emperor.apply({Order::EndTurn},error));
        CHECK(encode(restored.snapshot())==encode(emperor.snapshot()));
        // Difficulty affects actual city happiness, not only the setup display.
        CHECK(game.apply({Order::FoundCity,1,0,0,"Rome"},error));
        auto city=game.snapshot();field(field(city,"cities").array[0],"population")=scrp::Json::uint64Value(5);
        CHECK(game.restore(city,error));const auto easyUnhappy=game.cityOutput(game.cities()[0].id).unhappy;
        field(field(city,"setup"),"difficulty").number=4;
        CHECK(game.restore(city,error));CHECK(game.cityOutput(game.cities()[0].id).unhappy>easyUnhappy);
        // Invalid setup data cannot replace an existing game.
        const auto before=encode(game.snapshot());
        for (int i=0;i<11;++i) {
            auto broken=game.snapshot();auto& setup=field(broken,"setup");
            if (i==0) setup=J{};
            if (i==1) field(setup,"difficulty").number=-1;
            if (i==2) field(setup,"difficulty").number=5;
            if (i==3) field(setup,"difficulty").number=1.5;
            if (i==4) field(setup,"leader").str="";
            if (i==5) field(setup,"leader").str="   ";
            if (i==6) field(setup,"leader").str="Bad\nName";
            if (i==7) field(setup,"leader").str=std::string(1,char(0xff));
            if (i==8) field(setup,"difficulty").type=J::Type::String;
            if (i==9) broken.object.erase(std::remove_if(broken.object.begin(),broken.object.end(),[](const auto& p){return p.first=="setup";}),broken.object.end());
            if (i==10) field(broken,"schema_version").number=4;
            CHECK(!game.restore(broken,error));CHECK(encode(game.snapshot())==before);
        }
        for (int level:{-2,5}) {
            bool failed=false;try {game.newGame(9,"romans",level);} catch (const std::exception&) {failed=true;}
            CHECK(failed);CHECK(encode(game.snapshot())==before);
        }
        auto old=emperor.snapshot();
        CHECK(old["schema_version"].asInt()==3);
        field(old,"schema_version").number=1;
        old.object.erase(std::remove_if(old.object.begin(),old.object.end(),[](const auto& p){return p.first=="setup";}),old.object.end());
        CHECK(restored.restore(old,error));CHECK(restored.difficulty()==rules.research.difficulty && restored.leader()=="Stalin");
        Limits capped=limits;capped.leaderNameBytes=4;
        Game named(rules,capped);named.newGame(1,"romans",2,u8"\u00c9ve");
        CHECK(named.leader()==u8"\u00c9ve");
        auto tooLong=named.snapshot();field(field(tooLong,"setup"),"leader").str="12345";
        CHECK(!named.restore(tooLong,error) && named.leader()==u8"\u00c9ve");
        // Navigation is a draft. Back/cancel/load requests never change game state.
        game.newGame(73,"",-1,"",std::nullopt,1);Startup flow;flow.begin(game,false);
        flow.back();CHECK(flow.step==Startup::Step::Main);
        CHECK(flow.choose(rules,limits)==Startup::Action::None && flow.step==Startup::Step::Size);
        flow.choose(rules,limits);CHECK(flow.step==Startup::Step::Difficulty);
        flow.move(4,rules);flow.choose(rules,limits);
        CHECK(flow.difficulty==4 && flow.step==Startup::Step::Competition);
        flow.choose(rules,limits);CHECK(flow.step==Startup::Step::Civilization);
        const auto available=flow.civilizationChoices(rules);
        flow.selected=size_t(std::find(available.begin(),available.end(),size_t(rules.civilization("greeks")))-available.begin());
        flow.choose(rules,limits);
        CHECK(flow.step==Startup::Step::Leader && flow.leader=="Alexander");
        flow.input(u8"\u00c9ve",capped);CHECK(flow.leader==u8"\u00c9ve");
        flow.input("x",capped);CHECK(flow.leader==u8"\u00c9ve");
        flow.backspace();flow.backspace();CHECK(flow.leader==u8"\u00c9");
        flow.backspace();CHECK(flow.leader.empty() && flow.choose(rules,capped)==Startup::Action::None);
        flow.input("Ada",capped);CHECK(flow.choose(rules,capped)==Startup::Action::Start);
        flow.back();CHECK(flow.step==Startup::Step::Civilization);
        flow.choose(rules,capped);CHECK(flow.leader=="Ada");
        flow.back();flow.back();CHECK(flow.step==Startup::Step::Competition);
        flow.back();CHECK(flow.step==Startup::Step::Difficulty && flow.selected==4);
        flow.back();CHECK(flow.step==Startup::Step::Size);flow.back();flow.selected=1;CHECK(flow.choose(rules,limits)==Startup::Action::Load && flow.open());
        CHECK(encode(game.snapshot())==baseline);
        flow.begin(game,true);flow.selected=2;flow.choose(rules,limits);CHECK(!flow.open());
        flow.begin(game,true);flow.back();CHECK(!flow.open());
        flow.begin(game,false);flow.move(-1000,rules);CHECK(flow.selected<flow.rows(rules));
        flow.selected=2;CHECK(flow.choose(rules,limits)==Startup::Action::Quit);
        for (bool resume:{false,true}) {
            flow.begin(game,resume);flow.selected=flow.hallRow();
            CHECK(flow.choose(rules,limits)==Startup::Action::HallOfFame && flow.step==Startup::Step::Main);
        }
        flow.step=Startup::Step::Leader;flow.leader="Caesar";flow.edited=false;
        flow.input("\n",limits);CHECK(flow.leader=="Caesar" && !flow.edited);
        flow.input(std::string(1,char(0xff)),limits);CHECK(flow.leader=="Caesar");
        std::cout<<"FirstDawn startup: "<<checks<<" checks passed\n";
        scrp::Vfs::unmountAll();return 0;
    } catch (const std::exception& e) {scrp::Vfs::unmountAll();std::cerr<<"Startup test failure: "<<e.what()<<'\n';return 1;}
}
