# Complete Civilization transfer roadmap

My target is complete DOS Civilization: gameplay, opponents, every screen,
graphics, controls, sound and all endings. Version 1.0.0 requires verified
original parity. Extensions follow that baseline; 0.x versions count releases,
not the fraction of the original game restored.

## Baseline and progress

Audit baseline: **0.35.0 / f4e2ff4, 2026-11-04**; published baseline CI passed.
[IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md) records delivered slices and
validation. [parity.json](parity.json) owns requirement statuses;
[PARITY_STATUS.md](PARITY_STATUS.md) is the complete generated list of 121 contracts.

There are **77 partial, 40 missing and 4 unresearched** broad requirements; none
is fully verified yet. Several bounded results are finished and tested. Closing
a whole original rule also requires its exceptions, owners, transitions, screens
and feedback. Requirement counts are not a completion percentage.

| Area | Available in the current build | Still required for original parity |
| --- | --- | --- |
| Engine and data | Separate pinned SCRP; JSON rules/limits/localization; image/font decoders; audited catalog fields. | Remaining resource associations, original audio and full original-save import. |
| New game and world | Expanded maps, generation foundations, civilizations/difficulty/leader choices, sites/bonuses and research offers. | Exact setup/creation screens, remaining generation/start branches and special resources. Grassland/river shield adjustments already exist. |
| Research and economy | Advance catalog/prerequisites, owner science/treasuries, tax/luxury/science, maintenance, purchases/sales and production availability. | Remaining owner timing, automatic government reactions, all effects and original discovery/rates/report paths. |
| Cities | Founding, population/workers/specialists, yields/growth/support/production, completion decisions, native city regions, Rename and HAPPY stages. | Remaining happiness/economy exceptions, native MAP/VIEW, city events and matching whole-city comparisons. |
| Rivals and phases | Continued settlement, production/research/rates, garrisons/patrols, adjacent attacks/empty-city occupation with owner rewards, replay, saved meeting pauses and 100-turn continuation. | Complete original interleaved phases/choices, distant targets/routing, remaining capture/lifecycle effects, strategy/engineering/naval/air planning and native sight masks. |
| Units and warfare | Catalog stats, movement, engineering, activities, transport/air foundations, combat and ordinary human/rival occupation. | ZOC, Goto, home/disband, domain exceptions, nuclear combat, civil war, elimination/respawn and native combat effects/sound. |
| Diplomacy and trade | Human land reception and ordinary sightings; saved rival-turn pauses, peace/tribute/Senate responses, treaties/contact delays and static native portraits. | Native observer/domain exceptions, AI-to-AI meetings, hidden force/ranking inputs, late political branches, reputation, remaining negotiations, diplomats/caravans and animated leader scenes. |
| Governments and global systems | Effect sets/prerequisites, voluntary human revolution/choice, many owner-scoped effects and pollution/cleanup. | Rival government reactions, coups/full phase timing, remaining effects, warming and global events. |
| Interfaces and presentation | Map/minimap navigation, responsive city canvas, pickers/budget controls, native art/fonts and integer scaling. | All menus/advisors/reports/Civilopedia, screen transitions/options, complete animation/palette/input comparisons and audio. |
| Endings and compatibility | Validated schema-3 saves, migrations and continuation for implemented paths. | Spaceships, victory/defeat/retirement, score/history/hall of fame, original saves, complete native coverage and full reference games. |

Latest delivery: **0.41.0**, [late rival elimination](RIVAL_ELIMINATION.md).
Military last-city loss permanently clears a rival after the native replacement
window, with saved history and captured-technology/contact continuation. Earlier
replacement, human defeat, capital civil war and ending/score flow remain open.
The delivered ordinary city routes and their remaining coarse/cache/task branches
stay in stage C; no complete lifecycle or military parity is claimed.

## Complete transfer sequence

All stages are required. Behavior ships with its screen/input/save path; the
presentation stage closes comparisons instead of postponing all graphics.

