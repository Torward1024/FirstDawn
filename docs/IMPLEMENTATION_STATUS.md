# Implementation audit: 2026-11-06

Current build: FirstDawn **0.44.0**. The full 0.42 scope audit reviewed
all 121 acceptance descriptions, current source/test anchors, all 38 commands,
173 catalog entries, 52 effect keys and 24 native-module records. It updates the
older 0.35 baseline audit; the 0.43/0.44 updates add military replacement and starvation/human outcomes. This is a scope
and evidence audit; it is not an exhaustive new DOS comparison of every rule.
The [roadmap](ROADMAP.md) owns delivery priorities; [parity.json](parity.json)
owns statuses and [PARITY_STATUS.md](PARITY_STATUS.md) is generated from it.

## What is closed, and at which scope

A delivered slice can be finished while its broader original-game requirement
remains partial. The following bounded results have working implementation and
regression/reference evidence:

| Delivered slice | Evidence | Broader work still open |
| --- | --- | --- |
| Owned executable's catalog fields | Native table checker matches 68 advances, 28 units, 45 products and 14 civilizations; checked again in this audit. | Complete behavior/effects of every catalog entry. |
| Standalone SCRP integration and pinned builds | Separate runtime repository, lock file, managed cache, synchronization and override tests. | Future reusable facilities and full game-level resource/audio coverage. |
| Player production-completion decision | Completed improvements/wonders retain their order, flash CHANGE, queue city decisions and survive save/load; production completion/UI tests. | Full city phase order, completion presentation and rival special completions. |
| Basic Rename/R path | Confirm/cancel, UTF-8 editing, ownership/byte validation and saved names; model and SDL replays. | Native cursor/overwrite/Delete editing, founding presentation and default-name sequence comparison. |
| Native city presentation regions and responsive layout | Original bindings/palette, panel input/resize coverage and a matching-state HAPPY pane with 10,773 identical pixels. | Entire city in the same DOS state, MAP/VIEW, city events and all unit/support details. |
| Mood normalization and building-knowledge branches | 80 normalization cases and 192 building/knowledge/wonder cases match owned executable results; cause masks, owners, custom rules and saves tested. | Military/away-unit cases, every government/wonder interaction, celebrations and riots. |
| Continued peaceful rival settlement | 136 native score cases; two-owner production, 100-turn synthetic/generated games, saved continuation, fog independence and bounded free-rail movement. | Engineering/strategic/naval paths and full native owner scheduling. |
| Rival city garrisons and peaceful land patrols | 158 native guard decisions and 256 role-specific scores; multi-owner model and 100-turn generated/save/reload coverage. | Native observer masks, distant targets, full strategy and scheduler. |
| Favorable adjacent rival attacks and action replay | 192 native estimates and 160 scores; city-destruction/peace/save/overflow checks, three SDL replays and a generated 100-turn game with 16 battles. | Remaining diplomatic branches, distant targets, full native effects/sound/visibility/phase timing. |
| Ordinary rival city occupation | 908 model checks; 96 native advance selections and 20 empty-city scores; owner treasury/knowledge, capital/home/cargo, replay and saved contact continuation; three SDL paths and CLI replay. | Coarse/cached routing, remaining task/production branches, native cached totals, capital/lifecycle effects and full conquest presentation. |
| Ordinary city missions and routes | 384 native priority/assignment/insertion/fallback cases and104 corrected cold searches; city-slot/destination persistence, model assaults, saved meetings and3 additional SDL paths. | Coarse waypoints, cache reuse, other task sources/roles, native slots/reserves and complete owner scheduling. |
| Late rival military elimination | 120 native gates and16 unit/exploration cleanup cases; saved history/technology choice/contact continuation and3 additional SDL paths. | Remaining initializer/status/observer exceptions, barbarian cleanup, non-military loss, human defeat, civil war and original ending/score/popup flow. |
| Discovery origins and late replacement knowledge | 3121 checks,64 native grant-metadata cases and 64 complete borrowing loops; exact borrowing RNG, dead-slot count reset, saved capture choice, legacy unknowns, Great Library effects, wide counters and rollback. | Other initializer exceptions, per-owner acquisition-source/status fields and original discovery presentation. |
| Ordinary early military replacement | 41 native candidate-search/refusal fixtures; paired identities, new settlers, cached sites, success/no-site/reused/late outcomes, saved choices/contacts and three SDL replay paths. | Barbarian cleanup, native status/source/observer exceptions, non-military loss, human outcomes and original ending presentation. |
| Starvation and human defeat | 90 native settler-census/defeat cases and18 starvation callbacks; nullable loss attribution, frozen/saved human result, carried/sleeping founders, saved contacts and5 additional SDL paths. | Capital civil war, original ending artwork/score/continuation and exact owner/city phase interleaving. |
| Incremental test builds and queued-confirmation guard | Shared CMake libraries, full 88-test suite, cached no-work rebuild; deterministic zero-replay regression and10 occupation/13 production UI cases. | Complete original input/modal/sound timing and general Help/options remain open. |
| Ordinary land sightings and paused rival turns | 36 owned-code domain/terrain cases; 251 model checks, saved RNG/path comparison with an uninterrupted turn, four SDL continuations and CLI replay. | Native owner/city interleaving, observer/domain exceptions, AI-to-AI meetings and complete original timing. |
| Diplomatic reception | 36 native eligibility cases; pre-combat human land reception, saved decisions/stages and six SDL input replays. | Native sight/domain exceptions, attitudes/reputation and full meeting branches. |
| Ordinary peace/tribute meetings and static portraits | 192 native assessment cases; peace/Senate/tribute responses, enforced treaties, saved payment/signature/contact delay; six SDL replays and synthetic palette pixels. | Hidden reserves/rankings, late political branches, exchanges, native owner scheduling, guards/animations/audio and whole-scene comparisons. |
| Voluntary human government changes | 64 native phase decisions, prerequisite/Pyramids choices, effects, saved waiting/mandatory state and seven SDL replays. | Rival choices, coups/discovery offers, exact owner/city scheduling and original revolution presentation. |
| Existing owner economy/research paths | Separate treasuries, rates, growth/production stores and rival research/budget choices have model/native comparisons and continuation tests. | Full owner scheduling, strategic decisions, transitions and remaining native economic branches. |

