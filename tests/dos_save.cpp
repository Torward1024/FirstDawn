#include "SyntheticDosSave.h"
#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
namespace {
using namespace firstdawn::test::dos;
void check(bool result,const std::string& message) {if (!result) throw std::runtime_error(message);}
int word(const Bytes& b,int at) {return b.at(at)+256*b.at(at+1);}
std::string encoded(const Game& game) {
    std::string data;check(scrp::Json::stringify(game.snapshot(),data),"serialize campaign");return data;
}
void continueRound(Game& g) {
    const auto first=g.turn();
    for (int n=0;n<250 && !g.gameOver();++n) {
        Command cmd{Order::EndTurn};
        const auto& a=g.audience();
        if (a.owner>=0) {
            cmd={Order::Audience,0,a.owner,0,a.received ? "leave" : "decline"};
            if (a.offer=="advances") {
                if (a.paymentNotice()) cmd.name="acknowledge";
                else {auto choices=g.audienceAdvances();check(!choices.empty(),"unanswerable exchange");cmd.name=g.rules().technologies[choices.front()].id;}
            }
        } else if (g.governmentChoice()) {cmd.order=Order::Government;cmd.name=g.governmentChoices().back();}
        else if (g.needsResearchChoice() || g.conquestChoice()) {
            cmd.order=Order::Research;
            if (g.conquestChoice()) {
                auto it=std::find_if(g.rules().technologies.begin(),g.rules().technologies.end(),[&](const auto& t){return g.canTakeTechnology(t.id);});
                check(it!=g.rules().technologies.end(),"empty conquest choices");cmd.name=it->id;
            }
            else {auto choices=g.researchChoices();check(!choices.empty(),"empty research list");cmd.name=g.rules().technologies[choices.front()].id;}
        } else if (g.awaitingYearLimitChoice()) {cmd.order=Order::YearLimitChoice;cmd.name="continue";}
        else if (g.turn()>first && !g.turnPending()) return;
        std::string message;const bool accepted=g.apply(cmd,message);check(accepted,"continue original campaign: "+message);
    }
    check(g.gameOver() || g.turn()>first,"round did not finish");
}
void roundTrip(Game& first,const Rules& rules,const Limits& limits) {
    std::string error;Game second(rules,limits);
    check(second.restore(first.snapshot(),error),error);
    check(encoded(first)==encoded(second),"round-trip changed the imported campaign");
    continueRound(first);continueRound(second);check(encoded(first)==encoded(second),"continuations diverged");
    check(second.restore(first.snapshot(),error),error);
}
void original(const Rules& rules,const Limits& limits,const char* exportDir) {
    int count=0;
    for (int i=0;i<10;++i) {
        if (!scrp::Vfs::exists(civ1::dosSlotFile(i,".SVE"))) continue;
        Bytes s,m;std::string error;Game g(rules,limits);
        check(civ1::readDosSlot(i,s,m,error),error);check(g.importDosSave(s,m,error),error);
        const auto h=civ1::dosSaveHeader(s);
        check(g.year()==h.year && g.turn()==unsigned(h.turn) && g.difficulty()==h.difficulty,"header mismatch");
        size_t cities=0,units=0;
        for (int city=0;city<128;++city) {
            int p=0x1508+28*city;if (s[p+6]==255) continue;
            ++cities;const auto* c=g.cityAt(s[p+4],s[p+5]);
            check(c && c->population==s[p+7] && c->shields==unsigned(word(s,p+14)),"city census");
            if (s[p+6]&4) for (int j:{26,27}) if (s[p+j]!=255) ++units;
        }
        for (int civ=0;civ<8;++civ) for (int u=0;u<127;++u) units+=s[0x26c0+(128*civ+u)*12+3]!=255;
        check(g.cities().size()==cities && g.units().size()==units,"roster mismatch");
        check(g.money()==unsigned(word(s,0x138+2*h.human)) && g.researchAdvanceCount()==unsigned(word(s,0x4d8+2*h.human)),"economy or advance count");
        for (const auto& player:g.participants()) if (h.alive&(1<<player.slot))
            check(g.researchAdvanceCount(player.owner)==unsigned(word(s,0x4d8+2*player.slot)),"rival advance count");
        for (int slot=1;slot<8;++slot) if (word(s,0x778+2*slot)!=65535) {
            const int owner=slot==h.human ? 0 : slot;
            check(g.participant(owner) && g.eliminated(owner)==!(h.alive&(1<<slot)),"historical roster or eliminated color");
        }
        if (exportDir) check(g.save(scrp::SaveStore(exportDir),"slot-"+std::to_string(i)+".json",error),error);
        roundTrip(g,rules,limits);
        std::cout<<"DOS slot "<<i<<", turn "<<h.turn<<", cities "<<cities<<", units "<<units<<" passed\n";++count;
    }
    check(count>0,"No original saves in the selected folder");
}
}
int main(int argc,char** argv) {
    try {
        check(scrp::Vfs::mountDir("assets"),"mount game data");std::string error;
        Rules rules;Limits limits;check(rules.load(error) && limits.load(error),error);
        auto s=state(),m=mapPage(true);Game g(rules,limits);
        check(g.importDosSave(s,m,error),error);
        check(g.civilization()=="babylonians" && g.money()==105 && g.tradeRates()==std::array<int,3>{2,3,5},"human color mapping or rates");
        check(g.units().size()==2 && g.units().back().veteran && g.cities().size()==1 && g.cities()[0].name=="Fixture","reserve or city name");
        check(g.cities()[0].food==7 && g.tile(8,9)->road && g.tile(8,9)->explored,"food or terrain flags");
        const auto cache=g.snapshot()["replacement_sites"];
        check(cache["cells"].at(9*80+8).at(0).asInt()==12 && g.tile(10,9)->landClaim==0,"saved site score and land claim");
        const int region=cache["cells"].at(9*80+8).at(1).asInt();
        check(cache["dos_regions"].at(region).at(0).asInt()==1 && cache["dos_regions"].at(region).at(1).asInt()==234 &&
              cache["site_counts"].at(region).asInt()==17,"saved region rank, historical area and site count");
        Game later(rules,limits);auto newer=s;setWord(newer,0,2);setWord(newer,8,-3960);
        check(later.importDosSave(newer,m,error),error);check(later.fameId()==g.fameId(),"campaign identity changed between DOS checkpoints");
        auto before=encoded(g);s.pop_back();check(!g.importDosSave(s,m,error),"accepted truncated SVE");
        check(!g.importDosSave(state(),mapPage(false),error),"accepted mismatched MAP");
        check(encoded(g)==before,"failed import changed live game");
        roundTrip(g,rules,limits);
        if (argc>=2) {check(scrp::Vfs::mountDir(argv[1]),"mount original saves");original(rules,limits,argc==3 ? argv[2] : nullptr);}
        std::cout<<"DOS save checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
