#include "SyntheticDosSave.h"
#include "game/Game.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace firstdawn;
namespace {
using namespace firstdawn::test::dos;
void check(bool result,const std::string& message) {if (!result) throw std::runtime_error(message);}
int word(const Bytes& b,int at) {return b.at(at)+256*b.at(at+1);}
std::string encoded(const Game& game) {
    std::string data;check(scrp::Json::stringify(game.snapshot(),data),"serialize campaign");return data;
}
int continueRound(Game& g,Game& resumed) {
    const auto first=g.turn();
    for (int n=0;n<250;++n) {
        if (g.gameOver()) return n;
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
        else if (g.turn()>first && !g.turnPending()) return n;
        // Cross the JSON boundary before every decision, including interruptions
        // inside the owner turn, and compare with a continuously running game.
        std::string error,reply;
        scrp::JsonValue checkpoint;
        check(scrp::Json::parse(encoded(g),checkpoint),"read campaign checkpoint");
        check(resumed.restore(checkpoint,error),error);
        std::string message;const bool accepted=g.apply(cmd,message);check(accepted,"continue original campaign: "+message);
        check(resumed.apply(cmd,reply) && reply==message,"restored campaign returned a different decision");
        check(encoded(g)==encoded(resumed),"restoring before a player decision changed the campaign");
    }
    throw std::runtime_error("Original campaign round did not finish");
}
int roundTrip(Game& first,const Rules& rules,const Limits& limits) {
    std::string error;Game second(rules,limits);
    check(second.restore(first.snapshot(),error),error);
    check(encoded(first)==encoded(second),"round-trip changed the imported campaign");
    int decisions=0;
    for (int round=0;round<2 && !first.gameOver();++round) decisions+=continueRound(first,second);
    check(second.restore(first.snapshot(),error),error);
    return decisions;
}
void resumeEarthCampaign(const Rules& rules,const Limits& limits,const scrp::SaveStore& saves,
                        const char* scenario,const char* tribe,int seed,int difficulty,int civilizations) {
    const std::string path=std::string("tests/scenarios/")+scenario+".json";
    std::ifstream file(path);
    scrp::JsonValue script,step;
    check(file && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),script),"read "+path);
    check(scrp::Json::parse(R"({"commands":[]})",step),"create campaign command");
    auto world=rules.generation.defaults;world.earth=true;
    Game continuous(rules,limits);continuous.newGame(seed,tribe,difficulty,"",world,civilizations,{},true);
    Game resumed=continuous;
    std::string error;
    for (const auto& command:script["commands"].array) {
        check(resumed.save(saves,"earth-resume.json",error),error);
        Game fresh(rules,limits);
        check(fresh.load(saves,"earth-resume.json",error),error);
        step.object.front().second.array={command};
        check(continuous.scenario(step,error),error);check(fresh.scenario(step,error),error);
        check(encoded(continuous)==encoded(fresh) && continuous.fameId()==fresh.fameId(),path+" diverged after "+command["order"].str);
        resumed=std::move(fresh);
    }
    step.object.front().second.array.clear();
    step.object.emplace_back("expect",script["expect"]);
    check(resumed.scenario(step,error),error);
    std::cout<<scenario<<": all "<<script["commands"].size()<<" commands resumed from disk through "<<resumed.outcomeName()<<'\n';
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
            for (int j:{26,27}) if (s[p+j]!=255) ++units;
        }
        for (int civ=0;civ<8;++civ) for (int u=0;u<127;++u) units+=s[0x26c0+(128*civ+u)*12+3]!=255;
        check(g.cities().size()==cities && g.units().size()==units,"roster mismatch");
        check(g.money()==unsigned(word(s,0x138+2*h.human)) && g.researchAdvanceCount()==unsigned(word(s,0x4d8+2*h.human)),"economy or advance count");
        const int settlers=word(s,0x158+56*h.human);
        check(g.reportedActiveForces().at(size_t(rules.unit("settlers")))==(settlers<32768 ? settlers : settlers-65536),"military advisor census");
        for (const auto& player:g.participants()) if (h.alive&(1<<player.slot))
            check(g.researchAdvanceCount(player.owner)==unsigned(word(s,0x4d8+2*player.slot)),"rival advance count");
        for (int slot=1;slot<8;++slot) if (word(s,0x778+2*slot)!=65535) {
            const int owner=slot==h.human ? 0 : slot;
            check(g.participant(owner) && g.eliminated(owner)==!(h.alive&(1<<slot)),"historical roster or eliminated color");
        }
        if (exportDir) check(g.save(scrp::SaveStore(exportDir),"slot-"+std::to_string(i)+".json",error),error);
        const int decisions=roundTrip(g,rules,limits);
        std::cout<<"DOS slot "<<i<<", turn "<<h.turn<<", cities "<<cities<<", units "<<units
                 <<", "<<decisions<<" restored decisions passed\n";++count;
    }
    check(count>0,"No original saves in the selected folder");
    if (exportDir) {
        const scrp::SaveStore store(exportDir);
        resumeEarthCampaign(rules,limits,store,"earth_rome_retirement","romans",25616,2,7);
        resumeEarthCampaign(rules,limits,store,"earth_russian_defeat","russians",26258,4,3);
    }
}
}
int main(int argc,char** argv) {
    try {
        check(scrp::Vfs::mountDir("assets"),"mount game data");std::string error;
        Rules rules;Limits limits;check(rules.load(error) && limits.load(error),error);
        auto s=state(),m=mapPage(true);Game g(rules,limits);
        s[0x1508+28*6+6]=0;
        setWord(s,0x158+2*(28*2+1),-3);
        check(g.importDosSave(s,m,error),error);
        check(g.civilization()=="babylonians" && g.money()==105 && g.tradeRates()==std::array<int,3>{2,3,5},"human color mapping or rates");
        check(g.units().size()==2 && g.units().back().veteran && g.cities().size()==1 && g.cities()[0].name=="Fixture","reserve or city name");
        check(g.reportedActiveForces().at(size_t(rules.unit("militia")))==-3,"signed military tally independent of the reserve roster");
        Game mobilized(rules,limits);
        check(mobilized.restore(g.snapshot(),error),error);
        const auto& reserve=mobilized.units().back();
        check(reserve.cityReserve && mobilized.apply({Order::Activate,reserve.id,0,0,{},reserve.home},error),error);
        check(mobilized.reportedActiveForces().at(size_t(rules.unit("militia")))==-2,"waking a stored defender updates the field tally");
        check(g.cities()[0].food==7 && g.tile(8,9)->road && g.tile(8,9)->explored,"food or terrain flags");
        const auto cache=g.snapshot()["replacement_sites"];
        check(cache["cells"].at(9*80+8).at(0).asInt()==12 && g.tile(10,9)->landClaim==0,"saved site score and land claim");
        const int region=cache["cells"].at(9*80+8).at(1).asInt();
        check(cache["dos_regions"].at(region).at(0).asInt()==1 && cache["dos_regions"].at(region).at(1).asInt()==234 &&
              cache["site_counts"].at(region).asInt()==17,"saved region rank, historical area and site count");
        Game later(rules,limits);auto newer=s;setWord(newer,0,2);setWord(newer,8,-3960);
        check(later.importDosSave(newer,m,error),error);check(later.fameId()==g.fameId(),"campaign identity changed between DOS checkpoints");
        setWord(newer,0,200);setWord(newer,8,1);setWord(newer,0x93ba,240);
        check(later.importDosSave(newer,m,error),error);
        check(later.turn()==200 && later.peaceTurns()==241,"DOS resumes the human AD phase on the saved date");
        check(later.apply({Order::Retire},error),error);
        Game reopened(rules,limits);check(reopened.restore(later.snapshot(),error),error);
        check(reopened.peaceTurns()==241 && reopened.recordedScore()->peaceTurns==241,"JSON reload repeated the DOS resume tick");
        setWord(newer,0x93ba,65535);check(later.importDosSave(newer,m,error) && later.peaceTurns()==0,"DOS peace word wrap");
        auto before=encoded(g);s.pop_back();check(!g.importDosSave(s,m,error),"accepted truncated SVE");
        check(!g.importDosSave(state(),mapPage(false),error),"accepted mismatched MAP");
        check(encoded(g)==before,"failed import changed live game");
        roundTrip(g,rules,limits);
        if (argc>=2) {check(scrp::Vfs::mountDir(argv[1]),"mount original saves");original(rules,limits,argc==3 ? argv[2] : nullptr);}
        std::cout<<"DOS save checks passed\n";return 0;
    } catch (const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
