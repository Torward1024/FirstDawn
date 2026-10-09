#include "Play.h"
#include "Game.h"
#include "MapArt.h"
#include "core/civ1/Resources.h"
#include "scrp/Config.h"
#include "scrp/Gfx.h"
#include "scrp/Input.h"
#include "scrp/MicroFont.h"
#include "scrp/Localization.h"
#include "scrp/Utf8.h"
#include "scrp/Window.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace firstdawn {
namespace {
namespace fs = std::filesystem;
using J = scrp::JsonValue;
constexpr char memorialTrigger[] = "george";
constexpr char memorialHeading[] = "In memory of my father";
constexpr char memorialName[] = "George Rudnitskij";
constexpr const char* memorialLines[] = {"Your love of Civilization", "started this journey.", "Thank you for every adventure."};
constexpr char memorialHint[] = "Enter or Esc to return";
enum class Action { North, South, West, East, NW, NE, SW, SE, Found, End, Skip, Next, Center, Save, Load, New, Quit, Count };
const char* actionName(Action value) {
    static const char* names[] = {"north", "south", "west", "east", "northwest", "northeast", "southwest", "southeast",
                                  "found_city", "end_turn", "skip", "next_unit", "center", "save", "load", "new_game", "quit"};
    return names[size_t(value)];
}
int dimension(const J& value, const char* field, int min, int max) {
    const auto& n = value[field];
    if (n.type != J::Type::Number || std::floor(n.number) != n.number || n.number < min || n.number > max)
        throw std::runtime_error(std::string("Invalid game.json field: ") + field);
    return n.asInt();
}
void require(bool value, const std::string& error) { if (!value) throw std::runtime_error(error); }
std::string upper(std::string text) { for (char& c : text) if (c >= 'a' && c <= 'z') c -= 'a' - 'A'; return text; }
void debugLabel(scrp::Gfx& gfx, int x, int y, const std::string& text, SDL_Color color = {239, 232, 182, 255}, int length = 100) {
    scrp::MicroFont::draw(gfx, x, y, upper(text.substr(0, size_t(std::max(0, length)))).c_str(), color);
}
bool loadScript(const std::string& filename, J& out, std::string& error) {
    std::ifstream file(fs::u8path(filename), std::ios::binary);
    if (!file) { error = "Cannot open scenario: " + filename; return false; }
    return scrp::Json::parse(std::string(std::istreambuf_iterator<char>(file), {}), out, &error);
}
struct Video {
    Video() { require(SDL_InitSubSystem(SDL_INIT_VIDEO) == 0, SDL_GetError()); }
    ~Video() { SDL_QuitSubSystem(SDL_INIT_VIDEO); }
};
struct Display {
    scrp::Window window;
    scrp::Gfx gfx;
    ~Display() { gfx.shutdown(); window.shutdown(); }
};
}