| Stage | Remaining exit condition | Main backlog anchors |
| --- | --- | --- |
| A. Government progression | Voluntary human path delivered; close rival decisions, forced coups, discovery offers and exact owner/city timing and effect comparisons. | `government-transition`, `government-effects`, `screen-government`, `save-state` |
| B. Opponent interaction | Ordinary bilateral peace/tribute and saved land-contact pauses delivered; close native observer/domain exceptions, AI-to-AI meetings, owner scheduling, political inputs and animated leader scenes. | `contact`, `treaties`, `ai-diplomacy`, `turn-dispatch`, `screen-diplomacy` |
| C. Campaign warfare | Ordinary adjacent occupation/rewards/knowledge now work for human/rival owners. Close distant targets/routing, remaining occupation effects, defeat/respawn and civil war so a civilization can be defeated. | `ai-movement`, `capture`, `elimination`, `civil-war`, `screen-capture` |
| D. World and unit actions | Complete generation/starting-site/bonus branches, specials, huts and barbarians; ZOC, Goto, home/disband and domain/nuclear exceptions with native feedback. | `world-generation`, `starting-sites`, `starting-bonuses`, `world-specials`, `huts`, `barbarians`, `zone-of-control`, `orders-goto`, `orders-home-disband`, `nuclear` |
| E. Diplomats and commerce | All diplomat/caravan missions have native eligibility, prices, consequences, UI and continuation; finish remaining negotiations. | `embassy`, `investigate`, `sabotage`, `steal-tech`, `bribe`, `incite`, `caravan-trade`, `caravan-wonder`, `negotiations` |
| F. City and global rules | Complete research offers/progression, happiness/support/growth/trade, government/advance/building/wonder effects, competition, pollution, warming and events. | `city-happiness`, `city-support`, `city-building-effects`, `technology-effects`, `wonder-effects`, `global-warming`, `world-events` |
| G. Every information path | City MAP/VIEW/events, setup/discovery, Game/Orders/World menus, advisors, reports, Civilopedia, help and options; split by screen. | `screen-city`, `screen-city-events`, `screen-main`, `screen-discovery`, `screen-game-menu`, `screen-advisors`, `screen-world-menu`, `screen-civilopedia`, `screen-options` |
| H. Endings | Spaceship assembly/launch/arrival, conquest/space victory, defeat/retirement/year limit, scoring, history/replay and hall of fame. | `spaceship-assembly`, `spaceship-launch`, `victory`, `defeat-retirement`, `score`, `screen-ending`, `screen-score` |
| I. Presentation and audio closure | All remaining sprites/layers/palettes/fonts/cursors, animation/modal timing and original sound/music/options. Investigate audio formats early, before dependent blocks. | `graphics-terrain`, `graphics-screens`, `graphics-animation`, `audio-formats`, `audio-playback`, `input-parity`, `viewport-scaling`, `localization` |
| J. Compatibility and 1.0 gate | Import complete original saves, classify reachable native branches and compare full games across civilizations/difficulties/governments and all endings. | `original-saves`, `native-semantic-map`, `resource-coverage`, `full-games` |

## Active delivery queue

Voluntary human government changes (0.36), ordinary peace/tribute (0.37), saved
land-contact pauses (0.38) and ordinary adjacent occupation with owner rewards
(0.39) and ordinary city assaults with saved routes (0.40) are delivered.
Remaining native routing/mission branches stay in stage C and this queue.

The [local land search](LAND_NAVIGATION.md) and ordinary offensive city tasks
are connected to rival turns with saved destinations. Coarse/cached navigation and remaining native mission branches stay open;
early replacement, human loss and the remaining lifecycle branches are next.

| Order | Priority | Bounded block | Required outcome before moving on |
| --- | --- | --- | --- |
| 1 | P0 | Complete lifecycle and outcome foundations | Late rival military elimination is delivered. Close early replacement/initializer draws, human loss, non-military city loss, capital civil war and original ending/score feedback. |
| 2 | P0 | Complete native rival routing and missions | Ordinary city assaults/local/fallback routes now work with saved meetings and owner rewards. Close coarse waypoints/cache, other task sources, defensive/sentry dispatch and full native eligibility. |
| 3 | P1 | World specials | Native placement, yields and art on ordinary/expanded maps; preserve existing shield behavior until compared. |
| 4 | P1 | Goto and home/disband | Native orders, interruption, consequences, controls and saved routes. |
| 5 | P1 | City MAP/VIEW and information screens | One complete original screen path per block; detailed city comparisons must not obscure campaign gaps. |
| 6 | P1 | Remaining government and diplomatic reactions | Rival choices, coups/discovery offers, hidden reserves/rankings, late politics, exchanges and their UI consequences. |
| 7 | P1 | Full owner dispatcher and sight masks | Native owner/city interleaving, per-unit observation/domain exceptions and AI-to-AI meetings beyond the saved current movement phases. |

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
