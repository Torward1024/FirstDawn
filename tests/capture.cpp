#include "DevelopmentWorld.h"
#include "game/Game.h"
#include "LegacyRules.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <stdexcept>

namespace {
using namespace firstdawn;
using J = scrp::JsonValue;
int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) throw std::runtime_error(std::string(#x) + " at line " + std::to_string(__LINE__)); } while(false)
J parsed(const std::string& text) { J result; CHECK(scrp::Json::parse(text,result)); return result; }
std::string encoded(const J& value) { std::string result; CHECK(scrp::Json::stringify(value,result)); return result; }
J& field(J& value,const char* key) {
    for (auto& item:value.object) if (item.first==key) return item.second;
    throw std::runtime_error(std::string("Missing fixture field: ")+key);
}
void put(J& value,const char* key,J item) {
    for (auto& pair:value.object) if (pair.first==key) { pair.second=std::move(item); return; }
    value.object.emplace_back(key,std::move(item));
}
void number(J& value,const char* key,int64_t n) {
    J item; item.type=J::Type::Number; item.number=double(n); put(value,key,std::move(item));
}
uint64_t count(const J& value,const char* key) {
    uint64_t n=0; CHECK(scrp::Json::readUInt64(value[key],n)); return n;
}
J unit(EntityId id,const std::string& type,int owner,int x,int y,int moves=3,EntityId home=0,EntityId transport=0) {
    return parsed("{\"id\":"+std::to_string(id)+",\"type\":\""+type+"\",\"owner\":"+std::to_string(owner)+
        ",\"x\":"+std::to_string(x)+",\"y\":"+std::to_string(y)+",\"moves\":"+std::to_string(moves)+
        ",\"activity\":\"active\",\"home\":"+std::to_string(home)+",\"transport\":"+std::to_string(transport)+",\"veteran\":0}");
}
J city(EntityId id=20,uint64_t size=3,int x=10,int y=10,int owner=1) {
    return parsed("{\"id\":"+std::to_string(id)+",\"name\":\"City "+std::to_string(id)+"\",\"owner\":"+std::to_string(owner)+
        ",\"x\":"+std::to_string(x)+",\"y\":"+std::to_string(y)+",\"population\":"+std::to_string(size)+
        ",\"walls\":false,\"food\":17,\"shields\":29,\"production\":\"settlers\",\"buildings\":[]}");
}
void treasury(J& save,uint64_t money,int owner=1) {
    put(save,"foreign_treasuries",parsed("[{\"owner\":"+std::to_string(owner)+",\"money\":\""+std::to_string(money)+"\"}]"));
}
uint64_t treasury(const Game& game,int owner=1) {
    const auto saved=game.snapshot();
    for (const auto& nation:saved["foreign_treasuries"].array) if (nation["owner"].asInt()==owner) return count(nation,"money");
    return 0;
}
struct Fixture {
    Rules rules;
    Limits limits;
    J base;
    Fixture(const Rules& original,const Limits& caps):rules(original),limits(caps) {
        Game game(rules,limits); game.newGame(1); base=game.snapshot();
        field(base,"units")=parsed("[]"); field(base,"cities")=parsed("[]");
        number(base,"next_id",100); number(base,"capital",0); number(base,"free_advances",0);
        field(field(base,"knowledge"),"known")=parsed("[]"); field(field(base,"knowledge"),"target").str.clear();
        for (auto& tile:field(base,"tiles").array) {
            tile.array[0].str="grassland"; tile.array[1].number=1;
            for (size_t i=2;i<tile.size();++i) tile.array[i].number=0;
        }
    }
    J capture(uint32_t seed=1,const std::string& type="militia",int moves=3) const {
        auto save=base; number(save,"random_state",seed);
        field(save,"units").array={unit(1,type,0,9,10,moves)};
        field(save,"cities").array={city()}; return save;
    }
    J& tile(J& save,int x=10,int y=10) const { return field(save,"tiles").array[size_t(y)*rules.width+x]; }
    Game load(const J& save) const {
        Game game(rules,limits); std::string error;
        if (!game.restore(save,error)) throw std::runtime_error("Capture fixture rejected: "+error);
        ++checks; return game;
    }
    void roundTrip(const Game& game) const {
        const auto restored=load(parsed(encoded(game.snapshot())));
        CHECK(encoded(restored.snapshot())==encoded(game.snapshot()));
    }
};
void capture(Game& game) { std::string message; CHECK(game.apply({Order::Move,1,1,0},message)); }
void reject(Game& game,const Command& command) {
    const auto before=encoded(game.snapshot()); std::string message;
    CHECK(!game.apply(command,message)); CHECK(!message.empty()); CHECK(encoded(game.snapshot())==before);
}
}

int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets")); Rules rules; Limits limits; std::string error;
        CHECK(rules.load(error));rules.diplomacy.enabled=false;field(field(rules.source,"diplomacy"),"enabled").boolean=false;useDevelopmentWorld(rules); CHECK(limits.load(error)); Fixture f(rules,limits);

        // Occupation costs ordinary movement, preserves food and the unit's
        // home, and consumes one building-loss draw even without buildings.
        auto save=f.capture(1,"chariot",6);
        field(save,"cities").array.push_back(city(30,2,9,9,0));
        number(field(save,"units").array[0],"home",30);
        auto game=f.load(save); capture(game);
        CHECK(game.unit(1)->x==10 && game.unit(1)->y==10 && game.unit(1)->moves==3 && game.unit(1)->home==30);
        CHECK(game.cityAt(10,10)->owner==0 && game.cityAt(10,10)->population==2);
        CHECK(game.cityAt(10,10)->food==17 && game.cityAt(10,10)->shields==0);
        CHECK(game.cityAt(10,10)->production=="settlers" && !game.conquestChoice());
        CHECK(count(game.snapshot(),"random_state")==3357800067u); f.roundTrip(game);

        // A second capture before the victim's next unit phase uses its saved census.
        auto census=f.capture(1,"chariot",3);
        field(census,"foreign_treasuries")=parsed(R"([{"owner":1,"money":1000}])");
        put(census,"population_census",parsed("[[1,19]]"));
        auto cached=f.load(census);const auto initialTreasury=cached.money();capture(cached);
        CHECK(cached.money()==initialTreasury+150);f.roundTrip(cached);

        // The two fixed Microsoft RNG seeds select opposite shared parity
        // masks. Wonders survive independently of the ordinary building bits.
        const std::set<std::string> odd={"barracks","library","city_walls","bank","university","colosseum","manufacturing_plant","pyramids"};
        const std::set<std::string> even={"granary","marketplace","aqueduct","mass_transit","factory","pyramids"};
        for (int parity=0;parity<2;++parity) {
            save=f.capture(parity ? 100000 : 1,"chariot",6);
            auto& town=field(save,"cities").array[0]; field(town,"walls")=parsed("true");
            auto buildings=parsed("[]");
            for (const auto& building:rules.buildings)
                if (building.category=="building" || building.id=="pyramids") buildings.array.push_back(parsed("\""+building.id+"\""));
            field(town,"buildings")=std::move(buildings);
            f.tile(save,9,10).array[2].number=f.tile(save,9,10).array[6].number=1;
            for (const size_t flag:{2u,3u,5u,6u,7u}) f.tile(save).array[flag].number=1;
            game=f.load(save); CHECK(game.hasWonder("pyramids",1)); capture(game);
            CHECK(game.cityAt(10,10)->buildings==(parity ? even : odd));
            CHECK(game.cityAt(10,10)->walls==!parity && game.cityAt(10,10)->population==2);
            CHECK(game.unit(1)->moves==6 && game.hasWonder("pyramids") && !game.hasWonder("pyramids",1));
            CHECK(game.tile(10,10)->road && game.tile(10,10)->irrigation && game.tile(10,10)->railroad &&
                game.tile(10,10)->fortress && game.tile(10,10)->pollution);
            CHECK(count(game.snapshot(),"random_state")==uint64_t(parity ? 4223961827u : 2745024u)); f.roundTrip(game);
        }

        // Size-one occupation razes even a walled city, preserves wonder
        // history, and still transfers gold and offers one technology.
        save=f.capture(); field(save,"cities").array[0]=city(20,1);
        auto& razed=field(save,"cities").array[0]; field(razed,"walls")=parsed("true");
        field(razed,"buildings")=parsed("[\"city_walls\",\"pyramids\"]");
        for (const size_t flag:{2u,3u,5u,6u,7u}) f.tile(save).array[flag].number=1;
        treasury(save,8); field(save,"foreign_knowledge")=parsed("[{\"owner\":1,\"known\":[\"writing\"]}]");
        game=f.load(save); capture(game);
        CHECK(!game.cityAt(10,10) && game.unit(1)->x==10 && game.money()==4 && treasury(game)==4);
        CHECK(!game.tile(10,10)->road && !game.tile(10,10)->irrigation && !game.tile(10,10)->railroad &&
            !game.tile(10,10)->fortress && !game.tile(10,10)->pollution && !game.hasWonder("pyramids"));
        const auto ruined=game.snapshot();
        CHECK(std::any_of(ruined["built_wonders"].array.begin(),ruined["built_wonders"].array.end(),
            [](const J& value){return value.asString()=="pyramids";}));
        CHECK(game.conquestChoice() && game.canTakeTechnology("writing")); f.roundTrip(game);

        // Remote home units are deleted, with normal ship cargo consequences.
        // Another home's docked passenger survives and loses its transport.
        save=f.capture(); field(save,"cities").array.push_back(city(21,2,20,20));
        f.tile(save,20,10).array[0].str="ocean";
        auto& units=field(save,"units").array;
        units.push_back(unit(2,"transport",1,20,10,3,20));
        units.push_back(unit(3,"settlers",1,20,10,3,21,2));
        units.push_back(unit(4,"militia",1,30,10,3,20));
        units.push_back(unit(5,"militia",1,30,20,3,21));
        units.push_back(unit(6,"transport",1,20,20,3,20));
        units.push_back(unit(7,"settlers",1,20,20,3,21,6));
        game=f.load(save); capture(game);
        CHECK(!game.unit(2) && !game.unit(3) && !game.unit(4) && !game.unit(6));
        CHECK(game.unit(5) && game.unit(5)->home==21 && game.unit(7) && !game.unit(7)->transport && game.unit(7)->home==21);
        CHECK(game.units().size()==3); f.roundTrip(game);

        // Gold uses pre-loss size and the former owner's total population +1,
        // excluding human/third-party cities. The threshold changes rounding.
        for (const auto& example:std::vector<std::pair<uint64_t,uint64_t>>{{101,43},{10665,4570},{10666,4569}}) {
            save=f.capture(); field(save,"cities").array.push_back(city(21,3,20,20));
            field(save,"cities").array.push_back(city(30,20,30,20,0));
            field(save,"cities").array.push_back(city(31,20,40,20,2));
            treasury(save,example.first); game=f.load(save); capture(game);
            CHECK(game.money()==example.second && treasury(game)==example.first-example.second); f.roundTrip(game);
        }
        save=f.capture(); field(save,"cities").array.push_back(city(21,2,20,20));
        treasury(save,101); game=f.load(save); capture(game); CHECK(game.money()==50 && treasury(game)==51);
        Fixture capped(rules,limits); capped.limits.money=10;
        save=capped.capture(); treasury(save,4); put(save,"money",scrp::Json::uint64Value(9));
        game=capped.load(save); reject(game,{Order::Move,1,1,0});
        save=f.capture(); treasury(save,4); put(save,"money",scrp::Json::uint64Value(UINT64_MAX));
        game=f.load(save); reject(game,{Order::Move,1,1,0});

        // Settlers can occupy; the combat amphibious restriction does not
        // prevent an empty-city landing from a friendly transport.
        save=f.capture(1,"settlers"); game=f.load(save); capture(game); CHECK(game.cityAt(10,10)->owner==0);
        save=f.capture(); f.tile(save,9,10).array[0].str="ocean";
        field(save,"units").array.push_back(unit(2,"transport",0,9,10));
        number(field(save,"units").array[0],"transport",2);
        game=f.load(save); capture(game); CHECK(game.unit(1)->x==10 && !game.unit(1)->transport && game.unit(2)->x==9);
        for (const std::string type:{"trireme","fighter","bomber","diplomat","caravan"}) {
            save=f.capture(1,type);
            if (type=="trireme") f.tile(save,9,10).array[0].str="ocean";
            game=f.load(save); reject(game,{Order::Move,1,1,0});
        }
        game=f.load(f.capture(1,"nuclear")); capture(game);
        CHECK(!game.unit(1) && game.cityAt(10,10)->owner==1 && game.cityAt(10,10)->population==2);
        f.roundTrip(game);
        save=f.capture(); number(field(save,"units").array[0],"moves",0);
        game=f.load(save); reject(game,{Order::Move,1,1,0});
        save=f.capture(); number(field(save,"cities").array[0],"owner",0);
        game=f.load(save); capture(game);
        CHECK(game.cityAt(10,10)->population==3 && game.cityAt(10,10)->shields==29 && count(game.snapshot(),"random_state")==1);

        // Captured production is inherited even when its technology is absent.
        save=f.capture(); field(field(save,"cities").array[0],"production").str="armor";
        game=f.load(save); capture(game);
        CHECK(game.cityAt(10,10)->production=="armor" && !game.canProduce(20,"armor"));
        CHECK(game.snapshot()["cities"].array[0]["inherited_production"].asBool()); f.roundTrip(game);

        // Theft offers any unknown enemy technology, without prerequisites.
        // The pending modal state survives saves and blocks other orders.
        save=f.capture(1,"chariot",6); field(save,"cities").array.push_back(city(21,3,11,10));
        field(save,"foreign_knowledge")=parsed("[{\"owner\":1,\"known\":[\"writing\",\"masonry\",\"future_tech\"]}]");
        put(save,"research",scrp::Json::uint64Value(17)); game=f.load(save);
        CHECK(!game.canResearch("writing") && !game.canTakeTechnology("writing")); capture(game);
        CHECK(game.conquestChoice() && game.canTakeTechnology("writing") && game.canTakeTechnology("masonry"));
        CHECK(!game.canTakeTechnology("pottery") && !game.canTakeTechnology("future_tech") && !game.canTakeTechnology("unknown"));
        const auto offered=game.researchChoices();CHECK(offered.size()==2);
        CHECK(f.rules.technologies[offered[0]].id=="writing" && f.rules.technologies[offered[1]].id=="masonry");
        for (const auto index:offered) CHECK(game.canTakeTechnology(f.rules.technologies[index].id));
        CHECK(game.snapshot()["conquest_owner"].asInt()==1 && game.research()==17); f.roundTrip(game);
        for (const Command& command:std::vector<Command>{{Order::Move,1,1,0},{Order::EndTurn},{Order::Skip,1},
                {Order::Production,0,0,0,"militia",20},{Order::Research,0,0,0,"pottery"}}) reject(game,command);
        game=f.load(parsed(encoded(game.snapshot())));
        CHECK(game.apply({Order::Research,0,0,0,"writing"},error));
        CHECK(game.knows("writing") && !game.knows("alphabet") && !game.knows("masonry") && !game.conquestChoice());
        CHECK(game.research()==17 && game.snapshot()["conquest_owner"].asInt()==-1); f.roundTrip(game);
        capture(game); CHECK(game.conquestChoice() && !game.canTakeTechnology("writing") && game.canTakeTechnology("masonry"));
        CHECK(game.apply({Order::Research,0,0,0,"masonry"},error));
        CHECK(game.knows("masonry") && !game.conquestChoice()); f.roundTrip(game);

        // Discovery side effects repair other cities' obsolete production too.
        save=f.capture();field(save,"cities").array.push_back(city(30,2,20,20,0));
        field(field(save,"cities").array.back(),"production").str="militia";
        field(save,"foreign_knowledge")=parsed("[{\"owner\":1,\"known\":[\"gunpowder\"]}]");
        game=f.load(save);capture(game);CHECK(game.apply({Order::Research,0,0,0,"gunpowder"},error));
        CHECK(game.knows("gunpowder") && game.canProduce(30,game.cityAt(20,20)->production));
        f.roundTrip(game);

        // Ships homed elsewhere survive losing a naval wonder. Their remaining
        // allowance is capped, and the acquired bonus does not refill our ships.
        for (const uint64_t size:{1u,3u}) {
            save=f.capture();field(save,"cities").array[0]=city(20,size);
            field(field(save,"cities").array[0],"buildings")=parsed("[\"lighthouse\"]");
            field(save,"cities").array.push_back(city(21,2,20,20));
            f.tile(save,20,10).array[0].str="ocean";
            f.tile(save,21,10).array[0].str="ocean";
            field(save,"units").array.push_back(unit(2,"trireme",1,20,10,12,21));
            field(save,"units").array.push_back(unit(3,"trireme",0,21,10,9));
            game=f.load(save);capture(game);
            CHECK(game.unit(2)->moves==9 && game.unit(3)->moves==9);
            CHECK(game.unitMovement(*game.unit(3))==(size==1 ? 9 : 12));
            f.roundTrip(game);
        }

        // Save compatibility is exact apart from the newly introduced rules.
        save=f.base;
        auto& oldRules=field(save,"rules");legacyEngineering(oldRules);
        oldRules.object.erase(std::remove_if(oldRules.object.begin(),oldRules.object.end(),[](const auto& p){return p.first=="capture";}),oldRules.object.end());
        game=f.load(save); f.roundTrip(game);
        field(field(save,"rules"),"id").str="different_rules";
        const auto unchanged=encoded(game.snapshot());
        CHECK(!game.restore(save,error));CHECK(encoded(game.snapshot())==unchanged);
        for (int malformed=0;malformed<6;++malformed) {
            save=f.base;
            if (malformed==0) put(save,"foreign_treasuries",parsed("[{\"owner\":0,\"money\":1}]"));
            if (malformed==1) put(save,"foreign_treasuries",parsed("[{\"owner\":1,\"money\":1},{\"owner\":1,\"money\":2}]"));
            if (malformed==2) put(save,"foreign_treasuries",parsed("[{\"owner\":1,\"money\":-1}]"));
            if (malformed==3) number(save,"conquest_owner",0);
            if (malformed==4) number(save,"conquest_owner",1); // No eligible advances.
            if (malformed==5) put(save,"foreign_treasuries",parsed("{}"));
            CHECK(!game.restore(save,error));CHECK(encoded(game.snapshot())==unchanged);
        }
        for (int malformed=0;malformed<4;++malformed) {
            auto source=rules.source;auto& captureRules=field(source,"capture");
            if (malformed==0) field(captureRules,"building_survival_groups")=parsed("[]");
            if (malformed==1) field(captureRules,"building_survival_groups")=parsed("[[\"pyramids\"]]");
            if (malformed==2) field(captureRules,"building_survival_groups")=parsed("[[\"library\",\"library\"]]");
            if (malformed==3) number(captureRules,"gold_multiply_threshold",0);
            Rules invalid;CHECK(!invalid.parse(source,error));
        }
        // Scenario setup exposes foreign state; scripts remain transactional.
        std::ifstream file("tests/scenarios/capture_replay.json",std::ios::binary);CHECK(bool(file));
        const auto script=parsed(std::string(std::istreambuf_iterator<char>(file),{}));
        game=Game(rules,limits);game.newGame(1);CHECK(game.scenario(script,error));
        CHECK(game.money()==84 && game.knows("writing") && game.knows("masonry"));
        CHECK(game.cityAt(17,25)->owner==0 && game.cityAt(18,25)->owner==0 && !game.unit(2));
        f.roundTrip(game);

        std::cout << "FirstDawn capture: " << checks << " checks passed\n";
        scrp::Vfs::unmountAll(); return 0;
    } catch (const std::exception& e) {
        scrp::Vfs::unmountAll(); std::cerr << "Capture test failure: " << e.what() << '\n'; return 1;
    }
}
