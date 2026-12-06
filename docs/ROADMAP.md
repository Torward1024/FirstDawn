# Complete Civilization transfer roadmap

My target is complete DOS Civilization: gameplay, opponents, every screen,
graphics, controls, sound and all endings. Version 1.0.0 requires verified
original parity. Extensions follow that baseline; 0.x versions count releases,
not the fraction of the original game restored.

## Baseline and progress

Work toward 1.0 restores the saved settlement and continent plans in all ten DOS checkpoints. The native load and planning routines agree on 330 targets and 5,120 regional values. Two subsequent turns recorded in DOSBox now match the founding of Samarkand, the Greek garrison, every city, field unit, treasury, research balance, census and power rank. The executable map covers 278 resident game functions, 158 overlay functions, all resident service imports and the shared storage. In the industrial game 1883 and 1884 now match Russian research, gold, city population, stored food and local trade. The exchange of Alphabet now matches the complete DOS reading, facts and return-to-court frames. All 72 registered and documented scenario replays survive a disk save before each of 326 orders. A full Roman game also reaches defeat on turn 305 after restoring all 316 orders.

The 1884 Russian spacecraft arrives in 1893 in both games. From the 1892 checkpoint the ending matches all 733 points and the 14% rating. From launch, the Aztec tank now attacks the Tacubaya riflemen. The Chinese found Mecca in 1886 at (71, 13), matching the DOS replay. With the default import seed the riflemen win and Russia finishes at 751 points and 15%. The recorded DOS campaign lost the city in 1888. [Recorded flight](DOS_CAMPAIGNS.md#the-1884-russian-spaceflight)

Controlled DOS checks now cover both sides of the 1893 landing and the Emperor calendar boundary. The Aztec loss scores 146, and the 2020 dynasty ending scores four before the next peace turn. The long campaigns through those endings remain open.

Two captures of Babylon now match the DOS result. With the barbarian slot active, the Emperor campaign ends in 1901 at 1,198 points and 119%. With that slot inactive, the militia receives a new order and Russia keeps playing with six cities. [Conquest comparison](CONQUEST.md#capture-of-babylon-in-1900)

Version **0.81.1** imports and continues original DOS campaigns through the ordinary Load Game menu. Ten DOS checkpoints have transfer and replay comparisons. Two fresh Earth games follow Roman retirement on Prince and Russian defeat on Emperor from the title. The Roman game matches all seven capitals and the final score. The two Russian checkpoints match all 64,000 score pixels. The six advisors and the military losses screen also match at the 1170 checkpoint. Twelve original file screens cover the load list, both save borders, missing media and write errors. The presentation package now has ten verified contracts. [DOS campaigns](DOS_CAMPAIGNS.md) and [presentation comparisons](PRESENTATION.md)

Version **0.79.0** completes the five information contracts. The campaign map now leads to all six advisors, World reports, the complete Civilopedia and contextual command help. [Information screens and DOS comparisons](INFORMATION_REPORTS.md)

Version **0.78.0** completes the seven remaining spacecraft and ending contracts. It follows city construction through launch, the race to Alpha Centauri, the final score and continued play. [Endings and DOS comparisons](SPACEFLIGHT.md)

Version **0.77.0** completes the eleven remaining government, wonder and global event contracts. The comparisons include forced overthrow, four cabinet portraits, every wonder, city pollution, disaster reports and both rate lists. [Government and event comparisons](GOVERNMENTS.md)

Version **0.76.0** completes the eleven remaining diplomacy, espionage and caravan contracts. The player can consult an embassy during an audience, negotiate with an animated ruler, pay for defections or revolts, and deliver a caravan. [Diplomatic campaign and comparisons](DIPLOMACY.md)

Version **0.75.0** completes the nineteen unit-order and combat contracts. The comparisons cover all 28 unit types, movement and engineering, cargo and flight, battle and occupation, and the six combat sounds from the IBM speaker driver. [Unit orders and DOS comparisons](UNIT_ORDERS.md)

Version **0.74.0** closes the fourteen remaining city requirements. Moscow's INFO, MAP, VIEW and completed Granary match the full DOS frames. The city round covers retained workers, trade, support, food, automatic production and saved decisions. [City management and comparisons](CITY_SCREEN.md)

Version **0.73.0** closes all eleven independent-civilization and rival-turn contracts. Comparisons cover political decisions, strategic orders, spacecraft production, world phases, exploration, barbarian campaigns and the map and event interfaces. [Independent turns](INDEPENDENT_TURNS.md)

Version **0.72.0** closes all seventeen contracts from the title screen through the first research decision. [Opening paths and comparisons](STARTUP_CAMPAIGN.md)
The 2026-11-06 audit remains the baseline for the full scope.
[IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md) records delivered slices and
validation. [parity.json](parity.json) owns requirement statuses;
[PARITY_STATUS.md](PARITY_STATUS.md) is the complete generated list of 121 contracts.

The inventory has **119 verified, 2 partial, 0 missing and 0 unresearched** requirements. The new comparisons cover starts, research choices, the calendar, city income and purchases, diplomacy, sea travel, control, climate and retirement.

| Area | Available in the current build | Still required for original parity |
| --- | --- | --- |
| Engine and data | Separate pinned SCRP; JSON rules/limits/localization; image/font decoders; audited catalog fields. | Compare the orders issued on subsequent turns after loading a DOS campaign. |
| New game and world | Expanded maps, setup choices, starting sites and bonuses, research offers, terrain specials, villages, periodic uprisings and pirate landings. | Record complete games with matching inputs from world creation to the ending. |
| Research and economy | Advance catalog/prerequisites, owner science/treasuries, tax/luxury/science, maintenance, purchases/sales and production availability. | Trace budgets and discoveries through the remaining full campaigns. |
| Cities | All 17 city contracts have comparisons, including founding, labor, food, support, trade, mood, production and the four original city views. | Complete-game comparisons continue in the compatibility section. |
| Rivals and phases | Settlement, engineering, production/research/rates, routed assaults, city relief, occupation, replacement, elimination, escorted expeditions, frontier sampling, patrols, mixed-stack watches, coastal reports, interception, coastal fire, air sorties, replay and saved meetings. | Compare complete DOS campaigns through rival turns, diplomacy and the endings. |
| Units and warfare | All nineteen orders and combat contracts have comparisons, including native and weighted land travel, embarkation, combat, fallout, capital loss, occupation and replacement. | Complete-game comparisons continue in the compatibility section. |
| Diplomacy and trade | All fifteen contracts have comparisons covering meetings, treaties, espionage, courts, intelligence and trade. The Alphabet exchange matches through the return to court. | Compare the dates of rival peace agreements in the industrial campaign. |
| Governments and global systems | All twelve contracts have DOS comparisons, including revolutions, the cabinet, all 21 wonders, pollution, disasters and climate. | Full campaign comparisons continue in the compatibility section. |
| Interfaces and presentation | Map and minimap navigation, responsive city canvas, Game and World menus, six advisors, Civilopedia and Help. | The discovery, court and paginated advisor comparisons are complete. |
| Endings and compatibility | Schema-3 saves and migration, colony landing, defeat, conquest, retirement, frozen scores, DOS standings, Hall of Fame, historical comparison, PowerGraph, score report and map replay with export. | Compare resumed AI decisions, saved dialogs and live games from setup through the ending. |

Eligible capital losses create a successor, divide cities and units, install
palaces and split the treasury before conquest rewards. The player sees the
result after human and rival captures. [Power standings and capital capture](POWER_AND_CIVIL_WAR.md)

## Complete transfer sequence

All stages are required. Behavior ships with its screen/input/save path; the
presentation stage closes comparisons instead of postponing all graphics.

| Stage | Remaining exit condition | Main backlog anchors |
| --- | --- | --- |
| A. Government progression | Completed in 0.77, including rival reviews, forced overthrow, cabinet, budget lists and owner effects. | `government-transition`, `government-effects`, `screen-government`, `save-state` |
| B. Opponent interaction | Completed through 0.76. Player diplomacy, rival councils, wartime interventions and turn scheduling have comparisons. | `contact`, `treaties`, `ai-diplomacy`, `turn-dispatch`, `screen-diplomacy` |
| C. Campaign warfare | Occupation, capital civil war, elimination and routing have scenario and save comparisons. Full campaigns through these transitions are part of stage J. | `ai-movement`, `capture`, `elimination`, `civil-war`, `screen-capture` |
| D. World and unit actions | Classic GoTo, cargo, air missions, nuclear effects and their feedback have DOS comparisons. Broader world presentation is tracked in stage I. | `world-generation`, `barbarians`, `orders-goto`, `nuclear` |
| E. Diplomats and commerce | Completed in 0.76. Mission prices, consequences, trade accounts and the player screens have DOS comparisons. | `steal-tech`, `bribe`, `incite`, `caravan-trade`, `negotiations`, `screen-intelligence` |
| F. City and global rules | Completed through 0.77, including wonder competition, city pollution and disaster reports. | `technology-effects`, `wonder-effects`, `world-events` |
| G. Every information path | Game and World, the six advisors, Civilopedia and Help have comparisons in 0.79. Device and presentation options continue in graphics, input and audio. | `screen-main`, `screen-discovery`, `screen-game-menu`, `screen-advisors`, `screen-world-menu`, `screen-civilopedia`, `screen-options` |
| H. Endings | Completed in 0.78, including the physical ship, launch, simultaneous arrivals, colony score, original ending displays, replay and Hall of Fame. | `spaceship-assembly`, `spaceship-launch`, `victory`, `score`, `screen-ending`, `screen-score` |
| I. Presentation and audio | All eleven contracts verified, including the discovery return to court, paginated advisors and foreign dossiers. Roland is compared at the original driver output. | `graphics-screens` |
| J. Compatibility and 1.0 gate | Installation coverage and the file menu are verified. Continue DOS rival-turn comparisons and full DOS campaigns. | `original-saves`, `save-state`, `native-semantic-map`, `full-games` |

## Active delivery queue

Voluntary human government changes (0.36), ordinary peace/tribute (0.37), saved
land contacts (0.38), adjacent occupation (0.39), ordinary city missions/routes (0.40),
late military elimination (0.41), its knowledge initializer (0.42) and ordinary
early military replacement (0.43), starvation loss and the functional human defeat
path (0.44), power standings (0.45), live capital civil war (0.46) and playable
world conquest with its DOS score (0.47), and voluntary retirement and final-year
continuation (0.48) are delivered. Version 0.49 adds the saved score breakdown
and difficulty rating. Version 0.50 adds the persistent Hall of Fame, import of DOS
standings and the historical ranking. [Hall of Fame](HALL_OF_FAME.md)
Version 0.51 adds the historical replay menu, map and report. [Historical replay](HISTORICAL_REPLAY.md)
Version 0.52 delivers power recording, the World reports and scored ending transitions.
[Campaign reports](CAMPAIGN_REPORTS.md)
Version 0.53 adds GoTo and improved rival city routes. [Travel orders](TRAVEL_ORDERS.md)
Version 0.54 adds defensive assignments and garrison reinforcement requests. [City missions](RIVAL_MISSIONS.md)
Version 0.55 compares two consecutive rival meetings and city production on either side of a save. [Playable scenario](../tests/scenarios/owner_turns.json)
Version 0.56 compares mixed unit slots, first sight and RNG on a one-step route. [Playable encounter](../tests/scenarios/unit_turns.json)
Version 0.57 compares a complete distant land mission in both routing modes, including a flooded passage and save/load. [Playable assault](../tests/scenarios/far_assault.json)
Version 0.58 places the human city and unit turns between rival turns, including across a year change and saved meetings. [Playable Babylon round](../tests/scenarios/human_round.json)
Version 0.59 gives rival settlers local engineering projects. [Playable Ur scenario](../tests/scenarios/rival_engineering.json)
Version 0.60 sends defenders to isolated settlers and keeps a lone attacker in town until relieved. [Escort scenario](../tests/scenarios/settler_escort.json)
Version 0.61 adds inter-island expeditions and colony founding. [Transport scenario](../tests/scenarios/sea_transport.json)
Version 0.62 adds convoy defense, interception and capture of a port under naval fire. [Naval campaigns](NAVAL_CAMPAIGN.md)
Version 0.63 adds air strikes, interception, fuel, carrier recovery and diversion. [Air campaigns](AIR_CAMPAIGN.md)
Version 0.64 adds contested frontier patrols, sampled island destinations and passenger landing controls. [Frontier patrol](NAVAL_PATROL.md)
Version 0.65 adds coastal sightings, last-known fleet reports and a playable two-turn escape. [Crossing off Thebes](COASTAL_SIGHT.md)
Version 0.66 restores resource placement, world and city art, and worked income across all twelve terrains. [Ostia](TERRAIN_RESOURCES.md)
Version 0.67 adds mixed-stack lookout, sentry activation and a playable return to port. [The watch off Ostia](COASTAL_SIGHT.md#the-watch-off-ostia)

Version 0.68 adds campaigns with field orders, foreign missions, an interactive Civilopedia and global warming. [Foreign missions](CAMPAIGN_MISSIONS.md)

Version 0.69 compares village placement and outcomes, including a founding offer, a mercenary's first turn and a scroll with no eligible advance. [Five villages](TRIBAL_VILLAGES.md)

Version 0.70 follows the uprising near Rome and a fleet from open water to a landing near Ostia. [Encounters and comparisons](BARBARIAN_RAIDS.md)

Version 0.71 closes sixteen individual requirements with comparisons against the supported DOS build. [Campaign rules](CLASSIC_RULES.md)

Version 0.72 adds historical Earth, the full setup sequence, the science advisor, and save continuation between two human cities. [Startup campaign](STARTUP_CAMPAIGN.md)

Version 0.73 closes independent civilizations and rival turns. Rival spacecraft production, fit and launch now contribute to the separate endgame contracts. [Independent turns](INDEPENDENT_TURNS.md)

The first nine packages are complete. Two compatibility contracts remain partial. All 47 orders, 173 catalog entries and 52 effect keys now link to their owning comparisons.

| Order | Priority | Next playable milestone | Acceptance / unresolved work |
| --- | --- | --- | --- |
| 1 | P2 | Full campaigns and compatibility | Compare original AI plans and their subsequent orders, and extend the recorded retirement and defeat runs to the remaining endings and difficulties. |

P0 identifies absent/blocked campaign capabilities; P1 completes original features;
P2 closes exhaustive comparisons on usable paths. All are required for 1.0.0.
Observed defects blocking play take precedence. Stage J contains the remaining work.

## Transfer and validation process

1. Choose a playable outcome and its backlog IDs. Group the rules, opponent
   decisions, controls and presentation needed to reach it. Define what the
   player can do to change the outcome and how to reproduce both branches.
2. Inspect the owned executable/resources. Reference navigation locates owned
   code; preserve integer order, RNG, ownership and original consequences.
3. Put reusable facilities in SCRP; Civ rules/decoders/UI/JSON in FirstDawn.
   Normal builds use the pinned engine. Resources/research stay ignored.
   Money/city/unit caps default to unlimited; advanced presets/options remain open.
4. Deliver rules, UI/art/input, save continuation and applicable feedback together.
   A catalog entry, enum, parsed field or placeholder does not close a behavior.
5. Run meaningful independent/native tests, required test/game builds and an
   integrated campaign/save/reload scenario. Describe sandbox reruns accurately.
6. Update the source ledger, generated report, release notes and local handoff.
   Verify a broad requirement only after its entire contract is compared.
7. Commit/publish the block, check CI and review this queue. Further polishing
   requires a blocking defect, acceptance dependency or explicit priority change.

The supported native image is mapped. Newly discovered behavior enters the ledger.
[PARITY.md](PARITY.md) defines evidence/release gates. Historical deliveries are in
[DEVELOPMENT_HISTORY.md](DEVELOPMENT_HISTORY.md) and [CHANGELOG.md](../CHANGELOG.md).
