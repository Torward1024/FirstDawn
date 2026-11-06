# Implementation audit: 2026-11-04

Current build: FirstDawn 0.41.0; coverage audited from the published 0.35.0
baseline (`f4e2ff4`) and updated for government transitions, peace meetings and saved sight-contact pauses and ordinary rival occupation and ordinary city missions/routes (updated 2026-11-06). This review checks all 121 current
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
| Favorable adjacent rival attacks and action replay | 192 native estimates and 160 scores; city-destruction/peace/save/overflow checks, three SDL replays and a generated 100-turn game with 16 battles. | Remaining diplomatic branches, distant targets, full native effects/sound/visibility/phase timing. |
| Ordinary rival city occupation | 908 model checks; 96 native advance selections and 20 empty-city scores; owner treasury/knowledge, capital/home/cargo, replay and saved contact continuation; three SDL paths and CLI replay. | Distant targets/routing, native cached totals, remaining production/mission branches, capital/lifecycle effects and full conquest presentation. |
| Ordinary city missions and routes | 384 native priority/assignment/insertion/fallback cases and104 corrected cold searches; city-slot/destination persistence, model assaults, saved meetings and3 additional SDL paths. | Coarse waypoints, cache reuse, other task sources/roles, native slots/reserves and complete owner scheduling. |
| Late rival military elimination | 120 native gates and16 unit/exploration cleanup cases; saved history/technology choice/contact continuation and3 additional SDL paths. | Earlier replacement/initializer RNG, non-military loss, human defeat, civil war and original ending/score/popup flow. |
| Ordinary land sightings and paused rival turns | 36 owned-code domain/terrain cases; 251 model checks, saved RNG/path comparison with an uninterrupted turn, four SDL continuations and CLI replay. | Native owner/city interleaving, observer/domain exceptions, AI-to-AI meetings and complete original timing. |
| Diplomatic reception | 36 native eligibility cases; pre-combat human land reception, saved decisions/stages and six SDL input replays. | Native sight/domain exceptions, attitudes/reputation and full meeting branches. |
| Ordinary peace/tribute meetings and static portraits | 192 native assessment cases; peace/Senate/tribute responses, enforced treaties, saved payment/signature/contact delay; six SDL replays and synthetic palette pixels. | Hidden reserves/rankings, late political branches, exchanges, native owner scheduling, guards/animations/audio and whole-scene comparisons. |
| Voluntary human government changes | 64 native phase decisions, prerequisite/Pyramids choices, effects, saved waiting/mandatory state and seven SDL replays. | Rival choices, coups/discovery offers, exact owner/city scheduling and original revolution presentation. |
| Existing owner economy/research paths | Separate treasuries, rates, growth/production stores and rival research/budget choices have model/native comparisons and continuation tests. | Full owner scheduling, strategic decisions, transitions and remaining native economic branches. |

These are the useful results already delivered. Fully closing a broad inventory
requirement requires all its acceptance clauses, original branches and screens.
The current inventory has **0 verified, 77 partial, 40 missing and 4 unresearched**
requirements. These counts describe coverage categories; they are not a game
completion percentage.

## Complete requirement coverage by area

| Area | Verified | Partial | Missing | Unresearched |
| --- | --- | --- | --- | --- |
| Startup through the first research decision | 0 | 14 | 2 | 1 |
| Independent civilizations and rival turns | 0 | 8 | 3 | 0 |
| Complete cities and the original city screen | 0 | 16 | 1 | 0 |
| All unit orders and combat outcomes | 0 | 13 | 6 | 0 |
| Diplomacy, espionage and caravan trade | 0 | 4 | 11 | 0 |
| Governments, wonders and global events | 0 | 8 | 3 | 1 |
| Spaceships and every ending | 0 | 0 | 8 | 0 |
| Advisors, reports and Civilopedia | 0 | 2 | 3 | 0 |
| Close graphics, input and audio comparisons | 0 | 8 | 2 | 1 |
| Persistence and full-game release validation | 0 | 3 | 2 | 1 |

All 38 declared commands are accounted for: 27 have partial implementations and
11 remain missing. A declared enum/parser option does not make an action usable.
For example, explicit Embark, Trade, HelpWonder, diplomat actions,
ShipPart and Launch still lack their complete command implementations.
Automatic movement/loading foundations are tracked separately from explicit orders.