These are the useful results already delivered. Fully closing a broad inventory
requirement requires all its acceptance clauses, original branches and screens.
The current inventory has **0 verified, 81 partial, 37 missing and 3 unresearched**
requirements. These counts describe coverage categories; they are not a game
completion percentage.

## Complete requirement coverage by area

| Area | Verified | Partial | Missing | Unresearched |
| --- | --- | --- | --- | --- |
| Startup through the first research decision | 0 | 14 | 2 | 1 |
| Independent civilizations and rival turns | 0 | 8 | 3 | 0 |
| Complete cities and the original city screen | 0 | 17 | 0 | 0 |
| All unit orders and combat outcomes | 0 | 14 | 5 | 0 |
| Diplomacy, espionage and caravan trade | 0 | 4 | 11 | 0 |
| Governments, wonders and global events | 0 | 8 | 3 | 1 |
| Spaceships and every ending | 0 | 2 | 6 | 0 |
| Advisors, reports and Civilopedia | 0 | 2 | 3 | 0 |
| Close graphics, input and audio comparisons | 0 | 8 | 2 | 1 |
| Persistence and full-game release validation | 0 | 4 | 2 | 0 |

All 38 declared commands are accounted for: 27 have partial implementations and
11 remain missing. A declared enum/parser option does not make an action usable.
For example, explicit Embark, Trade, HelpWonder, diplomat actions,
ShipPart and Launch still lack their complete command implementations.
Automatic movement/loading foundations are tracked separately from explicit orders.

## Audit corrections

- `screen-city-events`: missing to partial. Production completion already queues
  city decisions and flashes CHANGE; original growth/disorder/celebration/starvation
  dialogs and complete completion presentation remain open.
- `native-semantic-map`: unresearched to partial. The manual span index and local
  export exist; they classify only inspected pieces. Root/overlays 05/07 are partial,
  with 21 other modules unresearched. `semantic_extraction_complete` remains false.
