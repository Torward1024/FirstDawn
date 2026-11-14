#include "game/HallOfFame.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <fstream>
#include <future>
#include <iostream>
#include <stdexcept>

using namespace firstdawn;
namespace fs=std::filesystem;
using J=scrp::JsonValue;
namespace {
#define CHECK(condition) do {if (!(condition)) throw std::runtime_error(std::string(#condition)+" at "+std::to_string(__LINE__));} while(false)
J read(const char* name) {
    std::ifstream f(name);J j;CHECK(f && scrp::Json::parse(std::string(std::istreambuf_iterator<char>(f),{}),j));return j;
}
FameEntry entry(uint64_t points,int difficulty=0,int year=1000) {
    FameEntry e;e.leader="Test";e.people="Romans";e.score=points;e.rating=points/50;
    e.difficulty=difficulty;e.year=year;return e;
}
void nativeCases(const FameRules& rules) {
    const auto fixture=read("tests/fixtures/hall_of_fame.json");
    for (const auto& row:fixture["insertions"].array) {
        FameTable table;const auto& initial=row.at(0);
        for (size_t i=0;i<initial.size();++i) table[i]=entry(initial.at(i).at(0).asInt(),initial.at(i).at(1).asInt(),1700+int(i));
        const auto incoming=entry(row.at(1).at(0).asInt(),row.at(1).at(1).asInt());
        CHECK(insertFame(table,incoming,rules)==size_t(row.at(3).at(0).asInt()));
        if (row.at(2).asInt()) {table={};CHECK(insertFame(table,incoming,rules)==size_t(row.at(3).at(1).asInt()));}
        for (size_t i=0;i<table.size();++i) {
            const auto& want=row.at(4).at(i);
            CHECK(table[i].has_value()!=want.isNull());
            if (table[i]) CHECK(table[i]->score==uint64_t(want.at(0).asInt()) && table[i]->difficulty==want.at(1).asInt() && table[i]->year==want.at(2).asInt());
        }
    }
    for (const auto& row:fixture["visible_rows"].array) {
        const int slot=row.at(0).asInt();
        const auto visible=visibleFameRows(slot>=0 ? std::optional<size_t>(slot) : std::nullopt);
        for (size_t i=0;i<visible.size();++i) CHECK(visible[i]==size_t(row.at(1).at(i).asInt()));
    }
    for (const auto& row:fixture["historical"].array) {
        const auto score=uint64_t(row.at(0).asInt());
        CHECK(rules.historicalRank(score,civilizationRating(score,row.at(1).asInt(),CivilizationScoreRules{}),row.at(2).asInt())==row.at(3).asInt());
    }
    FameTable wide;CHECK(insertFame(wide,entry(UINT64_MAX,2),rules)==0);
    CHECK(insertFame(wide,entry(UINT64_MAX-1,2),rules)==1 && insertFame(wide,entry(UINT64_MAX-1,4),rules)==0);
    CHECK(insertFame(wide,entry(UINT64_MAX,0),rules)==3);
}
std::vector<uint8_t> dosFixture() {
    std::vector<uint8_t> b(276);
    for (size_t i=0;i<6;++i) b[46*i]=b[46*i+1]=255;
    b[0]=75;b[1]=0;b[2]=2;b[6]=0x60;b[7]=0xf9;b[12]=3;
    b[14]='R';b[15]=0x82;b[16]='x';b[30]='S';return b;
}
void resources(const fs::path& dir) {
    auto b=dosFixture();const auto table=readDosFame(b);
    CHECK(table[0] && table[0]->leader==u8"R\u00e9x" && table[0]->year==-1696 && table[0]->people=="S" && table[0]->rating==4 && table[0]->population==30000 && !table[5]);
    auto bad=b;bad[2]=5;bool failed=false;
    try {readDosFame(bad);} catch(const std::exception&) {failed=true;}CHECK(failed);
    failed=false;b.pop_back();try {readDosFame(b);} catch(const std::exception&) {failed=true;}CHECK(failed);
    b=dosFixture();fs::create_directories(dir);
    std::ofstream f(dir/"FAME.DTA",std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));
}
}
int main() {try {
    CHECK(scrp::Vfs::mountDir("assets"));
    const auto cfg=read("assets/data/game.json");FameRules rules(cfg["hall_of_fame"]);nativeCases(rules);
    const fs::path base=fs::path("build")/("fame-test-"+newFameId()), originals=base/"source";
    resources(originals);CHECK(scrp::Vfs::mountDir(originals.u8string()));
    scrp::SaveStore store((base/"saves").u8string());HallOfFame hall(store,rules);hall.load();
    CHECK(hall.entries()[0] && hall.entries()[0]->score==75 && !fs::exists(store.dir()));
    const auto id=newFameId();const auto current=entry(147);
    CHECK(hall.record(id,current)==1 && !hall.record(id,current));
    // Once a campaign commits, the locally captured original rows survive removal of the DOS mount.
    scrp::Vfs::unmountAll();CHECK(scrp::Vfs::mountDir("assets"));
    HallOfFame reopened(store,rules);reopened.load();
    CHECK(reopened.contains(id) && reopened.entries()[0]->score==75 && reopened.entries()[1]->score==147);
    const auto journal=fs::path(store.dir())/"hall-of-fame";
    fs::create_directories(journal/"pending-interrupted");std::ofstream(journal/"pending-interrupted"/"result.json")<<"{";
    CHECK(reopened.record(id,current,true)==0 && !reopened.entries()[1]);
    const auto both=newFameId();
    auto write=[&](std::string campaign,uint64_t n){HallOfFame instance(store,rules);return instance.record(campaign,entry(n)).has_value();};
    auto first=std::async(std::launch::async,write,both,300), second=std::async(std::launch::async,write,both,300);
    CHECK(first.get()!=second.get());
    const auto unique1=newFameId(),unique2=newFameId();
    first=std::async(std::launch::async,write,unique1,400);second=std::async(std::launch::async,write,unique2,500);
    CHECK(first.get() && second.get());reopened.load();
    CHECK(reopened.entries()[0]->score==500 && reopened.entries()[1]->score==400 && reopened.entries()[2]->score==300);
    for (int i=0;i<8;++i) CHECK(reopened.record(newFameId(),entry(600+i))==0);
    CHECK(!reopened.record(id,current)); // Even after eviction and a fresh process.
    fs::create_directories(journal/"00000000000000000025");std::ofstream(journal/"00000000000000000025"/"result.json")<<"{";
    const auto prior=reopened.entries()[0]->score;bool failed=false;
    try {reopened.record(newFameId(),entry(999));} catch(const std::exception&) {failed=true;}
    CHECK(failed && reopened.entries()[0]->score==prior);
    Rules gameRules;Limits limits;std::string error;CHECK(gameRules.load(error) && limits.load(error));
    Game game(gameRules,limits);game.newGame(1);const auto initialId=game.fameId();
    CHECK(game.scenario(read("tests/scenarios/civilization_score.json"),error));
    auto earned=campaignFame(game);CHECK(game.fameId()==initialId && earned && earned->score==147 && earned->population==210000 && earned->year==2100 && earned->rating==2);
    CHECK(game.save(store,"game.json",error));Game loaded(gameRules,limits);CHECK(loaded.load(store,"game.json",error) && loaded.fameId()==initialId);
    CHECK(loaded.apply({Order::YearLimitChoice,0,0,0,"continue"},error) && !campaignFame(loaded));
    loaded.newGame(1);CHECK(loaded.fameId()!=initialId);CHECK(loaded.scenario(read("tests/scenarios/human_defeat.json"),error) && !campaignFame(loaded));
    auto legacy=game.snapshot();std::string data;CHECK(scrp::Json::stringify(legacy,data) && store.writeAtomic("legacy.json",data));
    CHECK(loaded.load(store,"legacy.json",error));const auto oldId=loaded.fameId();CHECK(loaded.load(store,"legacy.json",error) && loaded.fameId()==oldId);
    J invalid;invalid.type=J::Type::String;invalid.str="broken";legacy.object.emplace_back("fame_id",invalid);
    CHECK(!loaded.restore(legacy,error) && loaded.fameId()==oldId);
    J palace;CHECK(scrp::Json::parse(R"({"setup":{"palace_awards":4},"commands":[]})",palace));
    loaded.newGame(7);CHECK(loaded.scenario(palace,error) && loaded.apply({Order::Retire},error));
    const auto zero=campaignFame(loaded);CHECK(zero && zero->score==0 && loaded.palaceAwards()==4);
    CHECK(loaded.save(store,"palace.json",error) && loaded.load(store,"palace.json",error) && loaded.palaceAwards()==4);
    std::cout<<"Hall of Fame native comparisons, original records, persistence and concurrent campaigns passed\n";return 0;
} catch(const std::exception& e) {std::cerr<<"Hall of Fame test failure: "<<e.what()<<'\n';return 1;}}
