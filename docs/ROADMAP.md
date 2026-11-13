# Complete Civilization transfer roadmap

My target is complete DOS Civilization: gameplay, opponents, every screen,
graphics, controls, sound and all endings. Version 1.0.0 requires verified
original parity. Extensions follow that baseline; 0.x versions count releases,
not the fraction of the original game restored.

## Baseline and progress

Current delivery: **0.44.0, 2026-11-13**. The full scope audit remains the
0.42 review of 2026-11-06; subsequent delivery updates record military replacement,
starvation loss and the human defeat path. Local88/88 and Windows-render smoke
pass; independent Release/native-art render also pass. Remote results are checked
on the published commit.
Published0.43 CI passed Windows9m17s/Linux5m10s;0.44 remote is checked separately.
[IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md) records delivered slices and
validation. [parity.json](parity.json) owns requirement statuses;
[PARITY_STATUS.md](PARITY_STATUS.md) is the complete generated list of 121 contracts.

There are **81 partial, 37 missing and 3 unresearched** broad requirements; none
is fully verified yet. Several bounded results are finished and tested. Closing
a whole original rule also requires its exceptions, owners, transitions, screens
and feedback. Requirement counts are not a completion percentage.

| Area | Available in the current build | Still required for original parity |
| --- | --- | --- |
| Engine and data | Separate pinned SCRP; JSON rules/limits/localization; image/font decoders; audited catalog fields. | Remaining resource associations, original audio and full original-save import. |
| New game and world | Expanded maps, generation foundations, civilizations/difficulty/leader choices, sites/bonuses and research offers. | Exact setup/creation screens, remaining generation/start branches and special resources. Grassland/river shield adjustments already exist. |
| Research and economy | Advance catalog/prerequisites, owner science/treasuries, tax/luxury/science, maintenance, purchases/sales and production availability. | First-recipient provenance and late replacement borrowing now persist. Remaining owner timing, automatic government reactions, all effects and original discovery/rates/report paths stay open. |
| Cities | Founding, population/workers/specialists, yields/growth/support/production, completion decisions, native city regions, Rename and HAPPY stages. | Remaining happiness/economy exceptions, native MAP/VIEW, city events and matching whole-city comparisons. |
| Rivals and phases | Settlement, production/research/rates, garrisons/patrols, ordinary routed city assaults/occupation, late military elimination, early paired replacement, starvation cleanup, replay, saved meetings and100-turn continuation. | Complete interleaved phases, coarse/cache/other route tasks, remaining lifecycle, engineering/naval/air planning and native sight masks. |
| Units and warfare | Catalog stats, movement, engineering, activities, transport/air foundations, combat and ordinary human/rival occupation. | ZOC, Goto, home/disband, domain exceptions, nuclear combat, remaining initializer/phase exceptions, civil war and native combat effects/sound. |
| Diplomacy and trade | Human land reception and ordinary sightings; saved rival-turn pauses, peace/tribute/Senate responses, treaties/contact delays and static native portraits. | Native observer/domain exceptions, AI-to-AI meetings, hidden force/ranking inputs, late political branches, reputation, remaining negotiations, diplomats/caravans and animated leader scenes. |
| Governments and global systems | Effect sets/prerequisites, voluntary human revolution/choice, many owner-scoped effects and pollution/cleanup. | Rival government reactions, coups/full phase timing, remaining effects, warming and global events. |
| Interfaces and presentation | Map/minimap navigation, responsive city canvas, pickers/budget controls, native art/fonts and integer scaling. | All menus/advisors/reports/Civilopedia, screen transitions/options, complete animation/palette/input comparisons and audio. |
| Endings and compatibility | Validated schema-3 saves/migrations, human defeat result/freeze and functional summary controls. | Spaceships, victory/retirement/year limit, native defeat presentation, score/history/hall of fame, original saves, complete native coverage and full reference games. |

Latest delivery: **0.44.0**, [civilization lifecycle](CIVILIZATION_LIFECYCLE.md).
Starvation invokes rival cleanup/replacement without attributing it to the human.
The human cities/settlers defeat condition now commits a frozen saved result and
functional summary after replay. Ordinary military replacement/site-search RNG
and discovery provenance remain delivered. Capital civil war, native phase/status
exceptions and original ending/score presentation are still required.

## Complete transfer sequence

All stages are required. Behavior ships with its screen/input/save path; the
presentation stage closes comparisons instead of postponing all graphics.