- Overlay07's module status now reflects its existing inspected/compared spans.
- Ordinary city routes and late elimination are already delivered slices; their
  remaining branches are listed specifically rather than declaring all routing or
  elimination absent. Version0.42 added knowledge reinitialization;0.43 now adds
  ordinary early military respawn, with other lifecycle callers still open.
- The exact DOS release/localization baseline, remaining global events and audio
  formats remain unresearched. Generic original Help remains missing despite
  production-only facts/help. No requirement was promoted to verified.

These are corrections to scope accounting, not two newly completed game systems.

## Current campaign blockers

| Priority | Finding | Implementation evidence / remaining outcome |
| --- | --- | --- |
| P0 | Finish civilization lifecycle. | Ordinary early/late military NPC loss, candidate RNG, paired settlers and failed replacement outcomes work. Starvation/non-military callbacks and the human cities/settlers defeat path now work. Close civil war, remaining native status/observer exceptions, exact interleaving and barbarian cleanup. |
| P0 | Make a campaign finish correctly. | Six of8 endgame requirements remain missing; defeat/retirement and ending-screen contracts are partial. Human defeat now freezes/saves and presents a functional summary. Restore conquest/retirement/year-limit decisions, native ending transitions and scoring; spaceship victory is a separate required path. `conquestReady()` is eligibility only. |
| P0 | Close remaining campaign AI/phase branches. | Ordinary local/fallback city assaults are integrated. Coarse/cache/task roles, engineering/naval/air planning, owner/city interleaving and observer masks remain open. |
| P1 | Complete world encounters and controls. | Specials, huts/barbarians, ZOC, Goto, home/disband and complete domain/nuclear exceptions remain. Existing shields/movement foundations do not close these contracts. |
| P1 | Complete governments and diplomacy. | Human revolution, ordinary peace/tribute/contact exist; rival/forced changes, negotiations, diplomats/caravans, political inputs and original scenes remain. |
| P1 | Complete screens and audio. | City MAP/VIEW/events, menus/advisors/reports/Civilopedia, Help/options, creation/discovery/wonder/endings and music/effects remain required. |
| P1 | Deliver the spaceship path. | Assembly/parts, launch/transit/capital consequences, arrival/space victory and its screens remain missing. |
| P2 | Close reference comparisons and compatibility. | Same-state whole-screen/input/audio comparisons, original save import, complete semantic extraction and full original reference games remain required for 1.0. |


The complete transfer sequence and the active delivery queue are in [ROADMAP.md](ROADMAP.md).
Remaining city-happiness research is retained in `city-happiness`; it no longer
occupies the immediate delivery queue unless an observed defect blocks normal play.

## Validation and audit limits

Local0.44 validation: required `build.ps1 -Test -Offline` **88/88 PASS**
(284.68s test execution). The lifecycle suite has1809 checks,90 native census/
defeat cases and18 starvation callbacks. Occupation UI covers18 replay/save/load
paths, including5 new starvation/defeat cases. Native-resource CLI scenarios and
Windows-render smoke pass. Independent Release build and final Windows/native-art
render pass; resource verification116/116 images,38 palettes,9 fonts,0 errors
(10 inherited palette associations still unverified). The source table audit matches68 advances,28 units,45
products and14 civilizations;8 parity-integrity tests and repository/schema checks
pass. These validate bounded paths, not the whole original ending sequence.

Backlog/schema integrity checks validate all current IDs/anchors. Generated scope
and reference evidence are linked per requirement. These checks establish the
recorded bounded paths; they do not certify every original branch or whole screen.
Published0.43 commitbd9460e CI43275831643 passed Windows in9m17s and Linux
in5m10s. The0.44 remote result is independent and must be checked on its published
commit; this document does not assume future CI success.

Broad systems remain open. Full original games have not been compared and none
of the121 whole contracts is verified. The partial native span index is not a
complete call graph or a byte/code coverage percentage. Original resources,
disassembly, captures and comparison reports remain ignored local data.
