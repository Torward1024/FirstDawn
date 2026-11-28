#include "game/Game.h"
#include "game/UnitOrders.h"
#include "game/WorldReplay.h"
#include "core/civ1/Speaker.h"
#include "scrp/Vfs.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace firstdawn;

namespace {
using J=scrp::JsonValue;
void check(bool ok,const std::string& why) {if (!ok) throw std::runtime_error(why);}
J parse(const std::string& text) {J j;check(scrp::Json::parse(text,j),"Invalid fixture");return j;}
J read(const char* path) {
    std::ifstream stream(path);
    check(stream.good(),path);return parse({std::istreambuf_iterator<char>(stream),{}});
}
J& field(J& j,const std::string& name) {
    for (auto& p:j.object) if (p.first==name) return p.second;
    j.object.emplace_back(name,J{});return j.object.back().second;
}
Game position(const Rules& rules,const Limits& limits,const J& scene) {
    Game game(rules,limits);game.newGame(1);std::string error;
    if (!game.scenario(scene,error)) throw std::runtime_error(error);
    return game;
}
void compareMovement(const Rules& rules,const Limits& limits,const J& facts) {
    auto scene=read("tests/scenarios/goto.json");auto& setup=field(scene,"setup");
    field(setup,"tiles")=parse(R"([{"x":25,"y":25,"terrain":"plains"}])");
    field(setup,"random_state")=scrp::Json::uint64Value(1);
    for (const auto& row:facts["movement"].array) {
        field(field(setup,"tiles").array[0],"terrain")=row.at(0);
        field(field(setup,"units").array[0],"moves")=row.at(1);
        field(setup,"random_state")=row.at(2);
        auto game=position(rules,limits,scene);std::string message;
        check(game.apply({Order::Move,1,1,1},message),message);
        uint64_t state=0,expected=0;
        check(scrp::Json::readUInt64(game.snapshot()["random_state"],state) && scrp::Json::readUInt64(row.at(5),expected),"Bad RNG state");
        check((game.unit(1)->x==25)==(row.at(3).asInt()!=0) && game.unit(1)->moves==row.at(4).asInt() && state==expected,
              "Terrain entry disagrees with DOS: "+row.at(0).str+" / "+std::to_string(row.at(1).asInt())+" / "+std::to_string(row.at(2).asInt()));
    }
}
void orders(const Rules& rules,const Limits& limits) {
    auto scene=read("tests/scenarios/goto.json");auto& setup=field(scene,"setup");
    field(setup,"units")=parse(R"([{"id":1,"type":"settlers","x":12,"y":32}])");
    std::string message;
    for (const int size:{1,9,10}) {
        field(field(setup,"cities").array[0],"population")=scrp::Json::uint64Value(size);
        auto game=position(rules,limits,scene);
        check(game.apply({Order::FoundCity,1},message)==(size<10),"Settler join limit");
        check(game.cityAt(12,32)->population==uint64_t(size+(size<10)) && bool(game.unit(1))==(size==10),"Join accounting");
    }
    for (const auto& type:rules.units) {
        field(field(setup,"units").array.front(),"type").str=type.id;
        auto game=position(rules,limits,scene);const auto& unit=*game.unit(1);
        const auto menu=unitOrders(game,unit);
        auto has=[&](Order order){return std::any_of(menu.begin(),menu.end(),[&](const auto& entry){return entry.order==order;});};
        check(menu.front().order==Order::Skip && menu.back().order==Order::Disband && has(Order::Wait) &&
              has(Order::GoTo) && has(Order::Sentry) && has(Order::HomeCity),"Order menu: "+type.id);
        check(has(Order::FoundCity)==type.foundCity && has(Order::Fortify)==(type.domain==Domain::Land && !type.workPerTurn) &&
              has(Order::Fortress)==bool(type.workPerTurn),"Domain-specific orders: "+type.id);
        const int before=unit.moves;check(game.apply({Order::Wait,1},message) && game.unit(1)->moves==before,"Wait spent movement");
    }
}
void agreements(const Rules& rules,const Limits& limits) {
    auto scene=parse(R"({"setup":{"default_terrain":"plains","explored":true,"government":"despotism","peace_treaties":[[0,2]],
        "cities":[{"id":20,"name":"Near","x":12,"y":9,"owner":2,"population":2,"production":"militia"}],
        "tiles":[{"x":12,"y":10,"road":true,"railroad":true,"irrigation":true}],
        "units":[{"id":1,"type":"militia","x":12,"y":10}]},"commands":[]})");
    std::string message;
    for (const auto* gov:{"despotism","republic","democracy"}) {
        field(field(scene,"setup"),"government").str=gov;auto game=position(rules,limits,scene);
        check(!game.apply({Order::Pillage,1},message) && message=="notice.pillage_treaty" && game.atPeace(0,2),"Treaty cancellation");
        const bool veto=std::string(gov)!="despotism";
        check(game.apply({Order::Pillage,1,0,0,"war"},message)!=veto,"Senate veto");
        const auto* tile=game.tile(12,10);
        check(tile->road && tile->railroad && tile->irrigation==veto && game.atPeace(0,2)==veto && (game.unit(1)->moves>0)==veto,
              "Pillage consequences before and after consent");
    }
}
void battleFrames(const J& facts) {
    for (const bool won:{false,true}) {
        int tick=0;
        for (const auto& row:facts[won ? "battle_win" : "battle_loss"].array) {
            const int hold=row.at(3).asInt();
            for (int end=tick+hold;tick<end;++tick) {
                const int offset=WorldReplay::battleOffset(tick,won),frame=WorldReplay::explosionFrame(tick);
                check(row.at(0).asInt()==(frame<0 ? 67 : 32+frame) && row.at(1).asInt()==113+offset && row.at(2).asInt()==81-offset,
                      "Combat sprite, offset or delay differs from DOS");
            }
        }
        check(tick==54,"Incomplete native battle");
    }
}
void fallout(const Rules& rules,const Limits& limits,const J& facts) {
    auto scene=parse(R"({"setup":{"default_terrain":"plains","explored":true,"random_state":1,
        "tiles":[{"x":0,"y":19,"terrain":"ocean"}],
        "cities":[{"id":20,"owner":2,"name":"Target","x":0,"y":20,"population":7,"production":"militia"},
                  {"id":21,"name":"Protected","x":79,"y":20,"population":6,"production":"militia","buildings":["sdi_defense"]}],
        "units":[{"id":1,"type":"nuclear","x":1,"y":20},{"id":2,"type":"militia","x":79,"y":20},
                 {"id":3,"type":"militia","owner":2,"x":0,"y":21}]},"commands":[]})");
    for (const auto& row:facts["fallout"].array) {
        field(field(scene,"setup"),"random_state")=row.at(0);
        auto game=position(rules,limits,scene);std::string message;
        check(game.apply({Order::Move,1,-1,0},message) && message=="world.nuclear_strike","Missile failed to detonate");
        check(!game.unit(1) && game.unit(2) && !game.unit(3),"Blast casualties");
        check(game.cityAt(0,20)->population==uint64_t(row.at(1).asInt()) &&
              game.cityAt(79,20)->population==uint64_t(row.at(2).asInt()),"SDI and population");
        std::set<std::pair<int,int>> contamination;
        for (const auto& xy:row.at(3).array) contamination.emplace(xy.at(0).asInt(),xy.at(1).asInt());
        for (int y=19;y<=21;++y) for (int x:{79,0,1})
            check(game.tile(x,y)->pollution==bool(contamination.count({x,y})),"Fallout differs across map seam");
        uint64_t actual=0,expected=0;
        check(scrp::Json::readUInt64(game.snapshot()["random_state"],actual) && scrp::Json::readUInt64(row.at(4),expected) &&
              actual==expected,"Fallout consumed different rolls");
        WorldReplay replay;replay.begin(game,100,10,54,true);
        check(replay.current() && replay.current()->kind==WorldActionKind::Nuclear,"Nuclear replay");
        check(replay.blastFrame(100)==0 && replay.blastFrame(235)==27 && replay.blastFrame(240)==21 &&
              replay.blastFrame(274)==27 && replay.cityAt(0,20)->population==7 && replay.advance(275),"Blast timing");
    }
}
// Two hand-written notes use each IBM sequence format. A rest follows the tone.
void syntheticSpeaker(bool compact) {
    constexpr size_t header=64, code=128, data=384;
    std::vector<uint8_t> file(data+20);
    auto word=[&](size_t offset,unsigned value) {file.at(offset)=uint8_t(value);file.at(offset+1)=uint8_t(value>>8);};
    word(0,0x5a4d);word(8,header/16);
    word(header+40,(code-header)/16);word(header+42,(data-header)/16);
    word(header+46,100);word(header+48,5);
    file[code+21]=0x2e;file[code+22]=0xff;file[code+23]=0x97;
    word(code+24,0x20);word(code+0x20+2*38,0x80);
    word(code+0x80,0x1e8d);file[code+0x84]=0xe9;
    word(code+0x85,(compact ? 0x4bb : 0x423)-0x87);
    if (compact) {
        word(data,0x301);word(data+2,400);word(data+4,0x201);
    } else {
        word(data,1);word(data+2,3);word(data+4,1);word(data+6,400);
        word(data+10,1);word(data+12,2);
    }
    std::vector<uint16_t> expected={400,401,400,401,401,400,400,400,400,401};
    expected.resize(21,0);
    check(civ1::speakerPeriods(file,38)==expected,"Synthetic IBM tone and rest");
    if (compact) {
        word(code+0x20+2*36,0xb0);
        std::vector<uint8_t> selector={0x8b,0x1e,0x55,0x00,0x83,0xe3,0x06,0x2e,0x8b,0x9f,0xd0,0x00,0xe9};
        std::copy(selector.begin(),selector.end(),file.begin()+code+0xb0);
        word(code+0xbd,0x4bb-0xbf);
        word(code+0xd2,12);
        check(civ1::speakerPeriods(file,36,0)==expected && civ1::speakerPeriods(file,36,1).empty(),
              "Disaster cue selects the requested timer variant");
    }
}
void sound(const J& facts,const char* driver) {
    syntheticSpeaker(false);syntheticSpeaker(true);
    bool rejected=false;
    try {civ1::speakerPeriods({},38);} catch (const std::exception&) {rejected=true;}
    check(rejected,"Truncated speaker driver accepted");
    if (!driver) return;
    std::ifstream f(driver,std::ios::binary);check(f.good(),driver);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto checkStream=[&](const auto& row) {
        const auto periods=civ1::speakerPeriods(bytes,row.at(0).asInt(),row.size()>3 ? row.at(3).asInt() : -1);
        uint64_t hash=14695981039346656037ull;
        for (auto value:periods) for (unsigned shift:{0u,8u}) hash=(hash^((value>>shift)&255))*1099511628211ull;
        std::ostringstream hex;hex<<std::hex<<std::setw(16)<<std::setfill('0')<<hash;
        check(periods.size()==size_t(row.at(1).asInt()) && hex.str()==row.at(2).str,"Speaker differs from DOS");
    };
    for (const auto& row:facts["ibm_speaker"].array) checkStream(row);
    const auto diplomacy=read("tests/fixtures/diplomatic_campaign.json");
    for (const auto& row:diplomacy["music"].array) checkStream(row);
    const auto world=read("tests/fixtures/global_events.json");
    for (const auto& row:world["audio"].array) checkStream(row);
}
}
int main(int argc,char** argv) {try {
    Rules rules;Limits limits;std::string error;
    check(scrp::Vfs::mountDir("assets") && rules.load(error) && limits.load(error),error);
    const auto facts=read("tests/fixtures/unit_orders_combat.json");
    compareMovement(rules,limits,facts);orders(rules,limits);agreements(rules,limits);battleFrames(facts);fallout(rules,limits,facts);sound(facts,argc>1 ? argv[1] : nullptr);
    std::cout<<"Unit orders, movement and combat fixtures passed\n";
    return 0;
} catch (const std::exception& failure) {std::cerr<<failure.what()<<'\n';return 1;}}
