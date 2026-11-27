# Complete Civilization transfer roadmap

My target is complete DOS Civilization: gameplay, opponents, every screen,
graphics, controls, sound and all endings. Version 1.0.0 requires verified
original parity. Extensions follow that baseline; 0.x versions count releases,
not the fraction of the original game restored.

## Baseline and progress

Version **0.70.0** adds periodic land uprisings, pirate voyages and landings, with direct DOS comparisons for formation and first orders. [Barbarian raids](BARBARIAN_RAIDS.md)
The 2026-11-06 audit remains the baseline for the full scope.
[IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md) records delivered slices and
validation. [parity.json](parity.json) owns requirement statuses;
[PARITY_STATUS.md](PARITY_STATUS.md) is the complete generated list of 121 contracts.

The inventory has **4 verified, 111 partial, 6 missing and 0 unresearched** requirements. The verified requirements cover the DOS reference, special resources, village rules and the home/disband orders.

| Area | Available in the current build | Still required for original parity |
| --- | --- | --- |
| Engine and data | Separate pinned SCRP; JSON rules/limits/localization; image/font decoders; audited catalog fields. | Remaining resource associations, original audio and full original-save import. |
| New game and world | Expanded maps, setup choices, starting sites, research offers, terrain specials, villages, periodic uprisings and pirate landings. | Exact setup and creation screens, remaining generation and starting branches, contested landings and later barbarian turns. |
| Research and economy | Advance catalog/prerequisites, owner science/treasuries, tax/luxury/science, maintenance, purchases/sales and production availability. | First-recipient provenance and late replacement borrowing now persist. Remaining owner timing, automatic government reactions, all effects and original discovery/rates/report paths stay open. |
| Cities | Founding, population/workers/specialists, yields/growth/support/production, completion decisions, native city regions, Rename and HAPPY stages. | Remaining happiness/economy exceptions, native MAP/VIEW, city events and matching whole-city comparisons. |
| Rivals and phases | Settlement, engineering, production/research/rates, routed assaults, city relief, occupation, replacement, elimination, escorted expeditions, frontier sampling, patrols, mixed-stack watches, coastal reports, interception, coastal fire, air sorties, replay and saved meetings. | Other strategic target priorities, special observer flags, obstructed sea routes and remaining lifecycle branches. |
| Units and warfare | Catalog stats, movement, saved GoTo, engineering, activities, sea transport, air combat and recovery, combat, ordinary occupation and capital civil war. | Native route comparisons, ZOC exceptions, nuclear combat order, remaining initializer/phase branches, DOS stack order and native combat effects/sound. |
| Diplomacy and trade | Human land reception, including a ship in port, ordinary sightings, saved rival-turn pauses, peace/tribute/Senate responses, treaties/contact delays and static native portraits. | Other observer and domain exceptions, AI-to-AI meetings, hidden force/ranking inputs, late political branches, reputation, remaining negotiations, mission-specific diplomacy and animated leader scenes. |
| Governments and global systems | Effect sets/prerequisites, voluntary human revolution/choice, many owner-scoped effects and pollution/cleanup. | Rival government reactions, coups/full phase timing, remaining effects, warming comparisons and city disasters. |
| Interfaces and presentation | Map/minimap navigation, responsive city canvas, pickers/budget controls, native art/fonts and integer scaling. | Remaining menus, advisor and Civilopedia pages, screen transitions/options, complete animation/palette/input comparisons and audio. |
| Endings and compatibility | Schema-3 saves and migration, defeat, conquest, retirement, fixed final-year scores, DOS standings, Hall of Fame, historical comparison, PowerGraph, score report and map replay with export. | Space victory, original ending artwork, palace awards, original campaign saves and full reference games. |

Eligible capital losses create a successor, divide cities and units, install
palaces and split the treasury before conquest rewards. The player sees the
result after human and rival captures. [Power standings and capital capture](POWER_AND_CIVIL_WAR.md)

## Complete transfer sequence

All stages are required. Behavior ships with its screen/input/save path; the
presentation stage closes comparisons instead of postponing all graphics.

