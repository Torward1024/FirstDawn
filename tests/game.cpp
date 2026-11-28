#include "DevelopmentWorld.h"
#include "game/Game.h"
#include "data/Visuals.h"
#include "game/MapView.h"
#include "game/TerrainView.h"
#include "game/UnitMotion.h"
#include "game/TurnFlow.h"
#include "scrp/Vfs.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <limits>
#include <fstream>
#include <stdexcept>
#include <algorithm>

namespace {
using namespace firstdawn;
using J = scrp::JsonValue;
int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) throw std::runtime_error(#x); } while (false)
J& field(J& node, const char* name) { for (auto& item : node.object) if (item.first == name) return item.second; throw std::runtime_error(name); }
std::string encoded(const J& value) { std::string text, error; CHECK(scrp::Json::stringify(value, text, &error)); return text; }
bool throwsStart(const Rules& rules, const Limits& limits) { try { Game g(rules, limits); g.newGame(1); return false; } catch (const std::exception&) { return true; } }
}
int main() {
    try {
        CHECK(scrp::Vfs::mountDir("assets"));
        Rules rules; Limits limits; std::string error;
        CHECK(rules.load(error));useDevelopmentWorld(rules); CHECK(limits.load(error));
        Visuals visuals; CHECK(visuals.load(rules,error));
        CHECK(visuals.dialogPattern.atlas=="civ1_coast" && visuals.dialogPattern.source.w==32 && visuals.dialogPattern.source.h==16);
        J dialogVisual;CHECK(scrp::Json::parseAsset("data/visuals.json",dialogVisual,&error));
        field(field(dialogVisual,"dialog_pattern"),"atlas").str="missing";
        Visuals rejected;CHECK(!rejected.parse(dialogVisual,rules,error));
        dialogVisual.object.erase(std::remove_if(dialogVisual.object.begin(),dialogVisual.object.end(),[](const auto& p){return p.first=="dialog_pattern";}),dialogVisual.object.end());
        CHECK(rejected.parse(dialogVisual,rules,error));CHECK(rejected.dialogPattern.atlas.empty());
        CHECK(visuals.cityPattern.source.x==208 && visuals.cityPattern.source.y==100);
        CHECK(visuals.buildingIcons.at("palace").source.x==161 && visuals.buildingIcons.at("barracks").source.y==60);
        CHECK(visuals.cityResources.at("food").source.w==7);
        CHECK(visuals.cityResources.at("science").source.x==129 && visuals.cityResources.at("luxury").source.x==145);
        CHECK(visuals.cityColors.at("background")==9 && visuals.cityColors.at("border")==1);
        J invalidCity=dialogVisual;field(field(field(invalidCity,"city_screen"),"colors"),"background").number=256;
        CHECK(!rejected.parse(invalidCity,rules,error));
        invalidCity=dialogVisual;field(field(invalidCity,"population"),"happy").array.clear();
        CHECK(!rejected.parse(invalidCity,rules,error));
        field(field(field(dialogVisual,"city_screen"),"buildings"),"palace").object[0].second.str="missing";
        CHECK(!rejected.parse(dialogVisual,rules,error));
        dialogVisual.object.erase(std::remove_if(dialogVisual.object.begin(),dialogVisual.object.end(),[](const auto& p){return p.first=="city_screen";}),dialogVisual.object.end());
        CHECK(rejected.parse(dialogVisual,rules,error));CHECK(rejected.cityPattern.atlas.empty());
        std::array<std::string,8> neighbors{};
        const auto land = visuals.tileLayers("grassland",neighbors);
        neighbors[0] = neighbors[2] = "river";
        const auto river = visuals.tileLayers("river",neighbors);
        CHECK(river.front().source.x == land.front().source.x && river.front().source.y == land.front().source.y);
        CHECK(river.size() == 2 && river.back().source.x == 80);
        neighbors = {}; const auto openWater = visuals.tileLayers("ocean",neighbors);
        neighbors[0] = "grassland"; const auto shore = visuals.tileLayers("ocean",neighbors);
        CHECK(openWater.size() == 1 && shore.size() == 3);
        CHECK(shore[1].destination.w == 8 && shore[2].destination.x == 8);
        neighbors = {}; neighbors[1] = neighbors[2] = neighbors[7] = "grassland";
        const auto oppositeCorner = visuals.tileLayers("ocean",neighbors);
        CHECK(oppositeCorner.size() == 3 && oppositeCorner[1].source.x == 224 && oppositeCorner[2].source.x == 32);
        neighbors = {}; neighbors[0] = "river";
        const auto mouth = visuals.tileLayers("ocean",neighbors);
        CHECK(mouth.size() == 4 && mouth.back().source.x == 128);
        J visualJson; CHECK(scrp::Json::parseAsset("data/visuals.json",visualJson,&error));
        J mapping; CHECK(scrp::Json::parse(R"({"1046":65})",mapping));
        field(field(visualJson,"fonts"),"body").object.emplace_back("codepoints",mapping);
        CHECK(visuals.parse(visualJson,rules,error)); CHECK(visuals.fonts.at("body").codepoints.at(1046) == 65);
        field(field(field(visualJson,"fonts"),"body"),"codepoints").object.front().first = "55296";
        CHECK(!visuals.parse(visualJson,rules,error)); CHECK(visuals.fonts.at("body").codepoints.at(1046) == 65);
        CHECK(scrp::Json::parseAsset("data/visuals.json",visualJson,&error));
        field(field(field(visualJson,"terrains"),"hills"),"atlas").str = "missing";
        CHECK(!visuals.parse(visualJson,rules,error)); CHECK(visuals.tileLayers("ocean",{}).size() == 1);
        CHECK(!limits.units && !limits.cities && !limits.mapWidth && !limits.population && !limits.money && !limits.turns);
        Game game(rules, limits), identical(rules, limits); game.newGame(77); identical.newGame(77);
        CHECK(encoded(game.snapshot()) == encoded(identical.snapshot()));
        CHECK(game.units().size() == 1 && game.unit(1)->moves == 3 && game.turn() == 0);
        CHECK(game.tile(rules.startX, rules.startY)->visible);
        CHECK(!game.tile(0, rules.height / 2)->explored);
        const auto initial = encoded(game.snapshot());
        CHECK(!game.apply({Order::Move, 1, std::numeric_limits<int>::min(), 0, {}}, error));
        CHECK(initial == encoded(game.snapshot()));
        CHECK(game.apply({Order::Move, 1, 1, 1, {}}, error));
        CHECK(game.unit(1)->x == rules.startX + 1 && game.unit(1)->y == rules.startY + 1 && game.unit(1)->moves == 0);
        CHECK(!game.apply({Order::FoundCity, 1, 0, 0, "Rome"}, error));
        CHECK(game.apply({Order::EndTurn, 0, 0, 0, {}}, error)); CHECK(game.unit(1)->moves == 3);
        CHECK(game.apply({Order::FoundCity, 1, 0, 0, "R\"o\\me"}, error));
        CHECK(game.units().empty() && game.cities().size() == 1 && game.cities()[0].population == 1);
        CHECK(game.cities()[0].name == "R\"o\\me");
        CHECK(game.apply({Order::EndTurn, 0, 0, 0, {}}, error)); CHECK(game.turn() == 2);
        auto snapshot = game.snapshot(); Game loaded(rules, limits);
        J parsed; CHECK(scrp::Json::parse(encoded(snapshot), parsed, &error)); CHECK(loaded.restore(parsed, error));
        CHECK(encoded(loaded.snapshot()) == encoded(snapshot));
        auto corrupt = snapshot; field(corrupt, "tiles").array.pop_back();
        CHECK(!loaded.restore(corrupt, error)); CHECK(encoded(loaded.snapshot()) == encoded(snapshot));
        field(snapshot, "turn") = scrp::Json::uint64Value(5000000000ULL);
        field(snapshot, "money") = scrp::Json::uint64Value(18000000000000000001ULL);
        field(field(snapshot, "cities").array[0], "population") = scrp::Json::uint64Value(900000000000000001ULL);
        CHECK(loaded.restore(snapshot, error)); CHECK(loaded.turn() == 5000000000ULL);
        CHECK(loaded.money() == 18000000000000000001ULL && loaded.cities()[0].population == 900000000000000001ULL);
        CHECK(scrp::Json::parse(encoded(loaded.snapshot()), parsed, &error)); CHECK(loaded.restore(parsed, error));
        CHECK(loaded.money() == 18000000000000000001ULL);
        const auto temp = std::filesystem::temp_directory_path() / ("firstdawn-game-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directories(temp);
        struct Cleanup { std::filesystem::path path; ~Cleanup() { scrp::Vfs::unmountAll(); std::error_code ec; std::filesystem::remove(path/"test.json", ec); std::filesystem::remove(path/"data/limits.json", ec); std::filesystem::remove(path/"data", ec); std::filesystem::remove(path, ec); } } cleanup{temp};
        scrp::SaveStore store(temp.u8string()); CHECK(loaded.save(store, "test.json", error));
        Game restored(rules, limits); CHECK(restored.load(store, "test.json", error)); CHECK(restored.money() == loaded.money());
        CHECK(!restored.save(store, "../bad.json", error));
        auto restrictedJson = limits.source; field(restrictedJson, "cities").type = J::Type::Number; field(restrictedJson, "cities").number = 0;
        Limits restricted; CHECK(restricted.parse(restrictedJson, error));
        Game noCities(rules, restricted); noCities.newGame(1); CHECK(!noCities.apply({Order::FoundCity, 1, 0, 0, "Rome"}, error));
        CHECK(noCities.units().size() == 1 && noCities.cities().empty());
        restricted = limits; restricted.units = 0; CHECK(throwsStart(rules, restricted));
        restricted = limits; restricted.mapWidth = rules.width - 1; CHECK(throwsStart(rules, restricted));
        restricted = limits; restricted.turns = 0; Game noTurns(rules, restricted); noTurns.newGame(1);
        CHECK(!noTurns.apply({Order::EndTurn, 0, 0, 0, {}}, error)); CHECK(noTurns.turn() == 0);
        restricted = limits; restricted.population = 127; Game smallPopulation(rules, restricted); CHECK(!smallPopulation.restore(snapshot, error));
        restricted = limits; restricted.money = 100; Game smallMoney(rules, restricted); CHECK(!smallMoney.restore(snapshot, error));
        auto badRules = rules.source; field(badRules, "units").array.push_back(field(badRules, "units").array.front());
        Rules invalid; CHECK(!invalid.parse(badRules, error));
        auto wideRules = rules.source; field(field(wideRules, "world"), "width").number = 300;
        Rules wide; CHECK(wide.parse(wideRules, error)); Game wideGame(wide, limits); wideGame.newGame(1);
        CHECK(wideGame.tiles().size() == 300 * 50);
        game.newGame(1); snapshot = game.snapshot();
        // Synthetic flat world isolates ocean blocking, wrapping and expensive terrain.
        for (auto& node : field(snapshot, "tiles").array) node.array[0].str = "grassland";
        field(field(snapshot, "units").array[0], "x").number = 0;
        CHECK(game.restore(snapshot, error)); CHECK(game.apply({Order::Move, 1, -1, 0, {}}, error));
        CHECK(game.unit(1)->x == rules.width - 1);
        game.newGame(1); snapshot = game.snapshot();
        field(snapshot, "tiles").array[size_t(rules.startY) * rules.width + rules.startX + 1].array[0].str = "ocean";
        CHECK(game.restore(snapshot, error)); const auto ocean = encoded(game.snapshot());
        CHECK(!game.apply({Order::Move, 1, 1, 0, {}}, error)); CHECK(ocean == encoded(game.snapshot()));
        field(snapshot, "tiles").array[size_t(rules.startY) * rules.width + rules.startX + 1].array[0].str = "mountains";
        CHECK(game.restore(snapshot, error)); CHECK(game.apply({Order::Move, 1, 1, 0, {}}, error)); CHECK(game.unit(1)->moves == 0);
        game.newGame(1); snapshot = game.snapshot();
        for (auto& node : field(snapshot, "tiles").array) node.array[0].str = "grassland";
        const auto unit = field(snapshot, "units").array.front(); field(snapshot, "units").array.clear();
        field(snapshot, "next_id") = scrp::Json::uint64Value(5001);
        for (uint64_t id = 1; id <= 5000; ++id) {
            auto u=unit;field(u,"id")=scrp::Json::uint64Value(id);
            field(u,"roster_slot")=scrp::Json::uint64Value(id-1);
            field(snapshot,"units").array.push_back(std::move(u));
        }
        CHECK(game.restore(snapshot, error)); CHECK(game.units().size() == 5000);
        restricted = limits; restricted.units = 4096; Game cappedUnits(rules, restricted); CHECK(!cappedUnits.restore(snapshot, error));
        game.newGame(1); CHECK(game.apply({Order::FoundCity, 1, 0, 0, "Rome"}, error)); snapshot = game.snapshot();
        for (auto& node : field(snapshot, "tiles").array) node.array[0].str = "grassland";
        const auto city = field(snapshot, "cities").array.front(); field(snapshot, "cities").array.clear();
        field(snapshot, "next_id") = scrp::Json::uint64Value(1001);
        for (int n = 0; n < 300; ++n) { auto c = city; field(c, "planning_slot") = scrp::Json::uint64Value(n); field(c, "id") = scrp::Json::uint64Value(n + 1); field(c, "x").number = n % rules.width; field(c, "y").number = 1 + n / rules.width; field(snapshot, "cities").array.push_back(std::move(c)); }
        CHECK(game.restore(snapshot, error)); CHECK(game.cities().size() == 300);
        restricted = limits; restricted.cities = 256; Game cappedCities(rules, restricted); CHECK(!cappedCities.restore(snapshot, error));
        // Garrison and walls are independent saved state, not inferred from population.
        game.newGame(1); const auto settler = game.snapshot()["units"].array.front();
        CHECK(game.apply({Order::FoundCity,1,0,0,"Rome"},error)); snapshot = game.snapshot();
        CHECK(!game.hasGarrison(game.cities().front()) && !game.cities().front().walls);
        field(snapshot,"units").array.push_back(settler);
        CHECK(game.restore(snapshot,error)); CHECK(!game.hasGarrison(game.cities().front()));
        field(field(snapshot,"units").array[0],"activity").str = "sentry";
        CHECK(game.restore(snapshot,error)); CHECK(game.hasGarrison(game.cities().front()) && !game.cities().front().walls);
        field(field(snapshot,"cities").array[0],"walls").boolean = true;
        CHECK(game.restore(snapshot,error)); CHECK(game.hasGarrison(game.cities().front()) && game.cities().front().walls);
        field(field(snapshot,"units").array[0],"activity").str = "fortified";
        CHECK(game.restore(snapshot,error)); CHECK(game.hasGarrison(game.cities().front()));
        field(snapshot,"units").array.clear(); CHECK(game.restore(snapshot,error));
        CHECK(!game.hasGarrison(game.cities().front()) && game.cities().front().walls);
        CHECK(game.save(store,"test.json",error)); CHECK(restored.load(store,"test.json",error)); CHECK(restored.cities().front().walls);
        auto giantSight = rules.source; field(field(giantSight,"units").array[0],"sight").number = std::numeric_limits<int>::max();
        Rules fullVision; CHECK(fullVision.parse(giantSight,error)); Game visible(fullVision,limits); visible.newGame(1);
        CHECK(visible.tile(0,0)->visible && visible.tile(rules.width-1,rules.height-1)->visible);
        game.newGame(1); const auto beforeName = encoded(game.snapshot());
        CHECK(!game.apply({Order::FoundCity,1,0,0,"\x80"},error)); CHECK(encoded(game.snapshot()) == beforeName);
        CHECK(game.apply({Order::FoundCity,1,0,0,u8"\u0420\u0438\u043c"},error));
        CHECK(game.save(store,"test.json",error)); CHECK(restored.load(store,"test.json",error));
        CHECK(restored.cities().front().name == u8"\u0420\u0438\u043c");
        // Renaming changes only the owned city's label, including without any units.
        {
            Game renamed=game;const auto id=renamed.cities().front().id;
            const auto before=renamed.snapshot();auto after=before;
            const std::string longName(200,'A');
            CHECK(renamed.apply({Order::RenameCity,0,0,0,longName+"  ",id},error));
            field(field(after,"cities").array.front(),"name").str=longName;
            CHECK(encoded(renamed.snapshot())==encoded(after));
            CHECK(renamed.apply({Order::RenameCity,0,0,0,longName,id},error));
            CHECK(encoded(renamed.snapshot())==encoded(after));
            for (const std::string invalid:{"", "   ", "A\nB", "A\x7f", "\x80", "\xc0\xaf", "\xe2\x82", "\xed\xa0\x80"}) {
                CHECK(!renamed.apply({Order::RenameCity,0,0,0,invalid,id},error));
                CHECK(encoded(renamed.snapshot())==encoded(after));
            }
            CHECK(!renamed.apply({Order::RenameCity,0,0,0,"Other",0},error));
            CHECK(encoded(renamed.snapshot())==encoded(after));
            CHECK(renamed.apply({Order::RenameCity,0,0,0,u8"\u041d\u043e\u0432\u044b\u0439 \u0420\u0438\u043c",id},error));
            CHECK(renamed.save(store,"test.json",error));CHECK(restored.load(store,"test.json",error));
            CHECK(encoded(restored.snapshot())==encoded(renamed.snapshot()));
            auto foreign=before;field(field(foreign,"cities").array.front(),"owner").number=1;
            field(foreign,"capital")=scrp::Json::uint64Value(0);
            CHECK(renamed.restore(foreign,error));const auto foreignBefore=encoded(renamed.snapshot());
            CHECK(!renamed.apply({Order::RenameCity,0,0,0,"Other",id},error));
            CHECK(encoded(renamed.snapshot())==foreignBefore);
            auto capped=limits;capped.cityNameBytes=6;Game bounded(rules,capped);CHECK(bounded.restore(before,error));
            CHECK(!bounded.apply({Order::RenameCity,0,0,0,u8"\u0420\u0438\u043c!",id},error));
            CHECK(encoded(bounded.snapshot())==encoded(before));
            CHECK(bounded.apply({Order::RenameCity,0,0,0,u8"\u0420\u0438\u043c  ",id},error));
            CHECK(encoded(bounded.snapshot())==encoded(before));
        }
        // The same partial JSON overlay can cap units and explicitly clear a city cap.
        std::filesystem::create_directories(temp/"data");
        { std::ofstream(temp/"data/limits.json") << "{\"units\":512,\"cities\":null}"; }
        CHECK(scrp::Vfs::mountDir(temp.u8string())); Limits overlay; CHECK(overlay.load(error));
        CHECK(overlay.units == 512 && !overlay.cities && !overlay.mapTiles);
        scrp::Vfs::unmountAll();
        MapView view{320,200,80,16,16,16,50,80,50,true}; view.center(16,25);
        CHECK(view.area(40,40)==MapArea::Minimap);
        CHECK(view.area(40,90)==MapArea::Interface);
        CHECK(view.area(79,100)==MapArea::Interface);
        CHECK(view.area(80,16)==MapArea::World);
        CHECK(view.area(319,183)==MapArea::Interface); // unused bottom strip
        CHECK(view.area(180,185)==MapArea::Interface);
        CHECK(view.area(-1,20)==MapArea::Interface && view.area(100,15)==MapArea::Interface);
        CHECK(view.minimapPoint(40,41)==std::make_pair(40,25));
        CHECK(view.worldPoint(80,16)==std::make_pair(9,20));
        view.center(79,0); CHECK(view.y==0 && view.contains(0,0));
        view.center(1,49); CHECK(view.y==40 && view.contains(79,49));
        CHECK(view.worldPoint(80,16)==std::make_pair(74,40));
        view.wrapX=false;view.center(0,0);CHECK(view.x==0 && view.y==0);
        view.center(79,49);CHECK(view.x==65 && view.y==40);
        CHECK(selectionVisible(0,500,true) && selectionVisible(499,500,true));
        CHECK(!selectionVisible(500,500,true) && !selectionVisible(999,500,true));
        CHECK(selectionVisible(1000,500,true) && selectionVisible(500,500,false));
        // Presentation follows one tile across the world seam without changing saved state.
        Game moving(rules,limits);moving.newGame(1);
        auto motionSave=moving.snapshot();field(field(motionSave,"units").array[0],"x").number=0;
        for (auto& t:field(motionSave,"tiles").array) t.array[0].str="grassland";
        CHECK(moving.restore(motionSave,error));CHECK(moving.apply({Order::Move,1,-1,-1},error));
        CHECK(moving.unit(1)->x==rules.width-1 && moving.unit(1)->y==rules.startY-1);
        const auto afterMove=encoded(moving.snapshot());
        UnitMotion motion{1,1000,180,-1,-1};
        CHECK(motion.active(1000) && motion.active(1179) && !motion.active(1180));
        CHECK(motion.offset(1000,16).x==16 && motion.offset(1000,16).y==16);
        CHECK(motion.offset(1090,16).x==8 && motion.offset(1090,16).y==8);
        CHECK(motion.offset(1180,16).x==0 && motion.offset(1300,16).y==0);
        CHECK(encoded(moving.snapshot())==afterMove);
        motion.duration=0;CHECK(!motion.active(1000) && motion.offset(1000,16).x==0);
        CHECK(visuals.unitActivity.sentryTint[0]<255 && visuals.unitActivity.fortifyThickness==2);
        CHECK(scrp::Vfs::mountDir("assets"));
        CHECK(scrp::Json::parseAsset("data/visuals.json",visualJson,&error));
        field(field(visualJson,"unit_activity"),"fortify_thickness").number=0;
        CHECK(!visuals.parse(visualJson,rules,error));CHECK(visuals.unitActivity.fortifyThickness==2);
        scrp::Vfs::unmountAll();

        // A flat synthetic economy isolates turn/limit tests from resource patterns.
        auto flatSource=rules.source;
        auto& centerFloor=field(field(field(flatSource,"cities"),"economy"),"center_minimum");
        field(centerFloor,"food")=scrp::Json::uint64Value(2);
        field(centerFloor,"shields")=scrp::Json::uint64Value(1);
        field(centerFloor,"trade")=scrp::Json::uint64Value(1);
        for (auto& terrain:field(flatSource,"terrains").array)
            if (terrain["id"].asString()=="grassland") {
                field(terrain,"shield_pattern").type=J::Type::Null;
                field(field(terrain,"yield"),"shields")=scrp::Json::uint64Value(0);
            }
        CHECK(rules.parse(flatSource,error));
        restored=Game(rules,limits);
        Game economy(rules,limits); economy.newGame(1);
        CHECK(economy.apply({Order::FoundCity,1,0,0,"Rome"},error));
        auto economicSave=economy.snapshot();
        for (auto& t:field(economicSave,"tiles").array) t.array[0].str="grassland";
        CHECK(economy.restore(economicSave,error));
        auto output=economy.cityOutput(2);
        CHECK(output.food==4 && output.consumption==2 && output.shields==1 && output.foodBox==20);
        CHECK(output.worked.size()==1);
        for (int n=0;n<10;++n) CHECK(economy.apply({Order::EndTurn},error));
        CHECK(economy.cities()[0].population==1 && economy.cities()[0].food==20);
        CHECK(economy.apply({Order::EndTurn},error));
        CHECK(economy.cities()[0].population==2 && economy.cities()[0].food==2);
        CHECK(economy.units().size()==1 && rules.units[economy.units()[0].type].id=="militia");
        CHECK(economy.units()[0].home==2 && economy.units()[0].moves==3);
        CHECK(economy.apply({Order::Fortify,economy.units()[0].id},error));
        CHECK(economy.units()[0].activity==Activity::Fortifying && !economy.hasGarrison(economy.cities()[0]));
        CHECK(economy.apply({Order::EndTurn},error));
        CHECK(economy.units()[0].activity==Activity::Fortified && economy.hasGarrison(economy.cities()[0]));
        CHECK(!economy.apply({Order::Move,economy.units()[0].id,1,0},error));
        CHECK(economy.apply({Order::Activate,economy.units()[0].id,0,0,{},2},error));
        CHECK(!economy.hasGarrison(economy.cities()[0]));
        CHECK(economy.apply({Order::Sentry,economy.units()[0].id},error));
        CHECK(economy.hasGarrison(economy.cities()[0]));
        CHECK(economy.apply({Order::Activate,economy.units()[0].id},error));
        CHECK(economy.units()[0].activity==Activity::Active && economy.units()[0].moves==0);
        CHECK(economy.apply({Order::Production,0,0,0,"settlers",2},error));
        CHECK(!economy.apply({Order::Production,0,0,0,"unknown",2},error));
        for (int n=0;n<39;++n) CHECK(economy.apply({Order::EndTurn},error));
        const auto produced=std::find_if(economy.units().begin(),economy.units().end(),[&](const Unit& u){return rules.units[u.type].foundCity;});
        CHECK(produced!=economy.units().end() && produced->home==2);
        const auto settlerId=produced->id;
        CHECK(economy.apply({Order::Move,settlerId,1,0},error));
        CHECK(economy.apply({Order::EndTurn},error));
        CHECK(economy.apply({Order::FoundCity,settlerId,0,0,"Caesarea"},error));
        CHECK(economy.cities().size()==2);
        const auto firstOutput=economy.cityOutput(2), secondOutput=economy.cityOutput(economy.cities()[1].id);
        for (const auto& tile:firstOutput.worked) CHECK(std::find(secondOutput.worked.begin(),secondOutput.worked.end(),tile)==secondOutput.worked.end());
        CHECK(economy.save(store,"test.json",error)); CHECK(restored.load(store,"test.json",error));
        CHECK(encoded(economy.snapshot())==encoded(restored.snapshot()));
        auto corruptEconomy=economy.snapshot();field(field(corruptEconomy,"units").array[0],"home")=scrp::Json::uint64Value(1234);
        CHECK(!restored.restore(corruptEconomy,error));
        CHECK(encoded(economy.snapshot())==encoded(restored.snapshot()));
        corruptEconomy=economy.snapshot();field(field(corruptEconomy,"cities").array[0],"food").str="bad";
        CHECK(!restored.restore(corruptEconomy,error));
        corruptEconomy=economy.snapshot();field(field(corruptEconomy,"cities").array[0],"production").str="unknown";
        CHECK(!restored.restore(corruptEconomy,error));
        corruptEconomy=economy.snapshot();field(field(corruptEconomy,"cities").array[0],"shields")=scrp::Json::uint64Value(UINT64_MAX);
        CHECK(economy.restore(corruptEconomy,error)); const auto beforeOverflow=encoded(economy.snapshot());
        CHECK(!economy.apply({Order::EndTurn},error)); CHECK(error=="notice.economy_overflow");
        CHECK(encoded(economy.snapshot())==beforeOverflow);
        Limits capped; capped.population=1; capped.units=0;
        Game cappedCity(rules,capped);
        auto capSave=restored.snapshot();field(capSave,"units").array.clear();field(capSave,"cities").array.resize(1);
        auto& savedCity=field(capSave,"cities").array[0];field(savedCity,"population")=scrp::Json::uint64Value(1);
        field(savedCity,"food")=scrp::Json::uint64Value(19);field(savedCity,"shields")=scrp::Json::uint64Value(9);field(savedCity,"production").str="militia";
        CHECK(cappedCity.restore(capSave,error));
        CHECK(cappedCity.apply({Order::EndTurn},error));
        CHECK(cappedCity.cities()[0].population==1 && cappedCity.cities()[0].food==20);
        CHECK(cappedCity.units().empty() && cappedCity.cities()[0].shields==10);
        CHECK(cappedCity.turnEvents().back().key=="notice.production_unit_limit");
        CHECK(cappedCity.apply({Order::EndTurn},error)); CHECK(cappedCity.cities()[0].shields==10);
        // A food deficit consumes stores, then removes a citizen next city phase.
        field(savedCity,"population")=scrp::Json::uint64Value(3);field(savedCity,"food")=scrp::Json::uint64Value(0);
        for (auto& t:field(capSave,"tiles").array) {
            t.array[0].str="mountains";for (size_t i=2;i<5;++i) t.array[i].number=0;
        }
        Game starving(rules,limits);CHECK(starving.restore(capSave,error));
        CHECK(starving.apply({Order::EndTurn},error)); CHECK(starving.cities()[0].population==3 && starving.cities()[0].foodDeficit==4);
        CHECK(starving.apply({Order::EndTurn},error)); CHECK(starving.cities()[0].population==2);
        CHECK(starving.turnEvents().front().key=="notice.city_starvation");
        auto invalidRules=rules.source;field(field(field(invalidRules,"cities"),"economy"),"radius").array.push_back(field(field(field(invalidRules,"cities"),"economy"),"radius").array[0]);
        Rules invalidRadius;CHECK(!invalidRadius.parse(invalidRules,error));

        // UI turn policy is separate from explicit simulation/save commands.
        J turnConfig;CHECK(scrp::Json::parse(R"({"confirm_end_of_turn":false})",turnConfig,&error));
        TurnFlow flow;CHECK(flow.configure(turnConfig,error));CHECK(!flow.confirmationEnabled());
        auto dispatch=[&](Game& target,Command command) {
            const bool hadReady=target.hasReadyUnit();
            const bool accepted=target.apply(command,error);
            flow.observe(command.order,accepted,hadReady,target);return accepted;
        };
        Game turns(rules,limits);turns.newGame(1);
        auto turnSave=turns.snapshot();
        for (auto& t:field(turnSave,"tiles").array) t.array[0].str="grassland";
        auto second=field(turnSave,"units").array[0];field(second,"id")=scrp::Json::uint64Value(2);
        field(second,"roster_slot")=scrp::Json::uint64Value(1);
        field(turnSave,"units").array.push_back(second);field(turnSave,"next_id")=scrp::Json::uint64Value(3);
        CHECK(turns.restore(turnSave,error));CHECK(turns.hasReadyUnit());
        CHECK(dispatch(turns,{Order::Skip,1}));CHECK(turns.hasReadyUnit());CHECK(!flow.shouldAdvance(turns,false));
        CHECK(dispatch(turns,{Order::Move,2,1,0}));CHECK(!turns.hasReadyUnit());CHECK(turns.turn()==0);
        CHECK(!flow.shouldAdvance(turns,true)); // animation or a dialog is still open
        CHECK(flow.shouldAdvance(turns,false));
        J invalidFlow;CHECK(scrp::Json::parse(R"({"confirm_end_of_turn":"false"})",invalidFlow));
        CHECK(!flow.configure(invalidFlow,error));CHECK(!flow.confirmationEnabled());CHECK(flow.shouldAdvance(turns,false));
        CHECK(dispatch(turns,{Order::EndTurn}));CHECK(turns.turn()==1 && turns.hasReadyUnit());
        CHECK(!flow.shouldAdvance(turns,false));

        field(turnConfig,"confirm_end_of_turn").boolean=true;
        CHECK(flow.configure(turnConfig,error));CHECK(flow.confirmationEnabled());
        CHECK(dispatch(turns,{Order::Skip,1}));CHECK(dispatch(turns,{Order::Skip,2}));
        CHECK(!turns.hasReadyUnit() && turns.turn()==1);CHECK(!flow.shouldAdvance(turns,false));
        CHECK(dispatch(turns,{Order::EndTurn}));CHECK(turns.turn()==2 && turns.hasReadyUnit());
        field(turnConfig,"confirm_end_of_turn").boolean=false;CHECK(flow.configure(turnConfig,error));

        turns.newGame(1);
        CHECK(!dispatch(turns,{Order::Move,1,2,0}));CHECK(turns.hasReadyUnit());CHECK(!flow.shouldAdvance(turns,false));
        for (const auto activity:{Order::Sentry,Order::Fortify}) {
            turns.newGame(1);flow.reset();
            auto army=turns.snapshot();field(field(army,"units").array.front(),"type").str="militia";
            CHECK(turns.restore(army,error));
            CHECK(dispatch(turns,{activity,1}));CHECK(!turns.hasReadyUnit());CHECK(flow.shouldAdvance(turns,false));
            CHECK(dispatch(turns,{Order::EndTurn}));CHECK(turns.turn()==1 && !turns.hasReadyUnit());
            if (activity==Order::Fortify) {
                CHECK(turns.unit(1)->activity==Activity::Fortified && turns.unit(1)->moves==0);
                CHECK(dispatch(turns,{Order::EndTurn}));
            }
            CHECK(turns.unit(1)->moves>0);CHECK(!flow.shouldAdvance(turns,false));
            CHECK(dispatch(turns,{Order::Activate,1}));CHECK(turns.hasReadyUnit());
            CHECK(dispatch(turns,{Order::Skip,1}));CHECK(flow.shouldAdvance(turns,false));
        }

        // The manual's first-city tutorial waits when its only settler disappears.
        turns.newGame(1);flow.reset();CHECK(dispatch(turns,{Order::FoundCity,1,0,0,"Rome"}));
        CHECK(turns.units().empty() && !turns.hasReadyUnit());CHECK(!flow.shouldAdvance(turns,true));
        CHECK(!flow.shouldAdvance(turns,false));CHECK(dispatch(turns,{Order::EndTurn}));
        CHECK(turns.turn()==1);CHECK(!flow.shouldAdvance(turns,false));
        CHECK(dispatch(turns,{Order::EndTurn}));CHECK(turns.turn()==2); // explicit idle confirmation
        auto nearProduction=turns.snapshot();
        for (auto& t:field(nearProduction,"tiles").array) t.array[0].str="grassland";
        field(field(nearProduction,"cities").array[0],"shields")=scrp::Json::uint64Value(9);
        CHECK(turns.restore(nearProduction,error));flow.reset();
        CHECK(dispatch(turns,{Order::EndTurn}));CHECK(turns.units().size()==1 && turns.hasReadyUnit());
        CHECK(!flow.shouldAdvance(turns,false)); // a new unit awaits its own orders
        CHECK(dispatch(turns,{Order::Skip,turns.units()[0].id}));CHECK(flow.shouldAdvance(turns,false));
        const auto exhausted=turns.snapshot();
        flow.reset();CHECK(turns.restore(exhausted,error));CHECK(!turns.hasReadyUnit());
        CHECK(!flow.shouldAdvance(turns,false)); // loading an idle save never advances it

        Limits turnCap=limits;turnCap.turns=0;Game boundedTurns(rules,turnCap);boundedTurns.newGame(1);flow.reset();
        CHECK(dispatch(boundedTurns,{Order::Skip,1}));CHECK(flow.shouldAdvance(boundedTurns,false));
        const auto beforeFailedTurn=encoded(boundedTurns.snapshot());
        CHECK(!dispatch(boundedTurns,{Order::EndTurn}));CHECK(error=="notice.turn_limit");
        CHECK(encoded(boundedTurns.snapshot())==beforeFailedTurn);CHECK(!flow.shouldAdvance(boundedTurns,false));
        // Revealing adjacent terrain must not reshape an already drawn tile.
        // This also covers the cylindrical seam and the atlas regions used by the city view.
        auto layerKey=[](const std::vector<SpriteLayer>& layers) {
            std::string key;
            for (const auto& l:layers) {
                key+=l.atlas;
                for (int n:{l.source.x,l.source.y,l.source.w,l.source.h,
                            l.destination.x,l.destination.y,l.destination.w,l.destination.h}) key+=":"+std::to_string(n);
                key+=';';
            }
            return key;
        };
        for (const auto* terrain:{"ocean","river","hills","mountains","forest","desert"}) {
            Game fog(rules,limits);fog.newGame(1);auto state=fog.snapshot();
            auto& cells=field(state,"tiles").array;
            const int cx=0,cy=30;
            for (auto& cell:cells) cell.array[1].number=0;
            cells[size_t(cy*rules.width+cx)].array[0].str=terrain;
            cells[size_t(cy*rules.width+cx)].array[1].number=1;
            const int dx[]={0,1,0,-1,1,1,-1,-1},dy[]={-1,0,1,0,-1,1,1,-1};
            for (int i=0;i<8;++i)
                cells[size_t((cy+dy[i])*rules.width+fog.wrap(cx+dx[i]))].array[0].str=
                    std::string(terrain)=="ocean" ? "grassland" : terrain;
            CHECK(fog.restore(state,error));
            const auto connected=terrainNeighbors(fog,cx,cy);
            const auto originalLayers=layerKey(visuals.tileLayers(terrain,connected));
            CHECK(!connected[3].empty()); // West neighbor wraps across the seam despite fog.
            for (int i=0;i<8;++i) {
                cells[size_t((cy+dy[i])*rules.width+fog.wrap(cx+dx[i]))].array[1].number=1;
                CHECK(fog.restore(state,error));
                CHECK(terrainNeighbors(fog,cx,cy)==connected);
                CHECK(layerKey(visuals.tileLayers(terrain,terrainNeighbors(fog,cx,cy)))==originalLayers);
            }
            CHECK(terrainNeighbors(fog,cx,0)[0].empty()); // No north neighbor beyond the pole.
        }
        std::cout << "FirstDawn game: " << checks << " checks passed\n"; return 0;
    } catch (const std::exception& e) { std::cerr << "Game test failure: " << e.what() << '\n'; return 1; }
}
