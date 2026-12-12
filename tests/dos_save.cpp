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
int continueRound(Game& g,Game& resumed,const scrp::SaveStore* disk=nullptr,const Limits* limits=nullptr) {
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
        } else if (g.awaitingYearLimitChoice()) {cmd.order=Order::YearLimitChoice;cmd.name=disk ? "finish" : "continue";}
        else if (g.turn()>first && !g.turnPending()) return n;
        // Cross the JSON boundary before every decision, including interruptions
        // inside the owner turn, and compare with a continuously running game.
        std::string error,reply;
        if (disk) {
            check(resumed.save(*disk,"campaign.json",error),error);
            Game fresh(g.rules(),*limits);check(fresh.load(*disk,"campaign.json",error),error);
            check(encoded(resumed)==encoded(fresh) && fresh.fameId()==g.fameId(),"disk resume changed the campaign");
            resumed=std::move(fresh);
        } else {
            scrp::JsonValue checkpoint;
            check(scrp::Json::parse(encoded(resumed),checkpoint),"read campaign checkpoint");
            check(resumed.restore(checkpoint,error),error);
        }
        std::string message;const bool accepted=g.apply(cmd,message);check(accepted,"continue original campaign: "+message);
        check(resumed.apply(cmd,reply) && reply==message,"restored campaign returned a different decision");
        const auto live=encoded(g),reloaded=encoded(resumed);
        if (live!=reloaded) {
            const auto offset=std::mismatch(live.begin(),live.end(),reloaded.begin(),reloaded.end()).first-live.begin();
            const size_t start=offset>60 ? size_t(offset)-60 : 0;
            throw std::runtime_error("Campaign diverged on turn "+std::to_string(g.turn())+
                " after "+cmd.name+": "+live.substr(start,140)+" / "+reloaded.substr(start,140));
        }
    }
    throw std::runtime_error("Original campaign round did not finish");
}
void fullSaveCampaign(const Rules& rules,const Limits& limits,const std::string& directory,int seed,bool automate,
                      const std::string& ending) {
    const scrp::SaveStore disk(directory);
    Game live(rules,limits);
    live.newGame(seed,"romans",0,"",std::nullopt,3);
    Game replay=live;std::string error;
    const auto settler=std::find_if(live.units().begin(),live.units().end(),[&](const Unit& u) {
        return !u.owner && rules.units[size_t(u.type)].foundCity;
    });
    check(settler!=live.units().end(),"missing initial settlers");
    size_t decisions=0;
    auto issue=[&](const Command& cmd) {
        check(replay.save(disk,"campaign.json",error) && replay.load(disk,"campaign.json",error),error);
        check(live.apply(cmd,error) && replay.apply(cmd,error),error);
        check(encoded(live)==encoded(replay),"opening changed after reload");
        ++decisions;
    };
    issue({Order::FoundCity,settler->id,0,0,"Rome"});
    if (automate) issue({Order::AutoProduction,0,0,0,{},live.capital()});
    std::ofstream years(directory+"/years-"+std::to_string(seed)+".txt");
    years<<live.turn()<<' '<<live.year()<<' '<<live.difficulty()<<'\n';
    while (!live.gameOver()) {
        check(live.turn()<1200,"campaign exceeded the classic calendar");
        const auto turn=live.turn();
        decisions+=continueRound(live,replay,&disk,&limits);
        if (live.turn()!=turn) years<<live.turn()<<' '<<live.year()<<' '<<live.difficulty()<<'\n';
        if (live.turn()%50==0) std::cout<<"Campaign turn "<<live.turn()<<", "<<decisions<<" orders"<<std::endl;
    }
    check(bool(years) && live.outcomeName()==ending,"missing calendar or unexpected campaign ending");
    check(encoded(live)==encoded(replay) && live.fameId()==replay.fameId(),"campaign ending changed after reload");
    check(replay.save(disk,"campaign.json",error),error);
    Game final(rules,limits);check(final.load(disk,"campaign.json",error),error);
    check(encoded(final)==encoded(live),"disk save lost the final campaign outcome");
    std::cout<<"Full campaign: "<<live.turn()<<" turns, "<<decisions<<" orders, "<<live.outcomeName()<<std::endl;
}
int roundTrip(Game& first,const Rules& rules,const Limits& limits,const char* exportDir=nullptr,int slot=0) {
    std::string error;Game second(rules,limits);
    check(second.restore(first.snapshot(),error),error);
    check(encoded(first)==encoded(second),"round-trip changed the imported campaign");
    int decisions=0;
    for (int round=1;round<=2 && !first.gameOver();++round) {
        decisions+=continueRound(first,second);
        if (exportDir) {
            const auto name="turn-"+std::to_string(round)+"-slot-"+std::to_string(slot)+".json";
            check(first.save(scrp::SaveStore(exportDir),name,error),error);
        }
    }
    check(second.restore(first.snapshot(),error),error);
    return decisions;
}
scrp::JsonValue readScenario(const std::string& path) {
    std::ifstream file(path);
    scrp::JsonValue script;
    check(file && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),script),"read "+path);
    return script;
}
void resumeCampaign(Game& continuous,const Limits& limits,const scrp::SaveStore& saves,
                    const std::string& path,const scrp::JsonValue& script) {
    scrp::JsonValue step;
    check(scrp::Json::parse(R"({"commands":[]})",step),"create campaign command");
    std::string error;
    if (!continuous.scenario(script,error,true)) throw std::runtime_error(path+" setup: "+error);
    Game resumed=continuous;
    for (const auto& command:script["commands"].array) {
        check(resumed.save(saves,"resume.json",error),error);
        Game fresh(continuous.rules(),limits);
        check(fresh.load(saves,"resume.json",error),error);
        check(encoded(resumed)==encoded(fresh),path+" changed on load before "+command["order"].str);
        step.object.front().second.array={command};
        check(continuous.scenario(step,error),error);check(fresh.scenario(step,error),error);
        check(encoded(continuous)==encoded(fresh) && continuous.fameId()==fresh.fameId(),path+" diverged after "+command["order"].str);
        resumed=std::move(fresh);
    }
    step.object.front().second.array.clear();
    if (script.contains("expect")) step.object.emplace_back("expect",script["expect"]);
    check(resumed.scenario(step,error),error);
    check(resumed.save(saves,"resume.json",error),error);
    Game final(continuous.rules(),limits);check(final.load(saves,"resume.json",error),error);
    check(encoded(continuous)==encoded(final),path+" changed on final load");
    std::cout<<path<<": "<<script["commands"].size()<<" commands resumed from disk through "<<resumed.outcomeName()<<'\n';
}
void resumeNewCampaign(const Rules& rules,const Limits& limits,const scrp::SaveStore& saves,
                       const std::string& path,const std::string& tribe,int seed,int difficulty,int civilizations,bool earth) {
    const auto script=readScenario(path);
    std::optional<WorldSettings> world;
    if (earth) {world=rules.generation.defaults;world->earth=true;}
    Game game(rules,limits);
    game.newGame(seed,tribe,difficulty,"",world,civilizations,{},!script.contains("setup"));
    resumeCampaign(game,limits,saves,path,script);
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
        if (exportDir) {
            check(g.save(scrp::SaveStore(exportDir),"slot-"+std::to_string(i)+".json",error),error);
            std::ofstream votes(std::string(exportDir)+"/council-"+std::to_string(i)+".txt");
            for (const auto& a:g.participants()) for (const auto& b:g.participants())
                if (a.owner && b.owner && a.owner!=b.owner && !g.eliminated(a.owner) && !g.eliminated(b.owner))
                    votes<<a.slot<<' '<<b.slot<<' '<<g.favorsWar(a.owner,b.owner)<<'\n';
            check(bool(votes),"Cannot export council decisions");
        }
        const int decisions=roundTrip(g,rules,limits,exportDir,i);
        std::cout<<"DOS slot "<<i<<", turn "<<h.turn<<", cities "<<cities<<", units "<<units
                 <<", "<<decisions<<" restored decisions passed\n";++count;
    }
    check(count>0,"No original saves in the selected folder");
    if (exportDir) {
        const scrp::SaveStore store(exportDir);
        resumeNewCampaign(rules,limits,store,"tests/scenarios/earth_rome_retirement.json","romans",25616,2,7,true);
        resumeNewCampaign(rules,limits,store,"tests/scenarios/earth_russian_defeat.json","russians",26258,4,3,true);
    }
}
}
int main(int argc,char** argv) {
    try {
        check(scrp::Vfs::mountDir("assets"),"mount game data");std::string error;
        Rules rules;Limits limits;check(rules.load(error) && limits.load(error),error);
        if (argc==3 && std::string(argv[1])=="--full-save-campaign") {
            fullSaveCampaign(rules,limits,argv[2],93,false,"defeat");
            fullSaveCampaign(rules,limits,argv[2],3,true,"year_limit");
            return 0;
        }
        if ((argc==4 || argc==5) && std::string(argv[1])=="--resume-scenarios") {
            if (argc==5) check(scrp::Vfs::mountDir(argv[4]),"Mount licensed reference installation");
            std::ifstream f(argv[2]);scrp::JsonValue manifest;
            check(f && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),manifest) && manifest.isArray(),"Invalid campaign list");
            scrp::SaveStore saves(argv[3]);int errors=0;
            for (const auto& row:manifest.array) try {
                if (row.contains("dos_slot")) {
                    Bytes state,map;
                    check(civ1::readDosSlot(row["dos_slot"].asInt(),state,map,error),error);
                    Game game(rules,limits);
                    check(game.importDosSave(state,map,error),error);
                    resumeCampaign(game,limits,saves,row["path"].str,readScenario(row["path"].str));
                } else resumeNewCampaign(rules,limits,saves,row["path"].str,row["tribe"].str,row["seed"].asInt(),
                    row["difficulty"].asInt(),row["civilizations"].asInt(),row["earth"].boolean);
            } catch (const std::exception& e) {
                ++errors;std::cerr<<row["path"].str<<": "<<e.what()<<'\n';
            }
            return errors ? 1 : 0;
        }
        auto s=state(),m=mapPage(true);Game g(rules,limits);
        s[0x1508+28*6+6]=0;
        // Two rival sites with a vacant slot between them and historical forces
        // that deliberately differ from the current synthetic roster.
        for (const int slot:{16,18}) {
            s[0x6660+slot]=0;s[0x66e0+slot]=2;s[0x6760+slot]=uint8_t(slot+6);s[0x67e0+slot]=20;
        }
        s[0x6660+19]=255;s[0x66e0+19]=2;
        const int regionOffset=2*(16+1);
        setWord(s,0x548+regionOffset,5);setWord(s,0x788+regionOffset,7);
        setWord(s,0x888+regionOffset,13);setWord(s,0x988+regionOffset,2);
        setWord(s,0x158+2*(28*2+1),-3);
        setWord(s,0x718+2,91);setWord(s,0x718+4,56);
        check(g.importDosSave(s,m,error),error);
        const auto imported=g.snapshot();
        uint64_t power=0;
        check(scrp::Json::readUInt64(imported["dos_military_power"].at(2),power) && power==56,
              "mapped the human strength to the wrong slot");
        auto badCensus=imported;
        for (auto& entry:badCensus.object) if (entry.first=="dos_military_power") entry.second.array.pop_back();
        Game validation(rules,limits);
        check(!validation.restore(badCensus,error),"accepted incomplete military census");
        auto oneWay=s;
        setWord(oneWay,0x648+2*(8+2),1);
        setWord(oneWay,0x648+2*(16+1),64);
        check(validation.importDosSave(oneWay,m,error) && validation.hasContact(1,0) && !validation.hasContact(0,1),
              "lost the rival's one-sided contact");
        check(validation.restore(validation.snapshot(),error) && validation.hasContact(1,0) && !validation.hasContact(0,1),
              "changed diplomatic direction after reload");
        for (bool overview:{false,true}) {
            const auto report=validation.embassyReport(1,overview);
            check(report && report->relations.empty(),"a rival-only contact leaked into the player's report");
        }
        auto council=oneWay;
        setWord(council,12,14);setWord(council,0x778+2*3,3);
        const int third=0x26c0+12*(128*3+4);
        std::copy_n(council.begin()+0x26c0+12*(128+4),12,council.begin()+third);
        council[third+1]=27;
        setWord(council,0x718+2*3,55);
        check(validation.importDosSave(council,m,error) && !validation.favorsWar(1,3),
              "council ignored a stronger human opponent");
        setWord(council,0x718+2*3,56);
        check(validation.importDosSave(council,m,error) && validation.favorsWar(1,3),
              "equal military strength should permit war");
        setWord(council,0x888+2*(16*3+1),14);
        check(validation.importDosSave(council,m,error) && !validation.favorsWar(1,3),
              "council ignored regional danger to its cities");
        Game turn(g),resumed(rules,limits);
        check(resumed.restore(imported,error),error);
        continueRound(turn,resumed);
        const auto after=turn.snapshot();
        check(scrp::Json::readUInt64(after["dos_military_power"].at(2),power) && power==2,
              "city reserve omitted from military strength");
        check(imported["dos_barbarian_slot_active"].type==scrp::JsonValue::Type::Bool &&
              !imported["dos_barbarian_slot_active"].boolean,"inactive barbarian slot on DOS import");
        auto legacyRoster=imported;
        legacyRoster.object.erase(std::remove_if(legacyRoster.object.begin(),legacyRoster.object.end(),
            [](const auto& field){return field.first=="dos_barbarian_slot_active" || field.first=="dos_military_power";}),legacyRoster.object.end());
        Game oldCampaign(rules,limits);
        check(oldCampaign.restore(legacyRoster,error) && oldCampaign.snapshot()["dos_barbarian_slot_active"].boolean,
              "legacy conquest eligibility changed on reload");
        const auto& sites=imported["settlement_sites"].at(0)["slots"];
        check(sites.size()==4 && sites.at(0).at(0).asInt()==22 && sites.at(1).type==scrp::JsonValue::Type::Null &&
              sites.at(2).at(0).asInt()==24 && sites.at(3).str=="cleared","sparse remembered settlement sites");
        const auto& plan=imported["replacement_sites"]["dos_plans"].at(1).at(1);
        uint64_t defense=0,attack=0,towns=0;
        check(plan.at(0).asInt()==5 && scrp::Json::readUInt64(plan.at(1),defense) && defense==7 &&
              scrp::Json::readUInt64(plan.at(2),attack) && attack==13 && scrp::Json::readUInt64(plan.at(3),towns) && towns==2,
              "historical regional plan was replaced by a live census");
        auto invalidSite=s;invalidSite[0x6760+16]=80;
        check(!g.importDosSave(invalidSite,m,error),"accepted off-map rival site");
        auto invalidPlan=s;setWord(invalidPlan,0x548+regionOffset,4);
        check(!g.importDosSave(invalidPlan,m,error),"accepted invalid regional posture");
        check(g.civilization()=="babylonians" && g.money()==105 && g.tradeRates()==std::array<int,3>{2,3,5},"human color mapping or rates");
        auto rich=s;
        setWord(rich,0x138+2*2,31000);
        Game classic(rules,limits);
        check(classic.importDosSave(rich,m,error) && classic.money()==30000,"DOS treasury ceiling at player input");
        auto extendedLimits=limits;
        extendedLimits.dosTurnTreasury.reset();
        Game extended(rules,extendedLimits);
        check(extended.importDosSave(rich,m,error) && extended.money()==31000,"unlimited DOS treasury");
        Game restoredExtended(rules,extendedLimits);
        check(restoredExtended.restore(extended.snapshot(),error) && restoredExtended.money()==31000,"extended treasury after reload");
        check(g.units().size()==2 && g.units().back().veteran && g.cities().size()==1 && g.cities()[0].name=="Fixture","reserve or city name");
        check(g.reportedActiveForces().at(size_t(rules.unit("militia")))==-3,"signed military tally independent of the reserve roster");
        auto inspected=s;
        setWord(inspected,0x6860+2*71,2);
        setWord(inspected,10,0);setWord(inspected,0x6d8+2,37);
        setWord(inspected,0x648+2*(2*8+1),0x40);
        Game embassy(rules,limits);check(embassy.importDosSave(inspected,m,error),error);
        check(embassy.technologyOrigin("future_tech")==0,"first discoverer of repeatable Future Technology");
        const auto dossier=embassy.embassyReport(1);
        check(dossier && dossier->troops==37,"embassy lost the rival's last troop census");
        Game reloaded(rules,limits);check(reloaded.restore(embassy.snapshot(),error),error);
        check(reloaded.embassyReport(1)->troops==37,"reloaded embassy lost the troop census");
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
        const int rivalRecord=0x26c0+12*(128+4);
        for (const auto& [type,direction]:std::vector<std::pair<int,int>>{{0,1},{11,8},{11,0},{11,255}}) {
            auto moving=s;
            moving[rivalRecord+3]=uint8_t(type);moving[rivalRecord+8]=uint8_t(direction);
            Game travelling(rules,limits);check(travelling.importDosSave(moving,m,error),error);
            const auto unit=std::find_if(travelling.units().begin(),travelling.units().end(),[](const Unit& u){return u.owner==1 && u.rosterSlot==4;});
            check(unit!=travelling.units().end(),"missing rival movement record");
            check((type ? unit->landHeading : unit->settlementHeading)==(direction>=1 && direction<=8 ? direction-1 : -1),"saved DOS movement direction");
            Game restored(rules,limits);check(restored.restore(travelling.snapshot(),error) && encoded(restored)==encoded(travelling),"restored rival movement direction");
        }
        check(later.importDosSave(newer,m,error),error);check(later.fameId()==g.fameId(),"campaign identity changed between DOS checkpoints");
        setWord(newer,0,200);setWord(newer,8,1);setWord(newer,0x93ba,240);
        check(later.importDosSave(newer,m,error),error);
        check(later.turn()==200 && later.peaceTurns()==241,"DOS resumes the human AD phase on the saved date");
        {
            auto lastYear=s;setWord(lastYear,0,609);setWord(lastYear,8,rules.retirement.finalYear(2)-1);
            Game boundary(rules,limits);check(boundary.importDosSave(lastYear,m,error),error);
            check(boundary.peaceTurns()==1 && boundary.apply({Order::EndTurn},error),error);
            check(boundary.awaitingYearLimitChoice() && boundary.peaceTurns()==1,"retirement before the next human peace tick");
            Game finish(rules,limits);check(finish.restore(boundary.snapshot(),error),error);
            check(finish.apply({Order::YearLimitChoice,0,0,0,"finish"},error),error);
            check(finish.outcome()==GameOutcome::YearLimit && finish.peaceTurns()==1,"final peace score");
            Game resume(rules,limits);check(resume.restore(boundary.snapshot(),error),error);
            check(resume.apply({Order::YearLimitChoice,0,0,0,"continue"},error),error);
            check(resume.turn()==610 && resume.peaceTurns()==2 && !resume.awaitingYearLimitChoice(),"resume the same human turn once");
            setWord(lastYear,0x9172,0x100);
            for (int year:{1893,rules.retirement.finalYear(2),rules.retirement.finalYear(2)+1}) {
                setWord(lastYear,8,year);
                check(resume.importDosSave(lastYear,m,error),error);
                check(resume.continuedAfterYearLimit() && !resume.awaitingYearLimitChoice() &&
                      !resume.finalScore(),"continued DOS game has no recoverable first score");
                roundTrip(resume,rules,limits);
            }
        }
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
