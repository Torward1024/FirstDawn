#pragma once
#include "WorldGeneration.h"
#include "CivilWar.h"
#include "CampaignReplay.h"
#include "Finance.h"
#include "Happiness.h"
#include "LandNavigation.h"
#include "LandMissions.h"
#include "data/Rules.h"
#include "data/Limits.h"
#include "scrp/SaveStore.h"
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>

namespace firstdawn {
struct MeetingContext;
struct Tile {
    int terrain = 0; bool explored = false, visible = false;
    bool road = false, irrigation = false, mine = false, pollution = false;
    bool railroad = false, fortress = false;
    uint8_t lastSeenImprovements=0;
    int landClaim=-1;
    bool alternateRiver=false;
    uint8_t improvementFlags() const {
        return uint8_t(road | (irrigation<<1) | (mine<<2) | (pollution<<3) | (railroad<<4) | (fortress<<5));
    }
    Tile asSeen(bool reveal) const {
        Tile result=*this;
        if (!reveal && !visible) {
            result.road=lastSeenImprovements&1;result.irrigation=lastSeenImprovements&2;
            result.mine=lastSeenImprovements&4;result.pollution=lastSeenImprovements&8;
            result.railroad=lastSeenImprovements&16;result.fortress=lastSeenImprovements&32;
        }
        return result;
    }
};
using EntityId = uint64_t;
enum class GameOutcome { Ongoing, Defeat, Conquest, Retired, YearLimit, SpaceVictory, SpaceLoss };
enum class Activity { Active, Sentry, Fortified, Working, Fortifying };
enum class VoyageStage { Pickup, Crossing, Landing };
struct Voyage {
    VoyageStage stage;
    int x,y;
    std::optional<int> requestPosture{}; // Regional posture when the port signal was issued.
};
struct Unit {
    EntityId id = 0; int type = 0, x = 0, y = 0, moves = 0;
    Activity activity = Activity::Active; EntityId home = 0;
    Work work = Work::None; uint64_t workRemaining = 0; int workTerrain = -1;
    bool veteran = false;
    int fuel = 0, owner = 0;
    EntityId transport = 0;
    int settlementHeading=-1;
    int landHeading=-1;
    int landTargetX=-1,landTargetY=-1;
    int landTargetOwner=-1; // Defensive orders keep their intended city's allegiance.
    std::optional<std::pair<int,int>> goTo{};
    uint64_t rosterSlot=0;
    bool landFieldTarget=false;
    bool portTarget=false;
    std::optional<Voyage> voyage{};
    std::optional<std::pair<int,int>> navalStation{};
    bool followingReport=false;
    std::optional<std::pair<int,int>> patrolStation{};
    int patrolHeading=-1;
    std::set<int> seenBy{};
    bool returningToBase=false;
    bool fuelCharged=false; // The exhausted aircraft has paid for this turn aloft.
    uint64_t stackOrder=0; // Circular order within this owner's square; the lowest roster slot leads.
    bool triremeChecked=false;
    bool cityReserve=false;
    void clearLandDestination() { landTargetX=landTargetY=landTargetOwner=-1;landFieldTarget=portTarget=false; }
};
struct City {
    EntityId id = 0; int x = 0, y = 0; uint64_t population = 1;
    uint64_t planningSlot=UINT64_MAX;
    std::optional<uint64_t> lastSeenPopulation{};
    std::string name; bool walls = false;
    uint64_t food = 0, shields = 0;
    uint64_t foodDeficit = 0; // Magnitude of a negative store, resolved next city phase.
    std::string production;
    bool inheritedProduction = false; // Captured human queue or an ordered rival replacement palace.
    bool manualWorkers = false, celebrating = false, autoProduction = false;
    std::vector<std::pair<int,int>> workers;
    std::map<uint64_t,Specialist> specialistRoles; // Non-entertainer exceptions in the specialist roster.
    Specialist specialistAt(uint64_t index,const CityEconomy& economy) const {
        if (economy.productiveSpecialistSlots && index>=economy.productiveSpecialistSlots) return Specialist::Taxman;
        const auto found=specialistRoles.find(index);
        return found==specialistRoles.end() ? Specialist::Entertainer : found->second;
    }
    std::set<std::string> buildings;
    int owner = 0;
    std::vector<EntityId> tradeRoutes;
    std::optional<uint64_t> lastLocalTrade;
    uint64_t soldTurn = UINT64_MAX, disorderTurns = 0;
    bool hasSoldBuilding=false;
    bool technologyStolen=false;
};
struct GovernmentSurvey {
    int64_t support=0,trade=0;
};
struct CityOutput {
    GovernmentSurvey governmentSurvey;
    uint64_t food = 0, shields = 0, trade = 0, consumption = 0, foodBox = 0;
    uint64_t grossShields = 0, localTrade = 0;
    std::array<uint64_t,3> specialists{};
    uint64_t luxuries = 0, taxes = 0, science = 0;
    uint64_t corruption = 0, unhappy = 0, happy = 0, support = 0;
    std::array<HappinessStep,5> happiness{};
    std::vector<EntityId> happinessGarrison;
    std::vector<std::string> happinessBuildings;
    uint64_t militaryUnhappiness=0;
    int pollutionChance = 0;
    bool disorder = false;
    std::vector<std::pair<int,int>> worked, available;
    std::vector<uint64_t> routeIncome,displayRouteIncome;
};
struct TurnEvent {
    std::string key;
    std::vector<std::pair<std::string,std::string>> arguments;
    std::optional<std::pair<int,int>> focus{};
};
// Captor -1 is an unattributed native loss, serialized as null; owner 0 is human.
struct CivilizationLoss { int owner=0,captor=0;uint64_t turn=0;std::string reason;size_t generation=0; };
struct CivilizationReplacement {
    int owner=0,captor=0,x=0,y=0;uint64_t turn=0;
    std::string previous,civilization;
    size_t generation=0;
};
struct CivilWarSuccession {
    int parent=0,owner=0;
    uint64_t turn=0;
    std::string previous,civilization;
};
bool permanentRivalLoss(const RivalEliminationRules&,uint64_t turn,int difficulty,bool human,bool barbarian,bool hasCity);
enum class WorldActionKind { Move, Battle, FoundCity, Capture, FuelLoss, Raid, Unload, Disperse, Nuclear };
struct WorldAction {
    WorldActionKind kind=WorldActionKind::Move;
    EntityId actor=0;
    int dx=0,dy=0,x=0,y=0;
    bool visible=false;
    std::vector<Unit> before,after;
    std::vector<City> citiesBefore,citiesAfter;
    TurnEvent event;
    bool attackerWon=false;
    int battleCue=-1;
};
int cityPollutionChance(uint64_t shields,int divisor,uint64_t population,int smogAdvances,int threshold);
int pollutionRollRange(uint64_t advances,int difficulty);
struct PopulationSummary {
    uint64_t citizens = 0, workers = 0;
    std::array<uint64_t,3> specialists{};
    std::optional<uint64_t> inhabitants = 0;
};
// Counts at the scored turn. Ship population is measured in groups of ten thousand.
struct CivilizationScore {
    uint64_t citizens=0, wonders=0, pollution=0, future=0, peaceTurns=0;
    uint64_t shipPopulation=0;
    unsigned shipSuccess=0;
    uint64_t peaceBonus(const CivilizationScoreRules&) const;
    uint64_t shipBonus(const CivilizationScoreRules&) const;
    uint64_t total(const CivilizationScoreRules&) const;
};
struct ScoreCity {
    uint64_t slot;
    std::array<uint64_t,4> groups; // Happy, content, unhappy, specialists.
    std::map<uint64_t,Specialist> roles;
};
struct ScoreDetails {
    std::vector<ScoreCity> cities;
    std::vector<size_t> wonders;
};
struct SpaceshipLanding {
    int64_t year=0;
    uint64_t population=0; // Connected habitation modules, each carrying 10,000.
    unsigned success=0;
};
struct Spacecraft {
    std::map<std::pair<int,int>,int> parts;
    std::optional<int64_t> arrival, departure;
    bool launched=false;
};
struct ShipStatistics {
    std::array<int,9> connected{};
    int support=0,energy=0,fuel=0,mass=0,flightTenths=0,success=0;
};
struct SpaceArrival {
    int owner=0;
    int64_t year=0;
    bool pending=false,resumeOwners=false;
};
uint64_t civilizationRating(uint64_t points,int difficulty,const CivilizationScoreRules&);
enum class Order { Move, FoundCity, RenameCity, Skip, EndTurn, Production, AutoProduction, BuyProduction, Sentry, Fortify, Activate, Road, Irrigate, Mine, WorkTile, AutoWorkers, CycleSpecialist, CleanPollution, Research, TradeRates, Government, SellBuilding, Railroad, Fortress, Pillage, Trade, HelpWonder, Embark, Unload, Embassy, Investigate, Sabotage, StealTechnology, Bribe, Incite, Peace, ShipPart, Launch, Audience, Retire, YearLimitChoice, GoTo, AirStrike, ReturnToBase, HomeCity, Disband, Wait };
struct Command { Order order; EntityId unit = 0; int dx = 0, dy = 0; std::string name{}; EntityId city = 0; uint64_t citizen = 0; };
struct MissionOption { Order order; uint64_t price=0; bool enabled=true; bool canQuote=false; };
struct DiplomaticContact { uint64_t turn=0; bool received=false; uint64_t defer=0; };
struct EmbassyReport {
    std::string civilization,leader,government,capital;
    std::array<int,3> traits{};
    uint64_t treasury=0;
    std::optional<size_t> troops;
    std::vector<std::pair<int,bool>> relations;
    std::vector<std::string> advances;
};
struct SavedCourtView {int row=0,greeting=-1;};
struct Audience { int owner=-1; bool received=false; std::string offer{};uint64_t gold=0;int target=-1;std::optional<bool> waiveTribute{};bool diplomatVisit=false,pactDemand=false;
    // Older saved exchanges determine the outgoing advance at selection time.
    std::optional<std::string> exchangePayment{};
    int greetingVariant=0;
    bool paymentNotice() const {return exchangePayment && !exchangePayment->empty();}
    bool terms() const {
        return target>=0 || offer=="exchange" || offer=="demand_advance" || offer=="gift_advance" ||
            offer=="gift_cash" || offer=="surrender";
    }
};
bool sightContactEligible(Domain moving,Domain other,bool land,bool otherLand);

struct ProductionContext;
class Game {
public:
    explicit Game(Rules rules, Limits limits = {}) : rules_(std::move(rules)), limits_(std::move(limits)) {}
    const Rules& rules() const { return rules_; }
    void randomizeLeaders();
    int random(int max); // The spacecraft display also advances the DOS campaign random stream.
    const std::array<int,3>& leaderTraits(const CivilizationRule&) const;
    const std::string& fameId() const { return fameId_; }
    const CampaignHistory& history() const {return history_;}
    ReplayMap makeReplayMap(const ReplayStyle& style) const {return ReplayMap(*this,style,replacementSites_.region);}
    int climatePressure() const {return climatePressure_;}
    const std::array<int,12>& palaceHeights() const {return palaceHeights_;}
    const std::array<int,12>& palaceStyles() const {return palaceStyles_;}
    uint64_t palaceAwards() const { return palaceAwards_; }
    bool canExtendPalace(int section) const;
    bool extendPalace(int section,int style);
    std::optional<std::pair<int,int>> palaceSprite(int section) const;
    uint64_t turn() const { return turn_; }
    int64_t year() const { return year_; }
    uint64_t money(int owner=0) const;
    BudgetSummary budget(int owner=0,const std::array<int,3>* rates=nullptr) const;
    PurchaseQuote purchaseQuote(EntityId city) const;
    SaleQuote saleQuote(EntityId city,const std::string& building) const;
    uint64_t research(int owner=0) const;
    bool researchPhasePaused() const {return scienceResumeSlot_.has_value();}
    const std::string& scienceRecommendation() const {return scienceRecommendation_;}
    const std::string& researchTarget() const { return researchTarget_; }
    bool needsResearchChoice() const {return researchTarget_.empty() && (researchDecision_ || (!campaignTurns_ && research_));}
    const std::set<std::string>& knownTechnologies() const { return known_; }
    const std::array<int,3>& tradeRates(int owner=0) const;
    const std::string& civilization() const { return civilization_; }
    const std::string& leader() const { return leader_; }
    const std::string& tribeName() const { return tribeName_; }
    int difficulty() const { return difficulty_; }
    int competition() const { return competition_; }
    const std::vector<StartingCivilization>& participants() const { return participants_; }
    const std::vector<CivilizationLoss>& eliminations() const { return eliminations_; }
    const std::vector<CivilWarSuccession>& civilWars() const { return civilWars_; }
    bool eliminated(int owner) const;
    bool conquestReady() const;
    bool humanDefeatReady() const;
    GameOutcome outcome() const {return outcome_;}
    bool gameOver() const {return outcome_!=GameOutcome::Ongoing;}
    bool defeated() const {return outcome_==GameOutcome::Defeat;}
    const char* outcomeName() const;
    const char* endingNotice() const;
    bool awaitingYearLimitChoice() const {return !gameOver() && ((spaceArrival_ && spaceArrival_->pending) || (yearLimitTurn_ && (!continuedAfterLimit_ || deadlinePending_)));}
    bool continuedAfterYearLimit() const {return continuedAfterLimit_;}
    bool canRetire() const;
    uint64_t conquestScore() const;
    const std::optional<CivilizationScore>& recordedScore() const {return recordedScore_;}
    CivilizationScore calculateScore(ScoreDetails* details=nullptr) const;
    std::optional<uint64_t> finalScore() const;
    uint64_t peaceTurns() const {return peaceTurns_;}
    int powerRanking(int owner=0) const;
    const PowerHistory& powerHistory() const {return powerHistory_;}
    std::optional<CivilWarPlan> civilWarPlan(EntityId capital) const;
    const StartingCivilization* participant(int owner) const {
        for (const auto& player:participants_) if (player.owner==owner) return &player;
        return nullptr;
    }
    const WorldSettings& worldSettings() const { return worldSettings_; }
    const std::string& government(int owner=0) const;
    uint64_t futureTechnologies() const { return futureTechnologies_; }
    uint64_t freeAdvances() const { return freeAdvances_; }
    uint64_t anarchyTurns() const;
    bool revolutionActive() const { return revolutionActive_; }
    bool governmentChoice() const { return governmentChoice_; }
    std::vector<std::string> governmentChoices() const;
    EntityId capital() const { return capital_; }
    int mapMeridian() const {return mapMeridian_.value_or(participant(0) ? participant(0)->x : 0);}
    const std::array<uint64_t,3>& unfittedParts() const { return unfittedParts_; }
    const std::array<uint64_t,6>& spaceship() const { return spaceship_; }
    const std::optional<SpaceshipLanding>& spaceshipLanding() const {return spaceshipLanding_;}
    const Spacecraft* spacecraft(int owner=0) const;
    ShipStatistics shipStatistics(int owner=0) const;
    bool connectedPart(const Spacecraft& ship,int x,int y,int type) const;
    bool canFitShipPart(int slot) const;
    bool canLaunch() const;
    bool launched() const {const auto* ship=spacecraft();return ship && ship->launched;}
    const std::optional<SpaceArrival>& spaceArrival() const {return spaceArrival_;}
    std::optional<SpaceshipLanding> projectedLanding() const;
    bool canGovern(const std::string& id,int owner=0) const;
    int technologyEffect(const std::string& key,int owner=0) const;
    int cityEffect(const City& city,const std::string& key) const;
    uint64_t industrialShields(const City& city,uint64_t raw) const;
    bool buildingContentAvailable(const City& city,const BuildingRule& building) const;
    bool hasWonder(const std::string& id,int owner = 0) const;
    bool markedWonder(const std::string& id) const;
    int unitMovement(const Unit& unit) const;
    bool fliesSorties(const Unit& unit) const;
    bool campaignTurns() const {return campaignTurns_;}
    bool observes(int owner,int x,int y) const;
    bool seesUnit(int owner,const Unit& target) const;
    std::set<EntityId> foreignMapUnits(const std::vector<Unit>& occupants,const std::vector<City>& towns,int observer,bool reveal) const;
    uint64_t researchCost(int owner=0) const;
    int researchLamp() const;
    std::optional<uint64_t> discoveryForecast(uint64_t science) const;
    uint64_t researchAdvanceCount(int owner=0) const;
    bool knows(const std::string& id,int owner=0) const;
    enum AdvanceSource { GreatLibrary=-2, Independent=-1 };
    std::optional<int> technologySource(int owner,const std::string& id) const;
    std::optional<int> technologyOrigin(const std::string& id) const;
    bool canResearch(const std::string& id) const;
    std::vector<size_t> researchChoices() const;
    bool conquestChoice() const { return conquestOwner_ >= 0; }
    bool canTakeTechnology(const std::string& id) const;
    std::array<std::string,2> cityProductionAdvice(const City& city) const;
    bool canProduce(EntityId city, const std::string& id) const;
    bool needsProductionChoice(EntityId city) const;
    std::vector<std::string> productionChoices(EntityId city) const;
    PopulationSummary population() const;
    uint32_t seed() const { return seed_; }
    int openingBorder() const {return openingBorder_;}
    bool hasHut(int x,int y) const;
    EntityId pendingTribe() const {return pendingTribe_;}
    int barbarianOwner() const {return int(rules_.civilizations.size());}
    const std::vector<Tile>& tiles() const { return tiles_; }
    uint64_t combatLosses(int owner,int type) const {
        const auto at=combatLosses_.find({owner,type});
        return at==combatLosses_.end() ? 0 : at->second;
    }
    const std::vector<Unit>& units() const { return units_; }
    const std::vector<City>& cities() const { return cities_; }
    const Unit* unit(EntityId id) const;
    bool hasReadyUnit() const;
    bool irrigationWater(int x,int y) const;
    int pillageOwner(const Unit& unit) const;
    std::vector<std::string> settlerAdvice(const Unit&,const scrp::JsonValue&) const;
    int orderTreatyOpponent(const Unit& unit,const Command& order) const;
    std::array<uint64_t,3> tileYield(int x,int y,bool center = false,EntityId workedCity = 0, GovernmentSurvey* survey = nullptr) const;
    const TerrainResource* tileResource(int x,int y) const;
    const City* cityAt(int x, int y) const;
    std::vector<MissionOption> missionsAt(const Unit& unit,int x,int y) const;
    const std::set<int>& embassies() const { return embassies_; }
    bool grudge(int observer,int other) const;
    std::optional<EmbassyReport> embassyReport(int owner,bool overview=false) const;
    CityOutput cityOutput(EntityId id, bool economy = true) const;
    std::vector<CityOutput> reportCityOutputs() const {return cityOutputs();}
    std::vector<int64_t> reportedActiveForces(int owner=0) const;
    CityOutput inspectCityOutput(EntityId id);
    const std::vector<TurnEvent>& turnEvents() const { return turnEvents_; }
    const std::vector<WorldAction>& worldActions() const { return worldActions_; }
    bool atPeace(int first,int second) const;
    bool allied(int first,int second) const;
    bool favorsWar(int judge,int other) const;
    const Audience& audience() const { return audience_; }
    const std::map<int,DiplomaticContact>& contacts() const { return contacts_; }
    bool contactDue(int owner) const;
    bool hasContact(int first,int second) const;
    std::vector<int> audienceAdvances() const;
    int audienceTechnology() const;
    bool audienceCanNegotiate() const;
    std::vector<std::pair<std::string,std::string>> treatyChoices() const;
    bool canMeet(int owner) const;
    bool turnPending() const { return pendingTurn_.stage!=UnitPass::None; }
    uint64_t attackEstimate(const Unit& attacker,const Unit& defender) const;
    std::optional<LandMission> navalEscortRequest(const Unit& ship,std::optional<int> landingPosture) const;
    bool hasGarrison(const City& city) const;
    const Tile* tile(int x, int y) const;
    bool exploredBy(int owner,int x,int y) const;
    int wrap(int64_t x) const;
    void newGame(uint32_t seed, const std::string& civilization = {}, int difficulty = -1,
                 const std::string& leader = {}, std::optional<WorldSettings> world = std::nullopt,
                 int competition = -1,const std::string& tribeName = {},bool fromMenu = false);
    std::string customIdentity(uint32_t seed,WorldSettings world,int count) const;
    bool apply(const Command& command, std::string& message);
    const std::vector<std::pair<std::string, std::string>>& noticeArguments() const { return noticeArguments_; }
    std::string suggestedCityName(int owner=0) const;
    void cancelCityNaming(int owner=0);
    bool festivalGrowth(const City& city,uint64_t food,uint64_t consumption) const;
    scrp::JsonValue snapshot() const;
    static std::optional<int64_t> savedYear(const scrp::JsonValue& value);
    bool restore(const scrp::JsonValue& value, std::string& error);
    bool save(const scrp::SaveStore& store, const std::string& name, std::string& error,const std::vector<TurnEvent>& news={},SavedCourtView court={}) const;
    bool load(const scrp::SaveStore& store, const std::string& name, std::string& error,std::vector<TurnEvent>* news=nullptr,SavedCourtView* court=nullptr);
    bool importDosSave(const std::vector<uint8_t>& state,const std::vector<uint8_t>& map,std::string& error);
    bool scenario(const scrp::JsonValue& script, std::string& error, bool setupOnly=false);
private:
    friend class DosCampaignReader;
    Rules rules_;
    std::map<std::string,std::array<int,3>> leaderTraits_;
    Limits limits_;
    uint64_t turn_ = 0, money_ = 0, research_ = 0;
    GameOutcome outcome_=GameOutcome::Ongoing;
    std::optional<uint64_t> yearLimitTurn_;
    bool continuedAfterLimit_=false,deadlinePending_=false,deadlineResumeOwners_=false;
    uint64_t peaceTurns_=0;
    std::optional<CivilizationScore> recordedScore_;
    void recordCivilizationScore();
    std::vector<int> powerRankings_;
    PowerHistory powerHistory_;
    void refreshPowerStandings();
    bool capitalLossEligible(const City&) const;
    std::optional<uint64_t> splitCapital(const City&,int captor);
    void divideCivilWarUnits(int parent,int rebel);
    std::string researchTarget_;
    bool researchDecision_=false;
    // Normal campaigns use the whole DOS round. Isolated scenario replays can start inside its callers.
    bool campaignTurns_=false;
    std::optional<uint64_t> scienceResumeSlot_;
    std::vector<EntityId> growingDuringResearch_;
    std::string scienceRecommendation_;
    std::string rollScienceAdvice(int omitWinner=-1);
    void pauseForResearch(uint64_t nextSlot,std::vector<EntityId> grown,std::optional<std::string> advice={});
    std::string civilization_;
    std::string leader_;
    std::string tribeName_;
    int difficulty_ = 0;
    int competition_ = 1;
    std::vector<StartingCivilization> participants_;
    WorldSettings worldSettings_;
    std::set<std::string> known_;
    std::array<int,3> tradeRates_{0,4,6};
    std::string government_;
    bool revolutionActive_=false, governmentChoice_=false, overthrowDelay_=false;
    uint64_t futureTechnologies_ = 0, freeAdvances_ = 0;
    EntityId capital_ = 0;
    std::optional<int> mapMeridian_;
    std::array<uint64_t,3> unfittedParts_{};
    std::array<uint64_t,6> spaceship_{}; // Structural, propulsion, fuel, habitation, life support, solar.
    std::map<int,Spacecraft> spacecraft_;
    std::optional<SpaceArrival> spaceArrival_;
    const std::array<int,3>* nextShipFitting(const Spacecraft& ship,int slot) const;
    bool checkSpaceArrival(bool resumeOwners);
    int climatePressure_=0;
    uint64_t warmingEvents_=0;
    void advanceClimate();
    void advanceRivalWonders();
    void reviewRivalGovernment(int owner,const GovernmentSurvey& survey);
    void setRivalGovernment(int owner,const std::string& next);
    void evaluatePalaceAward();
    void publishHistorian();
    void updateResearchCatchup();
    void clearPeaceFrontier(int owner);
    std::set<size_t> huts_;
    std::set<size_t> reducedHutSites_;
    EntityId pendingTribe_=0;
    void updateHutSites(int x,int y,bool founded);
    void visitHut(EntityId unit,std::string& message);
    void moveBarbarians(std::optional<WorldSites>& sites);
    void spawnBarbarianRaids(std::optional<WorldSites>& sites);
    void movePirateShip(EntityId id,const WorldSites& sites,std::set<EntityId>& disembarked);
    void moveBarbarianLand(EntityId id,const WorldSites& sites);
    const City* nearestCityBySlot(int x,int y) const;
    uint64_t cityTreasuryShare(const City& city,uint64_t census) const;
    uint64_t raidChance(const City& city) const;
    bool canSpawnRaid(size_t members) const;
    uint64_t raidDraw(uint64_t range);
    void markRaidObservers(Unit& unit,int x,int y) const;
    void recordRaid(size_t first,int x,int y);
    void disperseRaid(const Unit& unit);
    EntityId createTribalUnit(int owner,int type,int x,int y);
    void applyFallout(int x,int y);
    bool detonate(EntityId missile,int x,int y,std::string& message);
    std::optional<SpaceshipLanding> spaceshipLanding_;
    std::set<std::string> builtWonders_;
    std::map<int,std::set<std::string>> foreignKnowledge_;
    std::map<int,std::map<std::string,int>> technologySources_;
    std::map<std::string,int> discoveryOrigins_; // -1 is unknown provenance migrated from an older save.
    std::map<int,std::set<size_t>> rivalExploration_;
    std::map<int,std::vector<LandMission>> rivalMissionRequests_;
    // Slot order breaks ties when rival settlers choose between equally distant sites.
    struct SettlementSite {
        enum State { Unused, Cleared, Active } state=Unused;
        int x=0,y=0;
    };
    std::map<int,std::vector<SettlementSite>> settlementSites_;
    std::shared_ptr<const LandSectors> landSectors_;
    mutable std::shared_ptr<const std::vector<size_t>> councilRegions_;
    const std::vector<size_t>& councilRegions() const;
    LandRouteField landRouteField_;
    std::map<int,std::set<std::string>> startingKnowledge_;
    std::map<int,uint64_t> foreignTreasuries_;
    struct ResearchState { uint64_t progress=0, future=0; };
    std::map<int,ResearchState> foreignResearch_;
    // DOS records a discovery count without identifying every turn-zero grant.
    std::map<int,int> dosResearchAdjustment_;
    std::map<std::pair<int,int>,int> dosForceAdjustment_;
    std::optional<int> dosTribeFlags_;
    bool barbarianSlotActive_=true;
    std::optional<std::array<uint64_t,8>> dosTroopCensus_;
    std::optional<std::array<uint64_t,8>> dosMilitaryPower_;
    struct EconomyState { std::string government; std::array<int,3> rates; bool unrest=false; };
    // Missing entries use JSON starting policies, never the human's current state.
    std::map<int,EconomyState> foreignEconomies_;
    int conquestOwner_ = -1;
    std::set<int> embassies_;
    std::map<std::pair<int,int>,bool> peaceTreaties_; // True when the native alliance bit accompanies peace.
    std::map<int,DiplomaticContact> contacts_;
    // DOS can retain a different contact or treaty on the rival's side of the table.
    std::map<int,int> dosRivalTreaties_;
    struct PairContact {bool recent=true;};
    std::map<std::pair<int,int>,PairContact> pairContacts_;
    int fitRivalShip(int owner,int kind,int& success);
    void buildRivalShip(City& city,uint64_t cost,int kind);
    std::set<int> nuclearWarnings_;
    // A ruler can plan a surprise attack while the human still considers the treaty valid.
    std::map<int,bool> surpriseAttacks_;
    struct Hostility {bool battle=false,grudge=false;};
    std::map<std::pair<int,int>,Hostility> hostilities_;
    bool seekWarSupport(int owner);
    int64_t militaryPower(int owner) const;
    void launchRivalMissile(const Unit& missile);
    void meetRivals(int first,int second);
    void reviewContacts(int owner);
    int exchangeAdvance(int recipient,int donor,bool weighted=false) const;
    void setRivalAccord(int first,int second,bool peace);
    bool campaignCouncil() const {return campaignTurns_ && rules_.rivalCouncil.enabled;}
    bool improvedRivalRoutes() const {return dosTribeFlags_ ? rules_.dosImprovedRivalRoutes : rules_.improvedRivalRoutes;}
    Audience audience_;
    std::vector<CivilizationLoss> eliminations_;
    std::vector<CivilizationReplacement> replacements_;
    std::vector<CivilWarSuccession> civilWars_;
    size_t generation(int owner) const;
    const CivilWarSuccession* succession(int owner,size_t generation) const;
    bool withinGeneration(int owner,size_t generation,uint64_t turn) const;
    bool replacementVariantUsed(int owner,size_t generation,const std::string& identity) const;
    void clearRivalSlot(int owner);
    void readCivilWars(const scrp::JsonValue&);
    WorldSites replacementSites_;
    struct DosRegionPlan {
        int posture=0;
        int64_t defense=0,attack=0,cities=0;
    };
    // DOS indexes these remembered assessments by physical player slot and continent rank.
    std::optional<std::array<std::array<DosRegionPlan,16>,8>> dosRegionPlans_;
    void refreshDosRegionPlans(int owner);
    void writeReplacementState(scrp::JsonValue&) const;
    void readReplacementState(const scrp::JsonValue&);
    struct PendingElimination { int owner=0,captor=0; } pendingElimination_;
    void checkRivalLoss(int owner,int captor);
    void finishConquestRound();
    void checkRetirementDate();
    void advanceCalendar();
    EntityId sightProbe_=0;
    // The separate settler and military passes also identify queues in older saves.
    enum class UnitPass { None=0, Settlers=1, Military=2, Roster=3, SeaTransport, Passenger, Warship, Aircraft };
    enum class RoundPart { Legacy, AfterInput, BeforeInput };
    struct PendingTurn {
        UnitPass stage=UnitPass::None;
        RoundPart part=RoundPart::Legacy;
        int owner=-1; // Older paused saves already processed every owner's cities.
        std::vector<EntityId> order;
        size_t cursor=0;
        bool started=false;
        bool threat=false;
        std::set<size_t> visited;
        std::map<std::pair<int,size_t>,int> postures;
    } pendingTurn_;
    uint64_t randomCounter_ = 0;
    int researchCatchup_ = 0;
    int64_t year_ = -4000;
    std::set<std::string> allocatedNameSlots_;
    std::pair<std::string,std::string> nextCityName(const std::string& nation) const;
    std::string namingNation(int owner) const;
    EntityId nextId_ = 1;
    uint32_t seed_ = 1;
    std::string fameId_;
    CampaignHistory history_;
    std::set<std::string> producedTypes_;
    HistoryEvent historicalEvent(HistoryKind kind,int owner,const std::string& detail={}) const;
    void recordCity(HistoryKind kind,const City& city);
    void recordCensus();
    static std::optional<uint64_t> populationWithCity(uint64_t total,uint64_t size,uint64_t step);
    scrp::JsonValue writeHistory() const;
    void readHistory(const scrp::JsonValue& root);
    uint64_t palaceAwards_=0,roundTreasury_=0;
    std::map<int,uint64_t> populationCensus_;
    static constexpr std::array<int,12> initialPalace_{{-1,-1,-1,0,0,0,-1,-1,-1,0,0,0}};
    std::array<int,12> palaceHeights_=initialPalace_,palaceStyles_{};
    int openingBorder_=0;
    uint64_t nextHistorianTurn_=0;
    std::vector<Tile> tiles_;
    std::vector<Unit> units_;
    std::vector<City> cities_;
    std::vector<std::pair<std::string, std::string>> noticeArguments_;
    std::vector<TurnEvent> turnEvents_;
    std::vector<WorldAction> worldActions_; // Transient presentation of the last committed turn segment.
    std::vector<CityOutput> cityOutputs(bool economy = true,const std::array<int,3>* humanRates=nullptr,EntityId only=0,
                                        bool rankVacancies=false) const;
    void assignGrowthWorker(City& city);
    uint64_t tradeCorruption(const City& city,uint64_t gross,bool local=false) const;
    std::map<EntityId,uint64_t> localCityTrade() const;
    std::map<EntityId,uint64_t> cachedCityTrade() const;
    int mapDistance(int x1,int y1,int x2,int y2) const;
    bool sameTradeRegion(const City& home,const City& destination,bool payment) const;
    bool fieldMission(const Command& command,std::string& message);
    bool caravanDelivery(const Unit& caravan,City& destination,std::string& message);
    void advanceCities(int owner);
    void advanceRivalBudget(int owner,bool disorder,bool balanced);
    void payCityFinances(City& city,const CityOutput& output);
    void fundRivalDisorderProduction(City& city);
    void capDosTurnTreasury(int owner);
    void collectRivalResearch(const City& city,uint64_t science);
    bool advanceRivalProduction(City& city); // True when a completed founder abandons the city.
    ProductionContext productionContext(const City& city) const;
    bool chooseCityProduction(City& city);
    void createProducedUnit(const City& city,int type);
    uint64_t freeUnitSlot(int owner,const Unit* releasing=nullptr) const;
    void addUnit(Unit unit);
    void enterStack(Unit& unit,int x,int y);
    std::vector<Unit*> ridersInOrder(Unit& ship);
    const Unit* stackHeadAt(int x,int y) const;
    uint64_t cityFoodBox(const City& city) const;
    uint64_t rivalCityCost(uint64_t base, int percent) const;
    bool resolveCityFood(City& city); // False when starvation removes this city.
    const WorldSites& turnSites(std::optional<WorldSites>& cache) const;
    void advanceOwnerUnits(std::optional<WorldSites>& sites);
    UnitPass unitPass(const Unit& unit) const;
    bool canActInRoster(const Unit& unit,UnitPass kind) const;
    void advanceRivalSettler(Unit& unit,const WorldSites& sites);
    Work rivalEngineeringOrder(const Unit& unit,const City& nearest,int64_t distance,const WorldSites& sites,int& direction);
    int rivalPosture(const Unit& unit,const WorldSites& sites);
    int regionalPosture(int owner,size_t region,const WorldSites& sites);
    bool rivalTransport(const Unit& unit) const;
    int transportRole(const Unit& unit) const;
    std::vector<size_t> choosePickupPort(Unit& ship,const WorldSites& sites);
    std::vector<size_t> coastalRoute(const Unit& ship,const WorldSites& sites,int cargoRoles,bool patrol);
    void advanceRivalTransport(Unit& ship,const WorldSites& sites);
    void advancePortReinforcement(Unit& unit,const WorldSites& sites);
    void landPassenger(Unit& unit);
    bool rivalWarship(const Unit& unit) const;
    void signalNavalEscort(const Unit& ship,const WorldSites& sites,bool landing);
    void assignNavalStation(Unit& vessel,std::vector<LandMission>& missions,uint64_t base,int region);
    void advanceWarship(EntityId id,const WorldSites& sites);
    int localPatrolDirection(const Unit& ship);
    bool airbaseAt(int owner,int x,int y) const;
    bool airTarget(const Unit& plane,int x,int y) const;
    Unit* editableUnit(EntityId id);
    bool flyAirRoute(EntityId id,const std::vector<size_t>& route,std::string& message);
    bool flyAirStrike(EntityId id,int x,int y,std::string& message);
    bool returnToBase(EntityId id,std::string& message);
    void advanceAircraft(EntityId id);
    void serviceAircraft(int owner);
    bool consumeFlightFuel(Unit& plane);
    void finishUnitMovement(EntityId id,std::string& message);
    bool oceanProbe(int x,int y) const;
    int64_t navalAttackValue(const Unit& ship,int x,int y,bool offshore) const;
    std::vector<size_t> navalRoute(const Unit& ship,bool intercept,std::optional<size_t> station={}) const;
    void advanceRivalLandUnit(Unit& unit,const WorldSites& sites,bool freeRail);
    void assignRivalMissions(int owner,std::optional<WorldSites>& sites);
    void recordSettlementSite(int owner,int x,int y);
    void clearSettlementSites(int owner,int x,int y,int radius);
    std::map<size_t,int> citySiteInfluence(const WorldSites& sites) const;
    std::vector<int> settlementNeighborhood(const WorldSites& sites,const std::map<size_t,int>& influence,int x,int y) const;
    void requestDefense(int owner,int x,int y,int priority,EntityId city=0);
    void forgetGarrisonRequest(const City& city);
    bool validLandDestination(const Unit& unit) const;
    int classicRouteDirection(Unit& unit,int gx,int gy,int posture);
    int rivalRouteDirection(Unit& unit,int posture,bool freeRail,std::vector<size_t>& path);
    int pathDirection(const Unit& unit,size_t next) const;
    std::vector<size_t> travelPath(const Unit& unit,int x,int y,int posture,bool freeRail=false) const;
    bool obeysLandControl(const Unit& unit) const;
    bool controlBlocks(const Unit& unit,int x,int y,std::array<EntityId,2>* encountered=nullptr) const;
    bool probeLandControl(const Unit& unit,int x,int y);
    bool produceRivalCivilian(City& city,int type);
    void advanceRivalEnvoy(EntityId id);
    void resolveRivalDiplomatArrival(const Unit& unit);
    int travelCost(const Unit& unit,const Tile& from,const Tile& to,bool goTo) const;
    bool followGoTo(EntityId unit,std::string& message);
    void advanceGoTo();
    bool rivalRouteStep(const Unit& unit,int direction,int posture,bool checkControl=true) const;
    int64_t rivalAttackBonus(const Unit& unit,const Unit& enemy,int posture) const;
    void continueTurn(RoundPart part=RoundPart::AfterInput);
    void finishHumanTurn(RoundPart part);
    void runOwnerSlots(int first,int end,int humanSlot,RoundPart part,std::optional<WorldSites>& sites);
    void finishRivalUnit();
    bool requestSightContact(const Unit& moving);
    void resumeContact();
    uint64_t defenderScore(const Unit& unit,const Tile& tile) const;
    const Unit* stackDefender(const std::vector<const Unit*>& stack,const Tile& ground) const;
    const Unit* strongestDefender(const Unit& attacker,int x,int y) const;
    bool moveWithReplay(EntityId unit,int dx,int dy,std::string& message,const std::string& confirmation={});
    std::vector<Unit> moveObservers(const Unit& mover,int x,int y) const;
    void recordMove(WorldAction& action,const std::vector<Unit>& before) const;
    bool ridesWith(const Unit& passenger,const Unit& ship) const;
    bool diplomaticAudience(const Command& command,std::string& message);
    bool peaceResponse(const Command& command,std::string& message);
    MeetingContext meetingContext(int owner) const;
    void prepareMeeting(bool exchanges=true,bool checkAllies=true);
    bool offerConcession(int owner,int first);
    bool changeGovernment(const Command& command,std::string& message);
    bool avoidsAnarchy() const;
    void advanceGovernment();
    bool foundCity(EntityId unit,const std::string& name,std::string& message,bool tribe=false);
    void advanceResearch();
    void advanceWork(bool legacy);
    void advanceUnits();
    void clampMovement();
    void discover(const std::string& id,int owner=0,int source=Independent,bool announcement=false,bool exchange=false);
    bool replacementKnowledgeEligible(const std::string& id) const;
    void borrowReplacementKnowledge(int owner);
    void refreshProduction();
    void completeBuilding(City& city,const BuildingRule& building,bool raffle=false);
    void advanceCityEnvironment(City& city,const CityOutput& output);
    void clearGovernmentGrudges(int owner);
    bool specialOrder(const Command& command,std::string& message);
    bool moveUnit(const Command& command,std::string& message,bool automated=false,bool* attackerWon=nullptr);
    bool attackUnit(EntityId attacker,int x,int y,std::string& message,bool* attackerWon=nullptr);
    void convertUnit(const Unit& old,int owner,EntityId home);
    bool revoltCity(City& city,int owner,EntityId envoy,std::string& message);
    bool occupyCity(EntityId unit,EntityId city,int cost,std::string& message,std::optional<int> rebelOwner=std::nullopt);
    void advanceDisasters();
    void cityDisaster(City& city,int kind);
    void destroyCity(EntityId city);
    void removeUnits(std::set<EntityId> lost,bool reportBattle=false);
    std::map<std::pair<int,int>,uint64_t> combatLosses_;
    bool sameContinent(const City& a,const City& b) const;
    bool worldKnows(const std::string& id) const;
    void workStep(Unit& unit,bool recordEvent = true);
    void cancelWork(Unit& unit);
    void finishFortification(Unit& unit);
    void improveCityTile(int x,int y);
    bool workable(const City& city,int x,int y) const;
    void normalizeWorkers();
    WorkRule workRule(Work kind, int terrain) const;
    bool obsoleteWork(const Unit& unit) const;
    bool canContinueRoad(const Unit& unit) const;
    bool canRetargetWork(const Unit& unit) const;
    std::vector<size_t> offeredResearch() const;
    std::string workTechnology(Work kind,int terrain) const;
    void updateVision();
    void scanCoast(EntityId mover,bool activeScan);
    void resolveNavalReport(int owner,int x,int y);
    void revealVision(int owner,int x,int y,int radius,bool waterOuter=false);
    void revealUnitVision(const Unit& unit);
    void revealCell(int owner,int x,int y);
    bool unitObserves(const Unit& unit,int x,int y) const;
};
} // namespace firstdawn