| Stage | Remaining exit condition | Main backlog anchors |
| --- | --- | --- |
| A. Government progression | Voluntary human path delivered; close rival decisions, forced coups, discovery offers and exact owner/city timing and effect comparisons. | `government-transition`, `government-effects`, `screen-government`, `save-state` |
| B. Opponent interaction | Ordinary bilateral peace/tribute and saved land-contact pauses delivered; close native observer/domain exceptions, AI-to-AI meetings, owner scheduling, political inputs and animated leader scenes. | `contact`, `treaties`, `ai-diplomacy`, `turn-dispatch`, `screen-diplomacy` |
| C. Campaign warfare | Ordinary occupation, local city missions, early replacement, late loss and live capital civil war work. Close remaining occupation, lifecycle and routing exceptions. | `ai-movement`, `capture`, `elimination`, `civil-war`, `screen-capture` |
| D. World and unit actions | Complete generation/starting-site/bonus branches, specials, huts and barbarians; ZOC, Goto, home/disband and domain/nuclear exceptions with native feedback. | `world-generation`, `starting-sites`, `starting-bonuses`, `world-specials`, `huts`, `barbarians`, `zone-of-control`, `orders-goto`, `orders-home-disband`, `nuclear` |
| E. Diplomats and commerce | All diplomat/caravan missions have native eligibility, prices, consequences, UI and continuation; finish remaining negotiations. | `embassy`, `investigate`, `sabotage`, `steal-tech`, `bribe`, `incite`, `caravan-trade`, `caravan-wonder`, `negotiations` |
| F. City and global rules | Complete research offers/progression, happiness/support/growth/trade, government/advance/building/wonder effects, competition, pollution, warming and events. | `city-happiness`, `city-support`, `city-building-effects`, `technology-effects`, `wonder-effects`, `global-warming`, `world-events` |
| G. Every information path | City MAP/VIEW/events, setup/discovery, Game/Orders/World menus, advisors, reports, Civilopedia, help and options; split by screen. | `screen-city`, `screen-city-events`, `screen-main`, `screen-discovery`, `screen-game-menu`, `screen-advisors`, `screen-world-menu`, `screen-civilopedia`, `screen-options` |
| H. Endings | Spaceship assembly/launch/arrival and victory, original ending and score screens, history/replay and Hall of Fame. | `spaceship-assembly`, `spaceship-launch`, `victory`, `defeat-retirement`, `score`, `screen-ending`, `screen-score` |
| I. Presentation and audio closure | All remaining sprites/layers/palettes/fonts/cursors, animation/modal timing and original sound/music/options. Investigate audio formats early, before dependent blocks. | `graphics-terrain`, `graphics-screens`, `graphics-animation`, `audio-formats`, `audio-playback`, `input-parity`, `viewport-scaling`, `localization` |
| J. Compatibility and 1.0 gate | Import complete original saves, classify reachable native branches and compare full games across civilizations/difficulties/governments and all endings. | `original-saves`, `native-semantic-map`, `resource-coverage`, `full-games` |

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

Next, compare fleet decisions on obstructed coasts and the outstanding rival mission assignments. The remaining
unimplemented requirements are the three spacecraft contracts, sound playback,
playable DOS save import and complete DOS campaign comparisons.

| Order | Priority | Next playable milestone | Acceptance / unresolved work |
| --- | --- | --- | --- |
| 1 | P0 | Remaining rival missions and owner phases | Compare DOS fleet decisions on obstructed coasts, then trace the strategic mission sources still missing from the owner turn. |
| 2 | P1 | Barbarian encounters after landing | Compare contested beaches, continued pursuit, captured cities, leader ransom and original report screens in the same DOS positions. |
| 3 | P1 | Unit orders | GoTo, domain and ZOC exceptions, pre-blast combat and international reactions. |
| 4 | P1 | Complete original city/information paths | City MAP/VIEW/events then menus/advisors/reports/Civilopedia/Help/options, with matching state for each original screen path. |
| 5 | P1 | Remaining governments/diplomacy/commerce | Rival/forced government changes, politics/reputation, negotiations, remaining mission consequences and same-state DOS screens. |
| 6 | P1 | Spaceship path | Parts/assembly, launch/flight/capital-loss/arrival and space victory with complete screens. |
| 7 | P1 | Audio and presentation closure | Identify audio formats and compare palettes, layers, cursors, animation, modal screens and sound across all paths. |
| 8 | P2 | Full compatibility and release gate | Original save import, full semantic map and cross-version coverage and complete DOS games across difficulties/civilizations/governments/endings. |

P0 identifies absent/blocked campaign capabilities; P1 completes original features;
P2 closes exhaustive comparisons on usable paths. All are required for 1.0.0.
Observed defects blocking play take precedence. Stages D--J remain scheduled even
when outside this short queue. Happiness detail stays in the backlog unless it
blocks a current path.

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

Full native extraction is still open; newly discovered branches enter the ledger.
[PARITY.md](PARITY.md) defines evidence/release gates. Historical deliveries are in
[DEVELOPMENT_HISTORY.md](DEVELOPMENT_HISTORY.md) and [CHANGELOG.md](../CHANGELOG.md).
