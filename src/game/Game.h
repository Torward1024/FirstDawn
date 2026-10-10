#pragma once
#include "data/Rules.h"
#include "data/Limits.h"
#include "scrp/SaveStore.h"
#include <cstdint>
#include <map>
#include <optional>

namespace firstdawn {
struct Tile {
    int terrain = 0; bool explored = false, visible = false;
    bool road = false, irrigation = false, mine = false, pollution = false;
};
using EntityId = uint64_t;
enum class Activity { Active, Sentry, Fortified, Working };
struct Unit {
    EntityId id = 0; int type = 0, x = 0, y = 0, moves = 0;
    Activity activity = Activity::Active; EntityId home = 0;
    Work work = Work::None; uint64_t workRemaining = 0; int workTerrain = -1;
};
struct City {
    EntityId id = 0; int x = 0, y = 0; uint64_t population = 1;
    std::string name; bool walls = false;
    uint64_t food = 0, shields = 0;
    std::string production;
    bool manualWorkers = false;
    std::vector<std::pair<int,int>> workers;
    std::map<uint64_t,Specialist> specialistRoles; // Non-entertainer exceptions in the specialist roster.
};
struct CityOutput {
    uint64_t food = 0, shields = 0, trade = 0, consumption = 0, foodBox = 0;
    std::array<uint64_t,3> specialists{};
    uint64_t luxuries = 0, taxes = 0, science = 0;
    std::vector<std::pair<int,int>> worked, available;
};
struct TurnEvent { std::string key; std::vector<std::pair<std::string,std::string>> arguments; };
struct PopulationSummary {
    uint64_t citizens = 0, workers = 0;
    std::array<uint64_t,3> specialists{};
    std::optional<uint64_t> inhabitants = 0;
};
enum class Order { Move, FoundCity, Skip, EndTurn, Production, Sentry, Fortify, Activate, Road, Irrigate, Mine, WorkTile, AutoWorkers, CycleSpecialist, CleanPollution };
struct Command { Order order; EntityId unit = 0; int dx = 0, dy = 0; std::string name{}; EntityId city = 0; uint64_t citizen = 0; };

class Game {
public:
    explicit Game(Rules rules, Limits limits = {}) : rules_(std::move(rules)), limits_(std::move(limits)) {}
    const Rules& rules() const { return rules_; }
    uint64_t turn() const { return turn_; }
    uint64_t money() const { return money_; }
    uint64_t research() const { return research_; }
    PopulationSummary population() const;
    uint32_t seed() const { return seed_; }
    const std::vector<Tile>& tiles() const { return tiles_; }
    const std::vector<Unit>& units() const { return units_; }
    const std::vector<City>& cities() const { return cities_; }
    const Unit* unit(EntityId id) const;
    bool hasReadyUnit() const;
    bool irrigationWater(int x,int y) const;
    std::array<uint64_t,3> tileYield(int x,int y,bool center = false) const;
    const City* cityAt(int x, int y) const;
    CityOutput cityOutput(EntityId id, bool economy = true) const;
    const std::vector<TurnEvent>& turnEvents() const { return turnEvents_; }
    bool hasGarrison(const City& city) const;
    const Tile* tile(int x, int y) const;
    int wrap(int64_t x) const;
    void newGame(uint32_t seed);
    bool apply(const Command& command, std::string& message);
    const std::vector<std::pair<std::string, std::string>>& noticeArguments() const { return noticeArguments_; }
    std::string suggestedCityName() const;
    scrp::JsonValue snapshot() const;
    bool restore(const scrp::JsonValue& value, std::string& error);
    bool save(const scrp::SaveStore& store, const std::string& name, std::string& error) const;
    bool load(const scrp::SaveStore& store, const std::string& name, std::string& error);
    bool scenario(const scrp::JsonValue& script, std::string& error);
private:
    Rules rules_;
    Limits limits_;
    uint64_t turn_ = 0, money_ = 0, research_ = 0;
    EntityId nextId_ = 1;
    uint32_t seed_ = 1;
    std::vector<Tile> tiles_;
    std::vector<Unit> units_;
    std::vector<City> cities_;
    std::vector<std::pair<std::string, std::string>> noticeArguments_;
    std::vector<TurnEvent> turnEvents_;
    std::vector<CityOutput> cityOutputs(bool economy = true) const;
    void advanceCities();
    void advanceWork();
    void workStep(Unit& unit,bool recordEvent = true);
    void cancelWork(Unit& unit);
    void improveCityTile(int x,int y);
    bool workable(const City& city,int x,int y) const;
    void normalizeWorkers();
    const WorkRule& workRule(Work kind, int terrain) const;
    void updateVision();
};
} // namespace firstdawn
