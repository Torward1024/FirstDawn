# Implementation audit: 2026-11-04

Baseline: FirstDawn 0.35.0 (`f4e2ff4`), checked against current source and tests. This review checks all 121 current
acceptance descriptions, implementation/test anchors and the major campaign
blockers. The [roadmap](ROADMAP.md) defines delivery priorities;
[PARITY_STATUS.md](PARITY_STATUS.md) lists every requirement and its full contract.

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
| Favorable adjacent rival attacks and action replay | 192 native estimates and 160 scores; city-destruction/peace/save/overflow checks, three SDL replays and a generated 100-turn game with 16 battles. | Contact/war dialogs, distant targets, rival occupation, full native effects/sound/visibility/phase timing. |
| Diplomatic reception | 36 native eligibility cases; pre-combat human land reception, saved decisions/stages and six SDL input replays. | Full native leader scenes, sight/rival-turn contact scheduling, peace/war offers and negotiations. |
| Existing owner economy/research paths | Separate treasuries, rates, growth/production stores and rival research/budget choices have model/native comparisons and continuation tests. | Full owner scheduling, strategic decisions, transitions and remaining native economic branches. |

These are the useful results already delivered. Fully closing a broad inventory
requirement requires all its acceptance clauses, original branches and screens.
The current inventory has **0 verified, 71 partial, 46 missing and 4 unresearched**
requirements. These counts describe coverage categories; they are not a game
completion percentage.

## Complete requirement coverage by area

| Area | Verified | Partial | Missing | Unresearched |
| --- | --- | --- | --- | --- |
| Startup through the first research decision | 0 | 14 | 2 | 1 |
| Independent civilizations and rival turns | 0 | 7 | 4 | 0 |
| Complete cities and the original city screen | 0 | 16 | 1 | 0 |
| All unit orders and combat outcomes | 0 | 13 | 6 | 0 |
| Diplomacy, espionage and caravan trade | 0 | 3 | 12 | 0 |
| Governments, wonders and global events | 0 | 6 | 5 | 1 |
| Spaceships and every ending | 0 | 0 | 8 | 0 |
| Advisors, reports and Civilopedia | 0 | 1 | 4 | 0 |
| Close graphics, input and audio comparisons | 0 | 8 | 2 | 1 |
| Persistence and full-game release validation | 0 | 3 | 2 | 1 |

All 38 declared commands are accounted for: 25 have partial implementations and
13 remain missing. A declared enum/parser option does not make an action usable.
For example, Government, explicit Embark, Trade, HelpWonder, diplomat actions,
Peace, ShipPart and Launch still lack their complete command implementations.
Automatic movement/loading foundations are tracked separately from explicit orders.

## Current campaign blockers

| Priority | Finding | Implementation evidence / remaining outcome |
| --- | --- | --- |
| P0 | Full rival planning remains incomplete after the settlement delivery. | Continued peaceful land settlement now works through `advanceRivalSettlers()` in [GameRivals.cpp](../src/game/GameRivals.cpp). Engineering priorities, density/join decisions, naval settlement and the full strategy/phase dispatcher remain open. |
| P0 | Rival military operations are incomplete. | Continued founding, city guards, local patrols and favorable adjacent attacks/replay exist. Distant targets, native per-unit visibility, rival occupation, fleet/air operations and complete phase order remain open. |
| P0 | Full contact and diplomacy remain incomplete. | Human land encounters have a saved Yes/No reception and contact interval; explicit visible-unit reception also works. Native leader scenes, sight/rival-turn contacts, negotiations and agreement commands remain open. Treaty pairs persist and are enforced. |
| P0 | Government progression is unavailable in ordinary play. | Six government effect sets, prerequisite checks and saved owner governments exist, but the Government command is unsupported. Voluntary revolution, anarchy completion and the human chooser are the next delivery block. |
| P0 | A complete game cannot reach original victory/defeat/scoring. | All eight endgame requirements remain missing; elimination/civil war and their consequences also need restoration. |
| P1 | Important world encounters and unit controls are incomplete. | Grassland/river shield adjustments exist; special resources, huts, barbarians, Goto, home/disband and ZOC still need their missing rules, controls and feedback. |
| P1 | Full original screens and audio remain open. | MAP/VIEW, menus/reports/Civilopedia, creation/discovery and event/ending screens require restoration. Audio formats need investigation before playback bindings can be completed. |
| P2 | Existing paths need their remaining detailed comparisons. | Happiness edges, native text editing, graphics/input timing, original-save import, semantic-map coverage and full reference games remain explicit requirements. |

The complete transfer sequence and the active delivery queue are in [ROADMAP.md](ROADMAP.md).
Remaining city-happiness research is retained in `city-happiness`; it no longer
occupies the immediate delivery queue unless an observed defect blocks normal play.

## Validation and audit limits

Baseline validation: all 69 CTest cases passed across the full run and final
three fixture/report reruns. The required PowerShell test run passed its model,
SDL and backlog checks; its final seven Git bootstrap tests passed when resumed
outside the Windows sandbox. The standard game build passed. CI
[41808469448](https://github.com/Torward1024/FirstDawn/actions/runs/41808469448)
also completed successfully for `f4e2ff4`.

The latest reception slice has 272 model checks, including 36 native numeric cases,
and six SDL input replays. Earlier tactical attacks have 352 native numeric cases
and a 100-turn saved-continuation campaign. These are bounded comparisons, not
proof of full-game parity. See [DIPLOMACY.md](DIPLOMACY.md) and
[RIVAL_ATTACKS.md](RIVAL_ATTACKS.md). Original catalog fields were checked again
with the local table audit. JSON schema/backlog checks remain independent of
original assets.

The inventory is a structured scope ledger. Exhaustive extraction is still open:
`native-semantic-map` is unresearched, and `full-games` is missing. Newly discovered
branches must be added to the ledger and can change its counts. Original DOS
resources, private disassembly, captures and comparison reports remain local.
