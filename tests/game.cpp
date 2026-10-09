#include "game/Game.h"
#include "data/Visuals.h"
#include "scrp/Vfs.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <limits>
#include <fstream>
#include <stdexcept>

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
        CHECK(rules.load(error)); CHECK(limits.load(error));
        Visuals visuals; CHECK(visuals.load(rules,error));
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
        for (uint64_t id = 1; id <= 5000; ++id) { auto u = unit; field(u, "id") = scrp::Json::uint64Value(id); field(snapshot, "units").array.push_back(std::move(u)); }
        CHECK(game.restore(snapshot, error)); CHECK(game.units().size() == 5000);
        restricted = limits; restricted.units = 4096; Game cappedUnits(rules, restricted); CHECK(!cappedUnits.restore(snapshot, error));
        game.newGame(1); CHECK(game.apply({Order::FoundCity, 1, 0, 0, "Rome"}, error)); snapshot = game.snapshot();
        for (auto& node : field(snapshot, "tiles").array) node.array[0].str = "grassland";
        const auto city = field(snapshot, "cities").array.front(); field(snapshot, "cities").array.clear();
        field(snapshot, "next_id") = scrp::Json::uint64Value(1001);
        for (int n = 0; n < 300; ++n) { auto c = city; field(c, "id") = scrp::Json::uint64Value(n + 1); field(c, "x").number = n % rules.width; field(c, "y").number = 1 + n / rules.width; field(snapshot, "cities").array.push_back(std::move(c)); }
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
        // The same partial JSON overlay can cap units and explicitly clear a city cap.
        std::filesystem::create_directories(temp/"data");
        { std::ofstream(temp/"data/limits.json") << "{\"units\":512,\"cities\":null}"; }
        CHECK(scrp::Vfs::mountDir(temp.u8string())); Limits overlay; CHECK(overlay.load(error));
        CHECK(overlay.units == 512 && !overlay.cities && !overlay.mapTiles);
        scrp::Vfs::unmountAll(); std::cout << "FirstDawn game: " << checks << " checks passed\n"; return 0;
    } catch (const std::exception& e) { std::cerr << "Game test failure: " << e.what() << '\n'; return 1; }
}