## Current campaign blockers

| Priority | Finding | Implementation evidence / remaining outcome |
| --- | --- | --- |
| P0 | Full rival planning remains incomplete after the settlement delivery. | Continued peaceful land settlement now works through `advanceRivalSettlers()` in [GameRivals.cpp](../src/game/GameRivals.cpp). Engineering priorities, density/join decisions, naval settlement and the full strategy/phase dispatcher remain open. |
| P0 | Rival military operations are incomplete. | Continued founding, city guards, local patrols and favorable adjacent attacks/replay exist. Adjacent empty-city occupation now transfers control and rewards to the correct owner. Remaining routing/task branches, native per-unit visibility, fleet/air operations, remaining capture/lifecycle effects and complete phase order remain open. |
| P0 | Full contact and diplomacy remain incomplete. | Saved human land reception now leads to ordinary peace/tribute/Senate decisions and static native portraits; agreements and contact deferral persist. Ordinary sightings now pause and resume the current rival movement phases. Native sight/domain exceptions, AI-to-AI meetings, full owner scheduling, negotiations/politics and animated scenes remain open. |
| P1 | Government transitions remain partial. | Voluntary human revolution/choice and existing effects are playable. Rival decisions, coups/discovery offers, native owner/city timing and original revolution scenes remain open. |
| P0 | A complete game cannot reach original victory/defeat/scoring. | All eight endgame requirements remain missing; elimination/civil war and their consequences also need restoration. |
| P1 | Important world encounters and unit controls are incomplete. | Grassland/river shield adjustments exist; special resources, huts, barbarians, Goto, home/disband and ZOC still need their missing rules, controls and feedback. |
| P1 | Full original screens and audio remain open. | MAP/VIEW, menus/reports/Civilopedia, creation/discovery and event/ending screens require restoration. Audio formats need investigation before playback bindings can be completed. |
| P2 | Existing paths need their remaining detailed comparisons. | Happiness edges, native text editing, graphics/input timing, original-save import, semantic-map coverage and full reference games remain explicit requirements. |

The complete transfer sequence and the active delivery queue are in [ROADMAP.md](ROADMAP.md).
Remaining city-happiness research is retained in `city-happiness`; it no longer
occupies the immediate delivery queue unless an observed defect blocks normal play.

## Validation and audit limits

Current local CTest validation passes **80/80** suites, including model, SDL,
backlog and Git-bootstrap coverage. The government slice passes 662 model checks
with 64 native phase cases and seven SDL replays. Older tactical attacks retain
352 native numeric cases and a 100-turn saved-continuation campaign. Reception
retains its 272 model checks, 36 native cases and six SDL replays. Peace adds
288 model checks with 192 native assessments, six SDL replays, synthetic palette
pixels and a command-line treaty/attack-denial scenario. Sight-contact continuation
adds 251 model checks with 36 native gates, four SDL paths and a two-owner CLI replay.
UI replay barriers synchronize save/load before the next input; the final full
CTest run passes all 80 suites.

Occupation adds 908 model checks with 116 isolated native cases, three SDL paths
and a CLI replay. The required PowerShell -Test -Offline run passed all suites;
the final model/renderer checks and standard game build also pass separately.
Native-art rendering and resource verification passed. The previous0.38.0 CI run
41872103430 succeeded; current CI remains separate from local validation. See
[GOVERNMENTS.md](GOVERNMENTS.md), [DIPLOMACY.md](DIPLOMACY.md),
[RIVAL_ATTACKS.md](RIVAL_ATTACKS.md) and [RIVAL_OCCUPATION.md](RIVAL_OCCUPATION.md) for bounded scopes and outstanding branches.
Original catalog fields were checked with the owned executable's local table
audit; JSON schemas and the backlog checker also pass. These results establish
individual paths, not complete native-game parity.

The inventory is a structured scope ledger. Exhaustive extraction is still open:
`native-semantic-map` is unresearched, and `full-games` is missing. Newly discovered
branches must be added to the ledger and can change its counts. Original DOS
resources, private disassembly, captures and comparison reports remain local.
