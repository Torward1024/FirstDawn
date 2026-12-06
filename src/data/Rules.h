#pragma once
#include "scrp/Json.h"
#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <array>
#include <map>
#include <optional>
#include <set>

namespace firstdawn {
enum class Work { None, Road, Irrigation, Mine, Pollution, Railroad, Fortress };
using Effects = std::map<std::string,int>;
int effect(const Effects& effects,const std::string& name);
enum class Specialist { Entertainer, Taxman, Scientist };
const char* specialistName(Specialist specialist);
int specialistKind(const std::string& name);
struct SpecialistRule {
    uint64_t minimumPopulation = 0;
    std::array<uint64_t,3> yield{}; // luxuries, taxes, science
};
const char* workName(Work work);
Work workKind(const std::string& name);
struct WorkRule {
    uint64_t turns = 0, bonus = 0;
    int result = -1; // -1 keeps the terrain; zero turns disables this work.
};
struct TerrainResource {
    std::string id;
    std::array<uint64_t,3> yield{};
};
struct ResourcePattern {
    int block=4, columnStep=13, rowStep=11, polarRows=2;
};
struct CelebrationRule {
    int minimumPopulation=0;
    std::map<std::string,int> tradeBonus;
    bool qualifies(const std::string& government,uint64_t population,uint64_t happy,uint64_t unhappy) const;
};
struct TerrainRule {
    std::string id, name;
    int movement = 1;
    bool land = true;
    int color[3]{};
    int defensePercent = 100;
    std::array<int,3> shieldPattern{}; // x multiplier, y multiplier, required mask.
    uint64_t yield[3]{}; // food, shields, trade
    std::optional<TerrainResource> resource;
    bool shieldMaskExcludes=false;
    bool shieldAt(int x,int y) const;
    std::array<WorkRule,3> work{}; // road, irrigation, mine
};
struct ProductionRule {
    std::string id, name;
    uint64_t cost = 1;
    std::vector<std::string> required;
    std::string obsolete;
};
struct TechnologyRule {
    std::string id, name;
    std::vector<std::string> required;
    Effects effects;
    bool repeatable = false;
    std::vector<std::string> removesBuildings;
};
struct StartingBonusRules {
    bool enabled=false;
    std::array<int,2> distances{};
    std::array<int,4> distanceScores{};
    int riverMinimum=2, riverScore=2, grassMinimum=3, grassScore=1;
    int areaDivisor=50, settlerThreshold=3, settlerCompensation=3, randomMultiplier=4;
    std::vector<int> areaScores;
    std::map<std::string,int> personalities;
    std::map<std::string,std::array<int,2>> advanceWeights;
};
struct ResearchRules {
    uint64_t minimumCost = 12, perAdvanceCost = 6;
    uint64_t bonusTechnologies = 0;
    std::vector<std::string> starting;
    int difficulty = 0, earlyFloor = 11;
    uint64_t initialCount = 1;
    std::vector<int> offerOrder;
    uint64_t offerPeriod = 3, protectedChoices = 2;
    int offerMinimumDifficulty = 1;
};
struct RivalResearchRules {
    bool enabled=false;
    std::array<int,5> costFactors{{14,13,12,11,10}};
    int randomMultiplier=4, suppressionDifficulty=0, suppressionRange=2;
    std::map<std::string,int> personalities;
    std::map<std::string,std::array<int,2>> advanceWeights;
    std::vector<std::string> excluded;
};
struct CivilizationRule {
    std::string id, name, leader;
    std::array<int,3> traits{}; // Aggression, expansion and interest in science.
    std::vector<std::string> cityNames, starting;
};
struct BuildingRule : ProductionRule {
    bool enabled = true;
    bool contentRequiresKnowledge = false, prereqsRequireKnowledge = false;
    uint64_t upkeep = 0;
    int foodRetention = 0, scienceBonus = 0;
    bool walls = false;
    Effects effects;
    std::string category = "building", scope = "city", location = "any", exclusiveGroup;
    std::vector<std::string> requiredBuildings, requiredWonders, blockingBuildings;
};
struct GovernmentRule {
    std::string id,name;
    std::vector<std::string> required;
    Effects effects;
};
enum class Domain { Land, Sea, Air };
struct UnitRule : ProductionRule {
    int movement = 3, sight = 1;
    bool foundCity = false;
    uint64_t populationCost = 0, foodSupport = 0;
    uint64_t workPerTurn = 0;
    Domain domain = Domain::Land;
    int attack = 0, defense = 1, fuel = 0, capacity = 0;
    std::string ability = "none";
    std::vector<std::string> requiredWonders;
    bool militarySupport = true, ignoresWalls = false, submarine = false, carrier = false, trireme = false;
    bool interceptsAir = false, attackExhaustsMovement = false, canPillage = false, extendedLookout = false;
};
struct CombatRules {
    int movementCost = 3, promotionPercent = 50;
    std::array<int,5> humanAttackPercent{200,100,100,100,100};
    std::array<int,5> enemyAttackPercent{50,50,100,100,100};
    bool stackLoss = true;
};
struct CaptureRules {
    uint64_t populationLoss = 1, goldMultiplyThreshold = 32000;
    std::vector<std::vector<std::string>> buildingSurvivalGroups;
};
struct ImprovementRules {
    std::vector<Work> terrainChangeWork;
    std::vector<Work> pillagePriority;
    WorkRule pollutionCleanup;
    WorkRule railroad, fortress;
    std::string bridgeTechnology, railroadTechnology, fortressTechnology;
    int railroadBonus = 50;
    uint64_t pollutionYieldDivisor = 2;
    int roadMovement = 1;
    bool cityRoad = true, citiesSupplyWater = false, roadAutoRailroad = true;
    std::vector<int> cityIrrigation, waterTerrains, selfWaterTerrains, bridgeTerrains;
    std::vector<std::pair<int,int>> waterOffsets;
};
struct CityEconomy {
    std::array<int,3> tradeRates{0,4,6}; // Luxury, tax, science tenths.
    std::array<SpecialistRule,3> specialists;
    std::array<Specialist,3> specialistCycle{};
    uint64_t productiveSpecialistSlots = 0; // Zero allows every specialist to produce.
    uint64_t populationPerStep = 0;
    uint64_t foodPerCitizen = 2, foodBoxBase = 10, foodBoxPerCitizen = 10;
    uint64_t centerMinimum[3]{2,1,1};
    uint64_t despotismThreshold = 3;
    int priority[3]{100,10,1};
    std::vector<std::pair<int,int>> radius;
    std::string defaultProduction;
    std::vector<std::string> foundingDefenders;
    uint64_t settlerJoinLimit=10;
    std::vector<std::pair<int,int>> workerScan;
    std::array<int,3> scarcityWeights{};
    std::set<std::string> celebrationGrowth;
    std::vector<std::string> nationNameOrder,overflowNames;
};
struct WorldSettings {
    int landMass=1, temperature=1, climate=1, age=1;
    int width=0, height=0;
    bool earth=false;
    bool valid() const {
        return landMass>=0 && landMass<3 && temperature>=0 && temperature<3 &&
               climate>=0 && climate<3 && age>=0 && age<3 && width>=0 && height>=0 &&
               ((width==0)==(height==0));
    }
};
struct WorldSize { std::string id, name; int width=0, height=0; };
struct WorldStartRules {
    int rankedLandRegions=14;
    int polarPatches=20, scoreBorder=2, marginX=8, marginY=8;
    int minimumQuality=12, qualityRelaxation=32, minimumSites=32, sitesRelaxation=64;
    int searchAttempts=4096, shieldBonus=2, centerPenalty=16;
    int scoreOffset=120, scoreDivisor=8, scoreMinimum=1, scoreMaximum=15;
    int qualityDivisor=2, qualityBase=8;
    std::vector<std::array<int,2>> terrainScores;
    std::vector<int> eligibleTerrain;
    std::vector<std::array<int,3>> neighborhood;
};
struct CompetitionRules {
    int defaultCount=1, minimumDistance=10, distanceRelaxation=64, rivalAttempts=2000;
    std::vector<int> choices;
    std::vector<std::array<std::string,2>> slots;
    int slot(const std::string& id) const {
        for (size_t i=0;i<slots.size();++i) if (slots[i][0]==id || slots[i][1]==id) return int(i)+1;
        return 0;
    }
};
struct RivalOpeningRules {
    bool enabled=false;
    int minimumQuality=8, distanceThreshold=15, nearbyQuality=8, earthFirstTurnQuality=15;
    std::vector<std::pair<int,int>> directions{{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
    std::vector<std::pair<int,int>> excludedOffsets, nearbyOffsets;
};
struct RivalExpansionRules {
    bool enabled=false;
    int lookahead=4, sector=4, turnPenalty=2;
    int emptySectorBonus=8, unseenBonus=2, foodWeight=1, occupiedPenalty=2, stackLimit=2;
};
struct RivalEngineeringRules {
    bool enabled=false;
    int radius=2, searchDistance=1, smallCityTerrain=-1, minimumPopulation=3;
    std::string terrainTechnology;
    std::vector<int> earlyTerrains, advancedTerrains, farmRoadTerrains, cityRoadTerrains;
};
struct LandNavigationRules {
    int radius=7, queueBudget=225, costLimit=99;
    int roadCost=1, stepCost=3, stackWeight=4;
    int sectorSize=4, sectorLinkBudget=20, sectorEntryBudget=18;
};
struct RivalMissionRules {
    bool enabled=false;
    int taskLimit=32,unitDivisor=8,minimumBase=3,maximumBase=99;
    int assaultPriority=5,walledPriority=3,cityPeriod=4,hiddenTurns=200;
    int ownDefensePriority=4,foreignDefensePriority=2,reinforcementPriority=2;
    int escortDistance=0,escortPriority=0,loneCityPriority=0;
    int settlementSiteLimit=16,settlementSitePriority=0,settlementClearRadius=4;
    int scoreLimit=9999,distanceFactor=4,routeDistanceWeight=4,routeTurnWeight=1;
};
struct RivalTransportRules {
    bool enabled=false;
    int portDefense=16, portPenalty=16, attackDivisor=4, portLoad=3;
    int priority=2, expeditionPriority=4, requestRange=3;
    int minimumArea=5, polarMargin=2, foreignCityPeriod=8, friendlyCityDistance=8;
    int garrisonPopulationStep=5, landingStackLimit=2;
};
struct RivalFleetRules {
    bool enabled=false;
    int passagePriority=3, landingPriority=5, signalMoves=3, interceptionTurns=1;
};
struct NavalPatrolRules {
    bool enabled=false;
    int firstRadius=2, lastRadius=23, polarMargin=3;
};
struct CoastalSightRules {
    bool enabled = false;
    int reportPriority = 2;
    std::optional<uint64_t> stackVisitLimit=10;
    std::vector<std::pair<int,int>> outerRing;
};
struct AirCampaignRules {
    bool rivalSorties=false;
    int fighterReturnDivisor=2, bomberReturnFuel=1;
    bool recall(bool interceptor,int moves,int allowance,int fuel) const {
        return interceptor ? moves<=3*((allowance/3)/fighterReturnDivisor) : fuel<=bomberReturnFuel;
    }
};
struct RivalLandRules : RivalExpansionRules {
    LandNavigationRules navigation;
    int randomBound=5, terrainDefenseUnit=50, terrainDefenseWeight=4;
    int unseenRandomBound=3, attackMovementWeight=2, defenseTerrainPenalty=1;
    int attackStackWeight=4, defenseStackWeight=2;
    int garrisonDivisor=4, threatDivisor=3, palaceReduction=1, peacefulIncrease=1;
};
struct RivalAttackRules {
    bool enabled=false;
    int minimumMoves=2, estimateScale=8, costUnit=10, threshold=6;
    int favorableWeight=4, unfavorablePenalty=999, cityMultiplier=3;
    int offensiveMultiplier=3, overwhelmingMultiplier=2, forceRatio=2;
};
struct RivalOccupationRules {
    bool enabled=false;
    int emptyCityScore=999;
};
struct RivalEliminationRules {
    bool enabled=false;
    int lastRespawnBase=350,difficultyStep=50;
};
struct ReplacementKnowledgeRules {
    bool enabled=false;
    int randomRange=2,winningValue=0;
    uint64_t initialCount=0;
};
struct ReplacementSearchRules {
    bool enabled=false;
    int turnRelaxation=16;
    int64_t emptyContinentAfterYear=0;
    uint64_t money=0;
};
struct CivilizationLifecycleRules {
    bool nonMilitaryLoss=false,humanDefeat=false;
};
struct ConquestVictoryRules {
    bool enabled=false;
    int baseScore=0, pointsPerOpponent=0, pointsPerTurn=0;
    uint64_t score(uint64_t completedTurns, int startingOpponents) const;
};
struct RetirementRules {
    bool voluntary=false, yearLimit=false;
    int baseYear=0, difficultyStep=0, noticeYears=0;
    int finalYear(int difficulty) const {return baseYear-difficulty*difficultyStep;}
};
struct CivilizationScoreRules {
    bool enabled=false;
    int luxuryRate=4, wonderPoints=20, pollutionPenalty=10, futurePoints=5;
    int peacePoints=3, peaceCap=100, shipDivisor=2, ratingDivisor=50;
};
struct PowerStandingRules {
    bool enabled=false;
    uint64_t moneyDivisor=32,populationWeight=8,advanceWeight=1,unitCostDivisor=10;
    int costReduction=20,minimumDifficulty=2,fromYear=0;
    int turnsPerSample=4, graphSamples=150, graphDivisor=8;
};
struct CivilWarPlanningRules {
    int minimumCities=5,regionBalanceMultiplier=2,transferNumerator=9;
    int denominatorBase=3,populationAdjustment=0,minimumDistance=1;
};
struct CivilWarRules {
    bool enabled=false;
    int treasuryDivisor=2, unconditionalPairSlot=7, contactLead=8;
    std::array<int,3> initialRates{2,4,4};
};
struct CityGrowthRules {
    bool enabled=false;
    std::array<int,5> rivalFoodBoxPercent{};
};
struct RivalProductionRules {
    bool enabled=false;
    std::array<int,5> costPercent{};
    int disorderTreasuryDivisor=0, purchaseGoldPerShield=0;
};
struct BuildingPreference {
    std::string formula="constant";
    int base=99, divisor=1, multiplier=1, strategic=0;
    int disorder=99;
};
struct RivalSelectionRules {
    bool enabled=false;
    int strategy=0, ceiling=999, unitWeight=16, costUnit=10, costBias=2;
    int movementUnit=3, movementBias=1, queuedWeight=2, defenderPopulation=4;
    int settlerWeight=6, granarySettlerWeight=4, personalityBase=3;
    int economicWeight=10, otherWeight=20, barracksDivisor=4;
    int armyThreshold=120, armyMultiplier=4, peacefulMultiplier=2;
    int wallsCapitalBonus=4, aqueductThreshold=10;
    int granaryShieldThreshold=3, granaryHighScore=4, granaryLowScore=8, lastCitizenDifficulty=1;
    std::string emergencyUnit;
    std::vector<std::string> earlyGovernments;
    std::map<std::string,int> roles, personalities;
    std::map<std::string,BuildingPreference> buildings;
};
struct RivalStrategyRules {
    bool enabled=false;
    std::string technology;
    int defenseRatio=4, humanThreatRatio=2, forceAreaWeight=2, citySiteWeight=6, siteReserve=2;
    int navalMinimumDefense=8, warshipWeight=2, strategicWarshipWeight=4, transportWeight=3, transportDivisor=2;
    std::vector<std::string> excludedUnits;
};
struct ExtendedSelectionRules {
    bool enabled=false;
    std::string fighter,bomber,diplomat,caravan;
    int minimumDefense=8,airWeight=2,fighterRatio=2,defaultScore=99;
    int tradeDivisor=2,routeLimit=3,routePenalty=2,caravanBase=10,caravanMinimum=3;
    int diplomatOffset=10,diplomatMinimum=5,diplomatMaximum=10,diplomatMinimumCities=2;
    std::vector<std::vector<std::string>> knowledgeGroups;
};
struct WorldGenerationRules {
    bool native=false;
    WorldSettings defaults;
    int referenceWidth=80, referenceHeight=50, walkLength=64;
    int seedMarginX=4, seedMarginY=8, walkBorder=2, coastBorder=2;
    std::array<int,3> landBudget{}, temperatureAdjustment{}, rainfallDecay{}, erosionSteps{};
    int latitudeJitter=8, latitudeOrigin=29, latitudeBand=6, rainEquator=25;
    int westRainLatitude=12, westRainClimate=4, eastRainDivisor=2, mountainRainLoss=3;
    int wetLatitude=10, wetRainReset=-2, riverAttempts=256, riverMinimumLength=5;
    int riverBase=6, riverSettingMultiplier=2;
    std::array<int,8> latitudeTerrain{};
    std::map<int,int> erosion;
    WorldStartRules start;
};
struct PurchaseRules {
    bool enabled=false, blockUnitsInDisorder=true;
    int unitLinear=2, unitDivisor=20, building=2, wonder=4, spaceship=4, empty=2;
};
struct BuildingSaleRules {
    bool enabled=false, oncePerTurn=true;
    int refundPercent=100;
    std::set<std::string> categories;
};
struct FinancePolicy {
    bool initialEnabled=false, rivalRatesEnabled=false;
    std::array<uint64_t,5> humanMoney{};
    std::array<int,3> humanRates{0,5,5};
    uint64_t rivalMoney=0, treasuryReserve=100;
    int initialLuxury=1, initialScience=3, luxuryMaximum=4, calmLuxuryFloor=2;
    int calmPeriod=4, balancedCitySize=5, scienceDivisor=2, wealthScienceBonus=1;
    std::string stopTechnology;
    std::map<std::string,int> scienceBias;
};
struct RivalCouncilRules {
    int surpriseRange=3;
    bool enabled=false;
    int reviewPeriod=4,contactPeriod=16,warRatio=4,earlyExchange=6,envoyDistance=3;
    int interventionPeriod=32,interventionSpacing=4;
    int missileReserve=1,missileCitySize=5,missileRange=16,missileScore=10,missileLimit=4,missileQueueLimit=2;
};
struct DiplomacyRules {
    bool enabled=false;
    uint64_t contactInterval=16;
};
struct GovernmentTransitionRules {
    bool enabled=false;
    int period=4;
    std::string anarchy="anarchy";
};
struct PeaceMeetingRules {
    bool enabled=false;
    int firstDivisor=4, priceDivisor=32, priceUnit=50, maximumSteps=20;
    int normalMercy=2, chieftainMercy=4, powerRatio=3;
    uint64_t treatyDelay=16;
    std::set<std::string> senate;
};
struct SpecialMissionRules {
    int domesticDistance=10, routeLimit=3, deliveryDistanceBonus=10, deliveryDivisor=24;
    int domesticDivisor=16, foreignDivisor=8, routeRounding=4;
    int bribeBase=750, revoltBase=1000, palaceDistanceCap=16, sabotageRolls=99;
    std::vector<std::string> sabotageTargets;
    std::vector<std::string> deliveryReductions;
    std::vector<std::string> goods;
};
struct DisasterRules {
    std::vector<std::string> demands;
    int firstTurn=51,citySlots=128,minimumSize=5;
    std::vector<std::string> outcomes;
};
struct ClimateRules {
    int pollutionWeight=2,previousWarmingWeight=4,warning=12,minimumPollution=7,threshold=16,coastalNeighbors=7;
    int falloutRange=3;
    std::map<std::string,std::array<std::string,2>> terrainChanges;
};
struct HutRules {
    bool enabled=false;
    int gold=50,minimumDistance=4,lastScrollYear=1000,minimumQuality=5,siteInfluenceRadius=3;
    std::array<std::string,2> mercenaries{"cavalry","legion"};
    int leaderRansom=100;
};
struct CampaignDifficultyRules {
    int frontierQuality=9,frontierDistanceScore=14,discoveryMessageChance=3;
    int historianStart=80,historianStartRange=50,historianInterval=20,historianIntervalRange=40;
    std::string discoveryMessageAdvance;
    int citySlots=128,populationDivisor=100,treasuryDivisor=3,palaceFactor=7,peaceRadius=2;
    int specialWonder=-1,excludedForceUnit=-1,governmentPeriod=8,communistCityThreshold=10,shortfallWeight=5;
    std::string marketplace;
    std::array<int,2> abroadPenalties{};
    std::array<std::string,4> governments{};
    std::string specialAdvance;
    std::vector<std::pair<int,int>> wonderDraws;
};
struct BarbarianRaidRules {
    int sackAttack=2;
    bool enabled=false;
    int firstTurn[5]{150,120,90,60,30};
    int period=8, crewInterval=150, polarMargin=3, minimumSea=16, landingDistance=8;
    int citySlots=128, radius=6, attempts=99, minimumDistance=6;
    int minimumFighters=2, maximumFighters=99, targetBase=50;
    int ship[2]{}, marine[2]{}, early[2]{}, late[2]{}, leader=0;
    std::string nativeUnrest,guerrillas,knights,stopPirates;
};
struct Rules {
    ResourcePattern resourcePattern;
    CelebrationRule celebration;
    bool contactScheduling=false;
    scrp::JsonValue source;
    std::string id;
    int width = 80, height = 50, startX = 16, startY = 25, citySight = 2;
    bool wrapX = true, allowFirstStep = true, improvedRivalRoutes = false, improvedHumanRoutes = true;
    bool dosImprovedRivalRoutes = false;
    std::vector<TerrainRule> terrains;
    std::vector<UnitRule> units;
    std::vector<BuildingRule> buildings;
    std::vector<TechnologyRule> technologies;
    std::vector<CivilizationRule> civilizations;
    std::vector<GovernmentRule> governments;
    Effects policies;
    std::string defaultGovernment;
    int64_t startingYear = -4000;
    std::vector<std::pair<int64_t,int>> calendar;
    std::string defaultCivilization;
    ResearchRules research;
    RivalResearchRules rivalResearch;
    std::vector<std::string> cityNames;
    CityEconomy economy;
    ImprovementRules improvements;
    CombatRules combat;
    CaptureRules capture;
    RivalOpeningRules rivalOpening;
    RivalExpansionRules rivalExpansion;
    RivalEngineeringRules rivalEngineering;
    RivalLandRules rivalLand;
    RivalMissionRules rivalMissions;
    RivalTransportRules rivalTransport;
    RivalFleetRules rivalFleet;
    NavalPatrolRules navalPatrol;
    CoastalSightRules coastalSight;
    AirCampaignRules airCampaign;
    RivalAttackRules rivalAttack;
    RivalOccupationRules rivalOccupation;
    RivalEliminationRules rivalElimination;
    ReplacementKnowledgeRules replacementKnowledge;
    ReplacementSearchRules replacementSearch;
    CivilizationLifecycleRules civilizationLifecycle;
    ConquestVictoryRules conquestVictory;
    RetirementRules retirement;
    CivilizationScoreRules civilizationScore;
    PowerStandingRules powerStandings;
    CivilWarPlanningRules civilWarPlanning;
    CivilWarRules civilWar;
    DiplomacyRules diplomacy;
    RivalCouncilRules rivalCouncil;
    std::vector<std::array<int,3>> rivalShipLayout;
    std::array<int,9> rivalShipMasses{};
    size_t rivalShipModuleStart=0;
    SpecialMissionRules specialMissions;
    DisasterRules disasters;
    ClimateRules climate;
    HutRules huts;
    BarbarianRaidRules raids;
    CampaignDifficultyRules campaignDifficulty;
    GovernmentTransitionRules governmentTransition;
    PeaceMeetingRules peaceMeeting;
    CityGrowthRules cityGrowth;
    RivalProductionRules rivalProduction;
    RivalSelectionRules rivalSelection;
    RivalStrategyRules rivalStrategy;
    ExtendedSelectionRules extendedSelection;
    bool rivalFinances=false, rivalBuildingMaintenance=true;
    PurchaseRules purchase;
    BuildingSaleRules buildingSale;
    FinancePolicy financePolicy;
    WorldGenerationRules generation;
    CompetitionRules competition;
    StartingBonusRules startingBonuses;
    std::vector<WorldSize> worldSizes;
    int terrain(const std::string& id) const;
    int unit(const std::string& id) const;
    int building(const std::string& id) const;
    int technology(const std::string& id) const;
    int civilization(const std::string& id) const;
    int government(const std::string& id) const;
    const ProductionRule* product(const std::string& id) const;
    bool parse(const scrp::JsonValue& root, std::string& error);
    bool load(std::string& error);
};
} // namespace firstdawn