int play(const PlayOptions& options) {
    std::string error;
    Rules rules; Limits limits;
    require(rules.load(error), error); require(limits.load(error), error);
    scrp::Localization locale;
    require(locale.load("data/localization.json", &error, options.language), error);
    Game game(rules, limits); game.newGame(options.seed);
    if (!options.script.empty()) {
        J script; require(loadScript(options.script, script, error), error); require(game.scenario(script, error), error);
    }
    if (options.simulate) {
        std::cout << "Simulation passed: turn " << game.turn() << ", " << game.units().size()
                  << " units, " << game.cities().size() << " cities\n";
        return 0;
    }
    J config; require(scrp::loadConfig("data/game.json", config, &error), error);
    require(config.isObject() && config["schema_version"].type == J::Type::Number && config["schema_version"].number == 1, "Unsupported game.json schema");
    const int width = dimension(config["window"], "width", 160, 4096), height = dimension(config["window"], "height", 128, 4096);
    dimension(config["window"], "scale", 1, 8);
    require(config["window"]["art_scale"].type == J::Type::Number && config["window"]["art_scale"].number == 1, "FirstDawn uses art_scale 1");
    const int sidebar = dimension(config["layout"], "sidebar", 48, width - 32);
    const int top = dimension(config["layout"], "top", 8, height - 64), bottom = dimension(config["layout"], "bottom", 8, height - top - 32);
    const int tileSize = dimension(config["layout"], "tile_size", 4, 64);
    const int cols = (width - sidebar) / tileSize, rows = (height - top - bottom) / tileSize;
    require(cols > 0 && rows > 0, "No map area in game.json");
    Visuals visuals; require(visuals.load(rules, error), error);
    scrp::KeyBindings<Action> keys; require(keys.load(config["keys"], actionName, &error), error);

    const fs::path relativeSave = fs::u8path(options.saveDirectory.empty() ? config["save"]["directory"].asString() : options.saveDirectory);
    require(!relativeSave.empty() && !relativeSave.is_absolute(), "Save directory must be relative to the game");
    for (const auto& component : relativeSave) require(component != "..", "Save directory cannot escape the game");
    const fs::path savePath = fs::weakly_canonical(fs::u8path(options.base) / relativeSave);
    const fs::path sourcePath = fs::weakly_canonical(fs::u8path(options.resources));
    auto ancestor = [](const fs::path& path, const fs::path& parent) {
        auto p = path.begin(); for (auto q = parent.begin(); q != parent.end(); ++q, ++p) if (p == path.end() || *p != *q) return false;
        return true;
    };
    require(!ancestor(savePath, sourcePath), "Save directory must be outside the original resources");
    if (!options.capture.empty()) require(!ancestor(fs::weakly_canonical(fs::u8path(options.capture)), sourcePath), "Capture must be outside the original resources");
    scrp::SaveStore saves(savePath.u8string());
    const auto slot = config["save"]["slot"].asString(); require(!saves.path(slot).empty(), "Invalid save slot");

    Video video; Display display;
    if (options.smoke) {
        auto set = [](J& object, const char* name, J::Type type, bool value) {
            for (auto& field : object.object) if (field.first == name) { field.second.type = type; field.second.boolean = value; return; }
            J field; field.type = type; field.boolean = value; object.object.emplace_back(name, field);
        };
        for (auto& field : config.object) if (field.first == "window") {
            set(field.second, "hidden", J::Type::Bool, true); set(field.second, "software", J::Type::Bool, true);
        }
    }
    require(display.window.open(locale.text("window.title").c_str(), config["window"], 0, !options.smoke), SDL_GetError());
    display.gfx.configure(config["gfx"]); require(display.gfx.init(display.window.renderer(), width, height), SDL_GetError());
    auto& gfx = display.gfx;
    require(gfx.assets().loadRegistry(), "Missing sprite registry");
    MapArt art; const bool nativeAtlas = !options.diagnostic;
    if (nativeAtlas) require(art.load(gfx, visuals, error), error);
    auto label = [&](scrp::Gfx& target, int x, int y, const std::string& text,
                     SDL_Color color = SDL_Color{239, 232, 182, 255}, int length = 100, const std::string& role = "body") {
        if (nativeAtlas) require(art.drawText(target, x, y, text, color, std::min(width - x, length * 4), role), SDL_GetError());
        else debugLabel(target, x, y, text, color, length);
    };
    auto dataName = [&](const std::string& key, const std::string& fallback) {
        const auto translated = locale.text(key); return translated == key ? fallback : translated;
    };
    EntityId selected = game.units().empty() ? 0 : game.units().front().id;
    int focusX = rules.startX, focusY = rules.startY, cameraX = 0, cameraY = 0;
    size_t selectedCity = std::numeric_limits<size_t>::max();
    std::string message = locale.text("notice.await_orders"), name;
    bool naming = false, nameEdited = false, cityOpen = false, running = true, memorialOpen = false;
    std::string secret;
    auto center = [&]() {
        if (const auto* unit = game.unit(selected)) { focusX = unit->x; focusY = unit->y; }
        cameraX = focusX - cols / 2; cameraY = std::clamp(focusY - rows / 2, 0, std::max(0, rules.height - rows));
        if (!rules.wrapX) cameraX = std::clamp(cameraX, 0, std::max(0, rules.width - cols));
    };
    auto choose = [&](bool cycle) {
        if (game.units().empty()) { selected = 0; return; }
        auto it = std::find_if(game.units().begin(), game.units().end(), [&](const Unit& u) { return u.id == selected; });
        size_t start = it == game.units().end() ? 0 : size_t(it - game.units().begin()) + (cycle ? 1 : 0);
        for (size_t n = 0; n < game.units().size(); ++n) {
            const auto& unit = game.units()[(start + n) % game.units().size()];
            if (unit.moves > 0 && unit.activity == Activity::Active) { selected = unit.id; center(); return; }
        }
        if (!game.unit(selected)) selected = game.units().front().id;
    };
    auto order = [&](Command command) {
        command.unit = selected;
        std::string key;
        const bool accepted = game.apply(command, key);
        message = locale.text(key, game.noticeArguments());
        if (key.rfind("terrain.", 0) == 0) {
            const auto id = rules.terrain(key.substr(8));
            if (id >= 0) message = dataName(key, rules.terrains[id].name);
        }
        if (accepted) {
            if (command.order == Order::FoundCity) {
                selectedCity = game.cities().size() - 1; const auto& city = game.cities().back();
                focusX = city.x; focusY = city.y; cityOpen = true;
            }
            choose(false); center();
        }
    };
    center();
    if (!game.cities().empty() && game.units().empty()) {
        const auto& city = game.cities().back(); focusX = city.x; focusY = city.y; selectedCity = game.cities().size() - 1;
        center(); message = locale.text("notice.city_founded", {{"city", city.name}});
    }
    const int miniHeight = std::min(50, height - top - 72);
    auto draw = [&]() {
        gfx.beginFrame({21, 22, 24, 255});
        gfx.fillRectScreen(0, 0, width, top, {165, 164, 148, 255});
        static const char* menuKeys[] = {"menu.game", "menu.orders", "menu.advisors", "menu.world", "menu.civilopedia"};
        int menuX = 4;
        for (const auto* key : menuKeys) {
            const auto text = locale.text(key); label(gfx, menuX, 4, text, {20,20,20,255}, (width-menuX)/4, "menu");
            menuX += nativeAtlas ? art.textWidth(text, "menu") + 12 : int(text.size()) * 4 + 12;
        }
        gfx.fillRectScreen(0, top, sidebar, height - top - bottom, {49, 48, 40, 255});
        for (int my = 0; my < miniHeight; ++my) for (int mx = 0; mx < sidebar; ++mx) {
            const auto* tile = game.tile(int(int64_t(mx) * rules.width / sidebar), int(int64_t(my) * rules.height / miniHeight));
            if (tile && (tile->explored || options.reveal)) {
                const auto& t = rules.terrains[tile->terrain]; gfx.fillRectScreen(mx, top + my, 1, 1, {Uint8(t.color[0]), Uint8(t.color[1]), Uint8(t.color[2]), 255});
            }
        }
        const int miniX = int(int64_t(game.wrap(focusX)) * sidebar / rules.width), miniY = int(int64_t(focusY) * miniHeight / rules.height);
        gfx.drawRectScreen(std::clamp(miniX - 2, 0, sidebar - 4), top + std::clamp(miniY - 2, 0, miniHeight - 4), 4, 4, {255, 255, 255, 255});
        const int info = top + miniHeight + 6;
        label(gfx, 4, info, dataName("civilization."+visuals.civilization, visuals.civilization), {239,232,182,255}, sidebar/4-2); label(gfx, 4, info + 10, locale.text("panel.turn", {}, game.turn()), {239,232,182,255}, sidebar/4-2);
        label(gfx, 4, info + 20, locale.text("panel.cities", {}, game.cities().size()), {239,232,182,255}, sidebar/4-2);
        if (const auto* unit = game.unit(selected)) {
            label(gfx, 4, info + 35, dataName("unit."+rules.units[unit->type].id, rules.units[unit->type].name), {255, 255, 255, 255}, sidebar / 4 - 2);
            label(gfx, 4, info + 45, locale.text("panel.moves", {{"whole",std::to_string(unit->moves/3)},{"fraction",std::to_string(unit->moves%3)}}), {239,232,182,255}, sidebar/4-2);
            label(gfx, 4, info + 55, dataName("terrain."+rules.terrains[game.tile(unit->x, unit->y)->terrain].id, rules.terrains[game.tile(unit->x, unit->y)->terrain].name), {209, 207, 188, 255}, sidebar / 4 - 2);
        } else label(gfx, 4, info + 35, locale.text("panel.no_units"), {239,232,182,255}, sidebar/4-2, "small");
        label(gfx, 4, height - bottom - 30, locale.text("hint.found", {{"key",config["keys"]["found_city"].at(0).asString()}}), {239,232,182,255}, sidebar/4-2, "small");
        label(gfx, 4, height - bottom - 20, locale.text("hint.end_turn", {{"key",config["keys"]["end_turn"].at(0).asString()}}), {239,232,182,255}, sidebar/4-2, "small");
        label(gfx, 4, height - bottom - 10, locale.text("hint.save_load", {{"save",config["keys"]["save"].at(0).asString()},{"load",config["keys"]["load"].at(0).asString()}}), {239,232,182,255}, sidebar/4-2, "small");
        for (int row = 0; row < rows; ++row) for (int col = 0; col < cols; ++col) {
            const int wx = game.wrap(int64_t(cameraX) + col), wy = cameraY + row;
            const auto* tile = game.tile(wx, wy);
            if (!tile || (!tile->explored && !options.reveal)) continue;
            const int x = sidebar + col * tileSize, y = top + row * tileSize;
            const auto& terrain = rules.terrains[tile->terrain];
            const SDL_Color tint = tile->visible || options.reveal ? SDL_Color{255, 255, 255, 255} : SDL_Color{Uint8(visuals.unexploredTint[0]), Uint8(visuals.unexploredTint[1]), Uint8(visuals.unexploredTint[2]), 255};
            if (nativeAtlas) {
                std::array<std::string, 8> neighbors;
                static const int dx[] = {0, 1, 0, -1, 1, 1, -1, -1}, dy[] = {-1, 0, 1, 0, -1, 1, 1, -1};
                for (size_t i = 0; i < 8; ++i) if (const auto* n = game.tile(game.wrap(int64_t(wx) + dx[i]), wy + dy[i]))
                    if (n->explored || options.reveal) neighbors[i] = rules.terrains[n->terrain].id;
                for (const auto& layer : visuals.tileLayers(terrain.id, neighbors)) require(art.draw(gfx, layer, x, y, tileSize, tint), SDL_GetError());
            } else gfx.fillRectScreen(x, y, tileSize, tileSize, {Uint8(terrain.color[0] * tint.r / 255), Uint8(terrain.color[1] * tint.g / 255), Uint8(terrain.color[2] * tint.b / 255), 255});
            if (const auto* city = game.cityAt(wx, wy)) {
                if (nativeAtlas) require(art.drawCity(gfx, visuals.city, city->population, city->walls, game.hasGarrison(*city), x, y, tileSize), SDL_GetError());
                else gfx.fillRectScreen(x + 3, y + 3, std::max(1, tileSize - 6), std::max(1, tileSize - 6), {225, 220, 153, 255});
                if (!nativeAtlas) label(gfx, x, y + tileSize - 5, std::to_string(city->population), {255, 255, 255, 255});
            }
            for (const auto& unit : game.units()) if (unit.x == wx && unit.y == wy) {
                if (game.cityAt(wx, wy) && unit.activity != Activity::Active) continue;
                if (nativeAtlas) require(art.draw(gfx, visuals.units.at(rules.units[unit.type].id), x, y, tileSize), SDL_GetError());
                else gfx.fillRectScreen(x + 5, y + 2, std::max(1, tileSize - 10), std::max(1, tileSize - 4), {246, 246, 215, 255});
                if (unit.id == selected) gfx.drawRectScreen(x, y, tileSize, tileSize, unit.moves ? SDL_Color{255, 255, 255, 255} : SDL_Color{118, 118, 118, 255});
            }
        }
        for (const auto& city : game.cities()) {
            int64_t col = int64_t(city.x) - cameraX;
            if (rules.wrapX) col = (col % rules.width + rules.width) % rules.width;
            const int row = city.y - cameraY;
            if (col >= 0 && col < cols && row >= 0 && row < rows - 1)
                label(gfx, sidebar + int(col) * tileSize, top + (row + 1) * tileSize, city.name, {12, 227, 235, 255}, (width - sidebar - int(col) * tileSize) / 4, "small");
        }
        gfx.fillRectScreen(0, height - bottom, width, bottom, {165, 164, 148, 255});
        label(gfx, 4, height - bottom + 5, message, {20, 20, 20, 255}, (width - 8) / 4);
        if (naming || cityOpen) {
            const int x = width / 2 - 80, y = height / 2 - 30;
            gfx.fillRectScreen(x, y, 160, 60, {49, 48, 40, 255}); gfx.drawRectScreen(x, y, 160, 60, {239, 232, 182, 255});
            if (naming) {
                label(gfx, x + 8, y + 8, locale.text("dialog.found")); label(gfx, x + 8, y + 25, name + "_", {255, 255, 255, 255}, 35);
                label(gfx, x + 8, y + 46, locale.text("dialog.confirm"), {239,232,182,255}, 35, "small");
            } else if (selectedCity < game.cities().size()) {
                const auto& city = game.cities()[size_t(selectedCity)];
                label(gfx, x + 8, y + 8, city.name, {255, 255, 255, 255}, 35);
                label(gfx, x + 8, y + 22, locale.text("dialog.population_label"), {239,232,182,255}, 35, "small");
                label(gfx, x + 8, y + 32, std::to_string(city.population), {239,232,182,255}, 35);
                label(gfx, x + 8, y + 46, locale.text("dialog.return"), {239,232,182,255}, 35, "small");
            }
        }
        if (options.catalog) {
            gfx.fillRectScreen(0, 0, width, height, {0, 0, 0, 255});
            label(gfx, 4, 4, locale.text("catalog.title"));
            const int cellW = width / 4, cellH = (height - 20) / 4;
            for (size_t i = 0; i < rules.terrains.size(); ++i) {
                const auto& t = rules.terrains[i]; const int x = int(i % 4) * cellW, y = 20 + int(i / 4) * cellH;
                label(gfx, x + 2, y, dataName("terrain."+t.id,t.name), {239,232,182,255}, cellW/4-1, "small");
                for (int joined = 0; joined < 2; ++joined) {
                    std::array<std::string, 8> neighbors;
                    if (joined) neighbors.fill(t.land ? t.id : "grassland");
                    const int tx = x + joined * 36 + 2, ty = y + 8;
                    if (nativeAtlas) for (const auto& l : visuals.tileLayers(t.id, neighbors)) require(art.draw(gfx, l, tx, ty, 32), SDL_GetError());
                    else gfx.fillRectScreen(tx, ty, 32, 32, {Uint8(t.color[0]), Uint8(t.color[1]), Uint8(t.color[2]), 255});
                }
            }
            const int y = 20 + 3 * cellH;
            label(gfx, 4, y, dataName("unit."+rules.units.front().id,rules.units.front().name), {239,232,182,255}, 18, "small");
            if (nativeAtlas) {
                for (const auto& l : visuals.terrains.at("grassland").base) require(art.draw(gfx, l, 4, y + 8, 32), SDL_GetError());
                require(art.draw(gfx, visuals.units.at(rules.units.front().id), 4, y + 8, 32), SDL_GetError());
                for (int state = 0; state < 4; ++state) {
                    const int cx = cellW + state * 50;
                    label(gfx, cx, y, locale.text(state == 0 ? "catalog.city" : state == 1 ? "catalog.garrison" : state == 2 ? "catalog.walls" : "catalog.both"), {239,232,182,255}, 12, "small");
                    for (const auto& l : visuals.terrains.at("grassland").base) require(art.draw(gfx, l, cx, y + 8, 32), SDL_GetError());
                    require(art.drawCity(gfx, visuals.city, 1, state >= 2, state % 2, cx, y + 8, 32), SDL_GetError());
                }
            }
        }
        if (memorialOpen) {
            const int panelWidth = std::min(240, width - 16), panelHeight = 100;
            const int x = (width - panelWidth) / 2, y = (height - panelHeight) / 2;
            gfx.fillRectScreen(x, y, panelWidth, panelHeight, {21, 22, 24, 255});
            gfx.drawRectScreen(x, y, panelWidth, panelHeight, {239, 232, 182, 255});
            auto centered = [&](int dy, const std::string& text, SDL_Color color) {
                const int textWidth = std::min(nativeAtlas ? art.textWidth(text) : int(text.size())*4, panelWidth-16);
                label(gfx, x + (panelWidth-textWidth)/2, y+dy, text, color, (panelWidth-16)/4);
            };
            centered(12, memorialHeading, {239, 232, 182, 255});
            centered(28, memorialName, {255, 255, 255, 255});
            for (size_t i = 0; i < 3; ++i) centered(44 + int(i) * 12, memorialLines[i], {209, 207, 188, 255});
            centered(panelHeight - 12, memorialHint, {165, 164, 148, 255});
        }
        if (!options.capture.empty()) require(gfx.captureBmp(options.capture, &error), error);
        gfx.endFrame();
    };
    draw();
    if (options.smoke) { std::cout << "Game render smoke test passed\n"; return 0; }
    while (running) {
        SDL_Event event; if (!SDL_WaitEvent(&event)) throw std::runtime_error(SDL_GetError());
        if (event.type == SDL_QUIT) break;
        if (memorialOpen) {
            if (event.type == SDL_KEYDOWN && !event.key.repeat &&
                (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_RETURN)) memorialOpen = false;
        } else if (naming) {
            if (event.type == SDL_TEXTINPUT) {
                const std::string input = event.text.text;
                for (size_t pos = 0; pos < input.size();) {
                    const size_t start = pos; uint32_t code;
                    if (!scrp::Utf8::next(input, pos, code)) break;
                    if (code < 32 || code == 127) continue;
                    if (!nameEdited) { name.clear(); nameEdited = true; }
                    if (Limits::allows(limits.cityNameBytes, uint64_t(name.size()) + pos - start)) name.append(input, start, pos-start);
                }
            }
            if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                if (event.key.keysym.sym == SDLK_BACKSPACE && !name.empty()) { scrp::Utf8::popBack(name); nameEdited = true; }
                if (event.key.keysym.sym == SDLK_ESCAPE) { naming = false; SDL_StopTextInput(); }
                if (event.key.keysym.sym == SDLK_RETURN && !name.empty()) { naming = false; SDL_StopTextInput(); order({Order::FoundCity, 0, 0, 0, name}); }
            }
        } else if (cityOpen) {
            if (event.type == SDL_KEYDOWN && (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_RETURN)) cityOpen = false;
        } else if (event.type == SDL_KEYDOWN && !event.key.repeat) {
            const auto letter = event.key.keysym.sym;
            if (letter >= SDLK_a && letter <= SDLK_z) {
                secret += char(letter);
                while (!secret.empty() && std::string(memorialTrigger).compare(0, secret.size(), secret) != 0) secret.erase(0, 1);
                if (secret == memorialTrigger) { memorialOpen = true; secret.clear(); draw(); continue; }
            } else secret.clear();
            const auto key = event.key.keysym.scancode;
            for (size_t i = 0; i < size_t(Action::Count); ++i) {
                const auto action = Action(i); if (!keys.isBound(action, key)) continue;
                if (i < 8) {
                    static const int dx[] = {0, 0, -1, 1, -1, 1, -1, 1}, dy[] = {-1, 1, 0, 0, -1, -1, 1, 1};
                    order({Order::Move, 0, dx[i], dy[i], {}});
                } else if (action == Action::Found) {
                    const auto* unit = game.unit(selected);
                    if (unit && unit->moves > 0 && rules.units[unit->type].foundCity && !game.cityAt(unit->x, unit->y)) {
                        name = game.suggestedCityName(); nameEdited = false; naming = true; SDL_StartTextInput();
                    } else message = locale.text("notice.select_settler");
                } else if (action == Action::End) order({Order::EndTurn, 0, 0, 0, {}});
                else if (action == Action::Skip) order({Order::Skip, 0, 0, 0, {}});
                else if (action == Action::Next) choose(true);
                else if (action == Action::Center) center();
                else if (action == Action::Save) {
                    const bool saved = game.save(saves, slot, error); message = locale.text(saved ? "notice.saved" : "notice.save_failed");
                    if (!saved) std::cerr << error << '\n';
                }
                else if (action == Action::Load) {
                    if (game.load(saves, slot, error)) { selected = 0; selectedCity = std::numeric_limits<size_t>::max(); choose(false);
                        if (!game.cities().empty()) { focusX = game.cities().front().x; focusY = game.cities().front().y; }
                        center(); message = locale.text("notice.loaded");
                    } else { message = locale.text("notice.load_failed"); std::cerr << error << '\n'; }
                } else if (action == Action::New) { Game next(rules, limits); next.newGame(options.seed); game = std::move(next);
                    selected = game.units().front().id; selectedCity = std::numeric_limits<size_t>::max(); center(); message = locale.text("notice.new_game");
                } else if (action == Action::Quit) running = false;
                break;
            }
        } else if (event.type == SDL_MOUSEBUTTONDOWN) {
            float lx, ly; SDL_RenderWindowToLogical(display.window.renderer(), event.button.x, event.button.y, &lx, &ly);
            if (lx >= 0 && lx < sidebar && ly >= top && ly < top + miniHeight) {
                focusX = int(lx * rules.width / sidebar); focusY = int((ly - top) * rules.height / miniHeight);
                selected = 0; center();
            } else if (lx >= sidebar && lx < sidebar + cols * tileSize && ly >= top && ly < top + rows * tileSize) {
                const int wx = game.wrap(int64_t(cameraX) + int((lx - sidebar) / tileSize)), wy = cameraY + int((ly - top) / tileSize);
                if (event.button.button == SDL_BUTTON_RIGHT) {
                    if (const auto* unit = game.unit(selected)) {
                        int dx = wx - unit->x; if (rules.wrapX && dx > rules.width / 2) dx -= rules.width; if (rules.wrapX && dx < -rules.width / 2) dx += rules.width;
                        order({Order::Move, 0, dx, wy - unit->y, {}});
                    }
                } else if (event.button.button == SDL_BUTTON_LEFT) {
                    bool found = false;
                    for (const auto& unit : game.units()) if (unit.x == wx && unit.y == wy) { selected = unit.id; center(); found = true; break; }
                    if (!found && game.cityAt(wx, wy)) {
                        for (size_t i = 0; i < game.cities().size(); ++i) if (game.cities()[i].x == wx && game.cities()[i].y == wy) { selectedCity = i; cityOpen = true; break; }
                    } else if (!found) { focusX = wx; focusY = wy; selected = 0; center(); }
                }
            }
        }
        if (running) draw();
    }
    SDL_StopTextInput(); return 0;
}
} // namespace firstdawn