| Stage | Remaining exit condition | Main backlog anchors |
| --- | --- | --- |
| A. Government progression | Voluntary human path delivered; close rival decisions, forced coups, discovery offers and exact owner/city timing and effect comparisons. | `government-transition`, `government-effects`, `screen-government`, `save-state` |
| B. Opponent interaction | Ordinary bilateral peace/tribute and saved land-contact pauses delivered; close native observer/domain exceptions, AI-to-AI meetings, owner scheduling, political inputs and animated leader scenes. | `contact`, `treaties`, `ai-diplomacy`, `turn-dispatch`, `screen-diplomacy` |
| C. Campaign warfare | Ordinary adjacent occupation/rewards/knowledge now work for human/rival owners. Ordinary city missions/local/fallback routing and late loss are delivered. Close coarse/cache/remaining roles, remaining occupation/lifecycle effects, actual early respawn and civil war. | `ai-movement`, `capture`, `elimination`, `civil-war`, `screen-capture` |
| D. World and unit actions | Complete generation/starting-site/bonus branches, specials, huts and barbarians; ZOC, Goto, home/disband and domain/nuclear exceptions with native feedback. | `world-generation`, `starting-sites`, `starting-bonuses`, `world-specials`, `huts`, `barbarians`, `zone-of-control`, `orders-goto`, `orders-home-disband`, `nuclear` |
| E. Diplomats and commerce | All diplomat/caravan missions have native eligibility, prices, consequences, UI and continuation; finish remaining negotiations. | `embassy`, `investigate`, `sabotage`, `steal-tech`, `bribe`, `incite`, `caravan-trade`, `caravan-wonder`, `negotiations` |
| F. City and global rules | Complete research offers/progression, happiness/support/growth/trade, government/advance/building/wonder effects, competition, pollution, warming and events. | `city-happiness`, `city-support`, `city-building-effects`, `technology-effects`, `wonder-effects`, `global-warming`, `world-events` |
| G. Every information path | City MAP/VIEW/events, setup/discovery, Game/Orders/World menus, advisors, reports, Civilopedia, help and options; split by screen. | `screen-city`, `screen-city-events`, `screen-main`, `screen-discovery`, `screen-game-menu`, `screen-advisors`, `screen-world-menu`, `screen-civilopedia`, `screen-options` |
| H. Endings | Spaceship assembly/launch/arrival, conquest/space victory, defeat/retirement/year limit, scoring, history/replay and hall of fame. | `spaceship-assembly`, `spaceship-launch`, `victory`, `defeat-retirement`, `score`, `screen-ending`, `screen-score` |
| I. Presentation and audio closure | All remaining sprites/layers/palettes/fonts/cursors, animation/modal timing and original sound/music/options. Investigate audio formats early, before dependent blocks. | `graphics-terrain`, `graphics-screens`, `graphics-animation`, `audio-formats`, `audio-playback`, `input-parity`, `viewport-scaling`, `localization` |
| J. Compatibility and 1.0 gate | Import complete original saves, classify reachable native branches and compare full games across civilizations/difficulties/governments and all endings. | `original-saves`, `native-semantic-map`, `resource-coverage`, `full-games` |

## Active delivery queue

Voluntary human government changes (0.36), ordinary peace/tribute (0.37), saved
land contacts (0.38), adjacent occupation (0.39), ordinary city missions/routes (0.40),
late military elimination (0.41), its knowledge initializer (0.42) and ordinary
early military replacement (0.43), starvation loss and the functional human defeat
path (0.44) are bounded completed deliveries. They remain parts of broader partial contracts.

| Order | Priority | Next bounded block | Acceptance / unresolved work |
| --- | --- | --- | --- |
| 1 | P0 | Capital civil war and remaining lifecycle exceptions | Human cities/settlers defeat and starvation/abandonment callbacks are connected. Restore capital split decisions, successor ownership/units/UI, observer/status exceptions and precise owner/city interleaving. |
| 2 | P0 | Finishable campaign and score | Conquest/retirement/year-limit ordering, remaining defeat/ending presentation, continuation and scoring/history. Eligibility getters and removed NPCs do not implement these flows. |
| 3 | P0 | Remaining rival war planning and dispatcher | Coarse/cache/other task roles, owner/city scheduling and sight masks. Ordinary city routes remain delivered; naval/air/engineering roles remain required. |
| 4 | P1 | World specials, encounters and unit orders | Specials/yields/art, huts/barbarians, ZOC, Goto, home/disband and domain/nuclear exceptions. Preserve existing shield behavior until compared. |
| 5 | P1 | Complete original city/information paths | City MAP/VIEW/events then menus/advisors/reports/Civilopedia/Help/options; one original screen path with matching state per block. |
| 6 | P1 | Remaining governments/diplomacy/commerce | Rival/forced government changes, politics/reputation, negotiations, all diplomat/caravan missions and original presentation. |
| 7 | P1 | Spaceship path | Parts/assembly, launch/flight/capital-loss/arrival and space victory with complete screens. |
| 8 | P1 | Audio and presentation closure | Identify formats before dependent effects/music; close palettes/layers/cursors/blink/animation/modal/sound comparisons across all paths. |
| 9 | P2 | Full compatibility and release gate | Original save import, full semantic map/reference-build identification and complete DOS games across difficulties/civilizations/governments/endings. |

P0 identifies absent/blocked campaign capabilities; P1 completes original features;
P2 closes exhaustive comparisons on usable paths. All are required for 1.0.0.
Observed defects blocking play take precedence. Stages D--J remain scheduled even
when outside this short queue. Happiness detail stays in the backlog unless it
blocks a current path.

## Transfer and validation process

1. Select one bounded behavior and stable backlog IDs. State native evidence,
   playable acceptance and neighboring branches that remain open.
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
