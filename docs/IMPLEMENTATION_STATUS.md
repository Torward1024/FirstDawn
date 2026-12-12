# Implementation audit, updated 2026-12-12

**1.0.0** has **120 verified, 1 partial, 0 missing and 0 unresearched** requirements. The inventory covers 121 original-game contracts, 47 commands, 173 catalog entries, 52 effect keys and 24 native modules.

All eleven presentation contracts are verified. The 23-city advisor fixture adds 13 full-frame matches, including paginated reports and embassy dossiers. The primary six advisor screens and the losses sheet match the complete 1170 AD DOS frames. All 173 catalog entries, 52 effects and 47 commands now reference their verified behavior. [Presentation comparisons](PRESENTATION.md)

The DOS importer preserves separate national strength and troop counts, the direction of diplomatic contacts and the regional assessments used by rival councils. All 220 decisions in the ten installation slots and 80 in four industrial checkpoints agree with the resident council routine. The 1882 position occurs in both sets. The comparison covers 330 settlement targets and 5,120 regional values across the ten installation slots. Two turns from 3980 BC match all seven cities, treasuries, units, research balances, census and power samples. The 72 scenario replays preserve all 326 orders. Two fresh Roman campaigns reach defeat on turn 305 and calendar retirement on turn 650. All 1,001 orders produce identical state after a disk save and reload. The resident DOS code agrees on all 955 year changes and 957 retirement checks.

Ten DOS checkpoints pass native save transfers, historical replay and deterministic resumed turns. The original dispatchers consume 81 buffers and reproduce 1,234 replay entries. The same voluntary retirement order reaches the ending on the same turn from all ten checkpoints. The startup SDL test selects either source in a shared slot. Two new Earth campaigns were played in DOSBox. The Roman retirement on Prince matches the treasury, all seven capitals, final turn, score and rating. Losing the last Russian settlers on Emperor reaches defeat with two surviving rival capitals. Two Russian retirements match the original score screens and Hall of Fame, with 366 points and 36% in 1170 and 731 points and 14% in 1882. The loader preserves packed city defenders as well as the signed field tally. [DOS campaign comparisons](DOS_CAMPAIGNS.md)

The 1884 Russian launch reaches Alpha Centauri in 1893. All four events in 1886 match the DOS log in order, including both peace agreements, the Aztec Republic and the founding of Mecca. The Chinese government and the Aztec capture still diverge. The default continuation finishes at 737 points and 14%. Starting at the 1892 checkpoint reproduces the recorded 733 points and 14%. [Recorded flight and strict comparison](DOS_CAMPAIGNS.md#the-1884-russian-spaceflight)

Two controlled DOS endings also match. A rival Russian landing scores 146 for the Aztecs. Reaching the Emperor calendar limit scores four points before the new year’s city turns. The original save written after continuing records the next peace turn. All seven treasury balances and all 45 local trade amounts match the 1883 checkpoint.

Two DOS runs of the last assault on Babylon differ only in the barbarian roster bit. Both transfer the city and Alphabet. One ends in 1901 with 1,198 points and a 119% rating. The other returns the militia to play with all six towns under Russian control. Both are exercised through the DOS loader and normal orders. [Babylon comparison](CONQUEST.md#capture-of-babylon-in-1900)

The [roadmap](ROADMAP.md) owns delivery priorities. The [requirement inventory](parity.json) supplies the counts and the [generated comparison index](PARITY_STATUS.md).

Across six imported ending scenarios, the complete game state survives a disk
save before each of 27 commands and after each final outcome. This includes
both versions of Babylon, both Russian flight checkpoints, the Aztec loss and
calendar retirement.
The Windows suite passed all 156 tests, including a version check that runs without a DOS installation. The licensed checks cover 157 mounted resources and 116 images.
The Windows suite passed all 155 tests. The optimized executable verified 157 mounted resources, decoded all 116 images without errors and replayed both fresh campaigns.

## Verification by milestone

A delivered slice can be finished while its broader original-game requirement
remains partial. Each row records the evidence and remaining scope at the time of that milestone. The inventory below gives the current status.

| Delivered slice | Evidence | Broader work still open |
| --- | --- | --- |
| DOS campaigns (0.81) | Ten imported checkpoints, historical tribes, replay chronology, court view and twelve complete file-menu frames. City food and shield storage also follow both axes of a window resize. [DOS campaigns](DOS_CAMPAIGNS.md) | Remaining AI state and live new-game-to-ending comparisons. |
| VGA graphics, input and audio (0.80) | 4,048 terrain cases, 1,384 unit samples, 384 city samples, nine fonts, 116 images and five audio drivers. [Playable features and checks](PRESENTATION.md) | The return from exchanged technology through its discovery report, and the remaining advisor frames. |
| Advisors, reports and Civilopedia (0.79) | Six advisors, World reports, all six indexes, the Game menu and contextual help. [Information screen comparisons](INFORMATION_REPORTS.md) | Detailed presentation, input and audio comparisons continue in the next package. |
| Spaceships and every ending (0.78) | City delivery through a saved space victory, competing arrivals, loss of a palace, retirement, original scene and score comparisons. [Spaceflight](SPACEFLIGHT.md) | All eight requirements have comparisons. Full campaigns and remaining audio drivers are tracked separately. |
| Governments, wonders and global events (0.77) | The DOS comparisons cover 1,144 budget choices and cancellations, 168 wonder lookups, 225 pollution calculations, ten cabinets and seven speaker streams. [Governments and global events](GOVERNMENTS.md) | All 12 requirements have comparisons. |
| Diplomacy, espionage and caravan trade (0.76) | 195 DOS mission, theft, delivery and route cases, 98 court configurations, 29 speaker traces and playable mission and meeting scenarios. [Diplomatic campaign](DIPLOMACY.md) | All 15 requirements have comparisons. |
| All unit orders and combat outcomes (0.75) | Sixty DOS movement cases, both combat animation outcomes, six fallout boards, six speaker fingerprints, classic and improved routes, and occupation and saved military decisions. [Unit orders](UNIT_ORDERS.md) | All 19 requirements have comparisons. |
| Complete cities and the original city screen (0.74) | Four full 320×200 DOS frames, three transaction dialogs, 35 worker rosters, 72 celebration branches, 2,268 building choices, 936 industrial outputs and 299 panorama layers. [All seventeen city contracts](CITY_SCREEN.md) | Original ship placement, full campaigns and audio remain separate contracts. |
| Independent civilizations and rival turns (0.73) | Nine native year transitions, 18 councils, ten interventions, 36 spacecraft completions, 16 bomber scans and 17 missile selections. The UI replays a saved turn and palace choice. [All eleven requirements](INDEPENDENT_TURNS.md) | Player spacecraft controls and arrival, complete matched DOS campaigns and the remaining dedicated screen and audio contracts. |
| Sixteen classic rules | New-game rosters, saved research offers, calendar boundaries, city income and purchases, trireme losses, control probes, diplomat missions, caravans, warming and retirement. [Per-rule comparisons](CLASSIC_RULES.md) | Strategic opponent orders, the separate screen contracts and complete DOS campaigns. |
| Periodic barbarian attacks | 20 DOS formations and seven first orders. Rome and Ostia scenarios exercise land and sea raids, including a saved voyage and disembarkation. [Barbarian raids](BARBARIAN_RAIDS.md) | Contested beaches, subsequent pursuit, occupied cities and same-state DOS dialogs. |
| Tribal villages | 53 DOS encounters and seven placement masks, including a coastal raid on the Tenochtitlan campaign map. The SDL scenario saves while naming a tribal city, reloads and visits the remaining villages. [Tribal villages](TRIBAL_VILLAGES.md) | Full DOS dialog captures. |
| Coastal sightings and reports | 61 DOS encounters, four consecutive moves and 15 fleet assignments. Another 42 encounters compare head selection, wakeups and fleet icons. The Ostia watch saves mid-approach and brings the Roman settlers back to port. [Coastal sightings](COASTAL_SIGHT.md) | Special observer flags, obstructed coast route comparisons and complete DOS owner turns. |
| Naval reconnaissance and island selection | 23 DOS frontier cases, 64 candidate scores, 12 contact cases and six open-water traces. Two campaigns cover a contested coast, landing Roman settlers, a rival colony and a saved patrol. Both the U key and the Orders menu land a passenger in SDL. [Frontier patrol](NAVAL_PATROL.md) | Remaining strategic target priorities and long-distance routes around obstructed coasts. |
| Air campaign | Five playable encounters cover city and carrier launches, fighter interception, bomber strikes, moving and sunk decks, a captured airfield, fuel loss and a saved return. Forty DOS decisions cover fuel service, landing, recall, base choice and spotted bombers. [Cases and controls](AIR_CAMPAIGN.md) | Exact observer flags, strategic bomber targets, original battle graphics and sound. |
| Rival sea campaign | Ur supplies a three-passenger convoy. One branch delivers a colony with a cruiser escort, another loses ship and crew to a Roman attack. The Ostia scenario joins naval bombardment and cavalry occupation. Native comparisons cover ship signals, target scores, carrier movement and trireme risk. Save/load covers the crossing, escort and interrupted landings. [Cases and controls](NAVAL_CAMPAIGN.md) | Original battle graphics and sound, mixed stack ordering and a matched full DOS campaign. |
| Civilization and city order | Four DOS dispatcher traces and six human input traces. Saved meetings on either side of the year change, production before human movement, roster-slot input order, confirmation and partial movement on load. | Barbarian dispatch, other owner services and all modal branches. |
| Rival settler engineering | 25 DOS cases cover local project selection, field movement and work counters. The Ur scenario checks five turns of irrigation followed by two of road work. Two meeting checkpoints cover both sides of the worker slot. | Remote engineering assignments. |
| Terrain resources | 17 DOS placement masks, ten world and city sprites, the grassland shield mark, 4,664 worked-yield comparisons and an interactive worker assignment in Ostia. [Tables and scenario](TERRAIN_RESOURCES.md) | The terrain-special requirement is verified. Broader worker allocation, city phases and whole-screen comparisons remain open. |
| Rival unit order | Seven mixed settler/militia reference traces compare first sight, movement and RNG. Four allocator cases check reuse. Model tests cover sleep, fortification, wide slots, old saves and continuation. | Remaining strategic orders, air target selection and native observer masks. |
| Owned executable's catalog fields | Native table checker matches 68 advances, 28 units, 45 products and 14 civilizations; checked again in this audit. | Complete behavior/effects of every catalog entry. |
| Standalone SCRP integration and pinned builds | Separate runtime repository, lock file, managed cache, synchronization and override tests. | Future reusable facilities and full game-level resource/audio coverage. |
| Player production-completion decision | Completed improvements/wonders retain their order, flash CHANGE, queue city decisions and survive save/load; production completion/UI tests. | Full city phase order, completion presentation and rival special completions. |
| Basic Rename/R path | Confirm/cancel, UTF-8 editing, ownership/byte validation and saved names; model and SDL replays. | Native cursor/overwrite/Delete editing, founding presentation and default-name sequence comparison. |
| Native city presentation regions and responsive layout | Original bindings/palette, panel input/resize coverage and a matching-state HAPPY pane with 10,773 identical pixels. | Entire city in the same DOS state, MAP/VIEW, city events and all unit/support details. |
| Mood normalization and building-knowledge branches | 80 normalization cases and 192 building/knowledge/wonder cases match owned executable results; cause masks, owners, custom rules and saves tested. | Military/away-unit cases, every government/wonder interaction, celebrations and riots. |
| Continued peaceful rival settlement | 136 native score cases; two-owner production, 100-turn synthetic/generated games, saved continuation, fog independence and bounded free-rail movement. | Engineering/strategic/naval paths and full native owner scheduling. |
| Rival city garrisons and peaceful land patrols | 158 native guard decisions, 256 roaming scores and 66 defensive task, guard request and assignment cases. A field sentry relieves a frontier town or an isolated settler. A lone attacker waits for a city guard. | Native observer masks, remaining mission sources and full owner scheduling. |
| Favorable adjacent rival attacks and action replay | 192 native estimates and 160 scores; city-destruction/peace/save/overflow checks, three SDL replays and a generated 100-turn game with 16 battles. | Remaining diplomatic branches, distant targets, full native effects/sound/visibility/phase timing. |
| Ordinary rival city occupation | 908 model checks, 96 native advance selections and 20 empty-city scores. Owner treasury/knowledge, capital/home/cargo, replay and saved contact continuation, three SDL paths and CLI replay. | Remaining task/production branches, native cached totals, capital/lifecycle effects and full conquest presentation. |
| Ordinary city missions and routes | 384 native task and fallback cases, 104 cold searches, a 260-sector land graph and two complete distant assault traces. Weighted and DOS-compatible routes reach the city after a saved turn or obstruction. | Other strategic task sources, obstructed sea routes, strategic air targets and remaining owner phases. |
| Late rival military elimination | 120 native gates and16 unit/exploration cleanup cases; saved history/technology choice/contact continuation and3 additional SDL paths. | Remaining initializer/status/observer exceptions, barbarian cleanup and original ending/score/popup flow. |
| Discovery origins and late replacement knowledge | 3121 checks,64 native grant-metadata cases and 64 complete borrowing loops; exact borrowing RNG, dead-slot count reset, saved capture choice, legacy unknowns, Great Library effects, wide counters and rollback. | Other replacement initializer exceptions and global status bits. Per-recipient sources and the original discovery sequence are covered by the opening campaign comparison. |
| Ordinary early military replacement | 41 native candidate-search/refusal fixtures; paired identities, new settlers, cached sites, success/no-site/reused/late outcomes, saved choices/contacts and three SDL replay paths. | Barbarian cleanup, native status/source/observer exceptions, non-military loss, human outcomes and original ending presentation. |
| Starvation and human defeat | 90 native settler-census/defeat cases and18 starvation callbacks; nullable loss attribution, frozen/saved human result, carried/sleeping founders, saved contacts and5 additional SDL paths. | Original ending artwork, score, continuation and exact owner/city phase interleaving. |
| Power standings and capital partition planning | 40 standings, 90 cost factors, 96 capture gates and 40 partitions with palace choices. Saved ranks adjust rival food and shield costs in play. | Native region grouping and the population adjustment word. |
| Civil war during capital capture | 14 native identity cases, nine inheritance/plunder cases and seven unit outcomes. Human/rival capture, slot reuse, fallback palace, cargo and saved continuation run through the game. | DOS stack-link order, hidden diplomatic/observer fields, phase interleaving and exact announcement graphics. |
| Conquest ending and score | Sixteen native slot masks and 27 closing rounds and totals. Campaign and SDL coverage includes the final assault, capture reward, replacement, starvation and save/reload. | Space victory, original conquest artwork and full historical presentation. |
| Voluntary retirement and the final year | 60 native calendar cases and two direct menu dispatches. The campaign and SDL tests cover the warning, saved choice, finish/continue, same-date conquest and later score suppression. | Ending artwork and whole-sequence DOS comparisons. |
| Civilization score and rating | 70 native score/rating cases and 20 peace-clock transitions. Model, scenario and SDL paths cover the real city calculation, saved final-year choices, later conquest, numeric bounds and migration. | Playable spaceflight and exact human/rival scheduling. |
| Hall of Fame and historical ranking | 71 DOS ordering, clear, display and comparison cases. DOS data import, persistent and simultaneous results, replayed saves, readable standings and postgame screens are covered. | Historical artwork and the palace award event for zero-score comparisons. |
| Historical campaign replay | Four working choices, saved chronology, territory, census, world-map text export, and 124 numeric DOS comparisons. | Future event sources, exact timing and a matched full-campaign presentation. |
| PowerGraph and civilization score report | Twelve recording cases, eleven sets of graph segments, 22 VGA line rasters, a matched 120-turn graph frame and five score layouts. The 147-point Rome score frame matched outside its portrait and wonder artwork. Live World reports, legacy history gaps, dense citizen rosters and scored ending order are covered. | Score portrait and wonder pixel comparison, ending artwork and palace awards. |
| Incremental test builds and queued-confirmation guard | Shared CMake libraries, full 88-test suite, cached no-work rebuild; deterministic zero-replay regression and10 occupation/13 production UI cases. | Complete original input/modal/sound timing and general Help/options remain open. |
| Ordinary land sightings and paused rival turns | 36 original domain/terrain cases, saved RNG/path comparisons with uninterrupted turns, SDL continuations across the year change and CLI replay. | Observer/domain exceptions and AI-to-AI meetings. |
| Diplomatic reception | 36 native eligibility cases; pre-combat human land reception, saved decisions/stages and six SDL input replays. | Native sight/domain exceptions, attitudes/reputation and full meeting branches. |
| Ordinary peace/tribute meetings and static portraits | 192 native assessment cases; peace/Senate/tribute responses, enforced treaties, saved payment/signature/contact delay; six SDL replays and synthetic palette pixels. | Hidden reserves/rankings, late political branches, exchanges, native owner scheduling, guards/animations/audio and whole-scene comparisons. |
| Voluntary human government changes | 64 native phase decisions, prerequisite/Pyramids choices, effects, saved waiting/mandatory state and seven SDL replays. | Rival choices, coups/discovery offers, exact owner/city scheduling and original revolution presentation. |
| Existing owner economy/research paths | Separate treasuries, rates, growth/production stores and rival research/budget choices have model/native comparisons and continuation tests. | Full owner scheduling, strategic decisions, transitions and remaining native economic branches. |

## Complete requirement coverage by area

| Area | Verified | Partial | Missing | Unresearched |
| --- | --- | --- | --- | --- |
| Startup through the first research decision | 17 | 0 | 0 | 0 |
| Independent civilizations and rival turns | 11 | 0 | 0 | 0 |
| Complete cities and the original city screen | 17 | 0 | 0 | 0 |
| All unit orders and combat outcomes | 19 | 0 | 0 | 0 |
| Diplomacy, espionage and caravan trade | 15 | 0 | 0 | 0 |
| Governments, wonders and global events | 12 | 0 | 0 | 0 |
| Spaceships and every ending | 8 | 0 | 0 | 0 |
| Advisors, reports and Civilopedia | 5 | 0 | 0 | 0 |
| Close graphics, input and audio comparisons | 11 | 0 | 0 | 0 |
| Persistence and full-game release validation | 5 | 1 | 0 | 0 |

The inventory tracks 47 commands. Home, disband, retirement, year-limit decisions, research choices, purchases, wonder assistance, embassy, investigation and sabotage have comparisons. Embarkation and unloading have cargo, landing and SDL comparisons. All six fitting choices and launch have DOS comparisons, including a World-menu flight and a saved arrival.

## Corrections to the November 6 baseline

- City-event comparisons now cover production completion, growth, disorder, celebration and starvation. Version 0.74 completed the city package.
- The control-flow inventory covers all 23 overlays and the resident gameplay interval from `0x0181c` to `0x20588`. It follows 15,992 transfers across 436 functions. The 29 image regions cover the device layer, runtime, overlay window and shared data. The licensed check validates all 2,517 relocations. [Native comparison](PARITY.md#native-control-flow)
- Version 0.46 added civil war during capital capture. Version 0.75 compares the successor, city and unit partition, both palaces, stack order and continuation after saving.
- Overlay07's module status now reflects its existing inspected/compared spans.
- Version 0.42 added knowledge reinitialization and 0.43 added early military respawn. Version 0.75 covers elimination across military and starvation losses, founder survival, replacement and conquest.
- The supported DOS executable and the Tenochtitlan save and screen now have repeatable checks. The driver headers and climate logic are identified. The remaining sound drivers and complete campaign comparisons are tracked in the compatibility package.

## Open campaign comparisons

| Priority | Finding | Implementation evidence / remaining outcome |
| --- | --- | --- |
| P1 | Extend the industrial replay. | Both peace agreements match. Trace the Chinese government choice and the Aztec assault, including earlier orders, production and random draws. |
| P1 | Record additional complete games. | Compare matched player inputs from new games through conquest, calendar retirement and both space outcomes. The native title-to-ending pairs cover retirement and defeat. The other endings have controlled DOS comparisons. |


The complete transfer sequence and the active delivery queue are in [ROADMAP.md](ROADMAP.md).
All seventeen city contracts have comparison records. [City management](CITY_SCREEN.md)

## Validation and audit limits

All 146 Windows tests passed in 325 seconds for version 0.76. The Release executable replayed foreign missions, a peace agreement, tribute and interrupted negotiations. The licensed installation matched 195 rule cases, 196 court frames and 29 IBM speaker streams. The input replays established an embassy, consulted intelligence, inspected a foreign city and confirmed a caravan payment. Resource verification decoded 116 images, 38 palettes, nine font sets, six combat sounds and 29 diplomatic cues with zero errors. Ten images still use unverified inherited palettes. [Comparison method and reproduction](DIPLOMACY.md)

Version 0.75 passed all 146 Windows tests. The Release executable completed carrier, coastal assault, sentry, occupation and civil-war scenarios. The DOS probes reproduced 60 movement results, 38 combat drawing calls, six fallout boards and six IBM speaker streams. The installed-resource check decoded 116 images, 38 palettes, nine font sets and six combat cues with zero decode errors. Ten images still use an unverified inherited palette. [Unit orders and combat comparisons](UNIT_ORDERS.md)

Version 0.74 passed all 145 Windows tests, including 66 city input replays. The Release build matched four complete Moscow frames, three transaction dialogs and the Tenochtitlan HAPPY pane. The two-city replay checks allocation, famine, production, automatic orders and save continuation. The resource check decoded all 116 images, 38 palettes and nine fonts with zero errors. Ten images still have unverified inherited palettes. [City comparisons](CITY_SCREEN.md)

Version 0.73 passed all 144 local Windows tests. The Release executable completed six scenarios covering owner order, interrupted unit turns, a Babylonian human turn, a pirate landing, a frontier patrol and coastal scouting. The menu and minimap border matched all 2,816 sampled DOS pixels. Resource verification decoded 116 images, 38 palettes and nine font sets with zero errors. Ten images retain an unverified inherited palette. [Independent turn comparisons](INDEPENDENT_TURNS.md)

Version 0.68 passed all 132 local Windows tests. The release executable completed
the Babylon diplomat and caravan scenario. Its resource check decoded 116 images,
38 palettes and nine font sets. Ten images still have an unverified inherited
palette. The paired DOS save and screen matched the Tenochtitlan reference.
[Campaign validation and the 34-requirement checkpoint](CAMPAIGN_MISSIONS.md)

Version 0.60 compares 30 local defense decisions, two consecutive assignment
passes and eight human/rival city-reserve cycles with DOS. In the five-turn Ur
scenario the field phalanx reaches the irrigated tile and the fortified unit
stays in town. Save/load tests cover the request and the march to its fixed tile.
All 105 tests passed locally on Windows in 362 seconds.
[Escort and reserve evidence](RIVAL_MISSIONS.md#settler-protection-and-city-reserves)

Version 0.59 compares 64 local settler decisions and 40 tile shield yields
with DOS. Saving a meeting before or after a working settler's slot gives the
same counters and tile changes on resume. The Windows suite passed all 104
tests in 300 seconds, including the seven-turn Ur scenario.

Version 0.58 compares the human keyboard requests and movement values across
two DOS rounds. The playable model covers outgoing and incoming meetings,
an incoming checkpoint at the configured turn limit and legacy queues. The SDL
test loads both meetings, then sends Space. The new militia spends its movement
and the chariot retains its full allowance. All 103 Windows CTest cases passed
locally. The release executable rendered the incoming emissary with the
installed DOS graphics.
[Reference comparison](ORIGINAL_LOGIC.md#when-the-player-gets-control)

Version 0.57 compares the original land graph, projected endpoints, local
field reuse and every move to capture in two synthetic assaults. Each matched
DOS route takes 12 turns with the chariot's normal movement. The weighted
route takes 11. The player GoTo order also passes the flooded tile in
11 movement allowances. All 102 Windows CTest cases passed locally, and the
release executable ran and rendered the assault with the installed DOS assets.
[Distant land assault](TRAVEL_ORDERS.md#distant-land-assault)

In 0.56 seven combined settler and militia turns reproduce the DOS slot scan,
movement allowance, first sighting and RNG on a controlled map. Tests compare
the finished state after a saved encounter with an uninterrupted turn and
exercise legacy queues and allocations beyond the DOS table.
[Unit turns](ORIGINAL_LOGIC.md#unit-slots-within-a-rival-turn)

In 0.55 four DOS traces establish the outer owner and city scan order. Model
checks cover consecutive settler and military meetings in both orders, production
at a saved meeting, capture before production, a later human slot and loading
a previous global military queue. All 100 Windows CTest cases passed locally.
[Turn order](ORIGINAL_LOGIC.md#civilization-and-city-turn-order)

In 0.54 the DOS city scan and military planner supply eight vacancy cases,
28 guard decisions and 30 defensive assignments. Game-level checks cover
competing towns, sentry wakeup, carried requests, peace, a saved meeting,
ownership changes and loading earlier rules. [City missions](RIVAL_MISSIONS.md)

The 0.53 route fixture records both DOS direction sequences on the same two-road
map. The weighted path saves one turn with a chariot. Model and SDL checks cover
saved destinations, both input methods and a distant rival assault.
[Travel orders](TRAVEL_ORDERS.md)

The 0.52 fixtures execute the DOS recording and plotting routines and the
score renderer on supplied positions. They cover a 600-turn boundary, an
incomplete interval, a 510-citizen empire and the 147-point Rome example.
SDL input tests open World by mouse and keyboard, dismiss reports and reach
the saved final-year choice and Hall of Fame. [Campaign reports](CAMPAIGN_REPORTS.md)

The 0.51 replay fixture contains 19 native calendar cases and 105 territory
samples. Campaign tests cover saved and legacy histories, first production,
census, territorial changes, wonder and government events, treaty signing and
the text report. SDL tests cover both speeds, export and the ending gates.
[Historical replay](HISTORICAL_REPLAY.md)

The 0.50 Windows build passed all 95 CTest cases. The Hall of Fame fixture
contains 71 numeric DOS comparisons. The Windows release displays the Rome
scenario's historical figure and the player's original standings. SDL tests
exercise score insertion, clear, reload and post-deadline continuation.
[Hall of Fame](HALL_OF_FAME.md)

The 0.49 Windows build passed all 94 CTest cases. Its numeric fixture covers
70 DOS score and rating cases and 20 peace-counter transitions. The standalone
Windows game displays 147 points and a 2% rating in the Rome scenario. Campaign
tests preserve the score through save/load, extended play and a later conquest.
[Civilization score and rating](CIVILIZATION_SCORE.md)

The 0.48 Windows build passed all 93 CTest cases. The retirement fixture
contains 62 DOS comparisons. Five additional SDL paths exercise the Game
menu, warning, both final-year choices, save/load and queued input. The model
also reloads extended play on a modded calendar that repeats the deadline
year. [Retirement and continued play](RETIREMENT.md)

The 0.47 Windows build passed all 92 CTest cases. The native fixture covers
eight surviving-slot masks and 27 closing-round
and total-score cases. Integration tests exercise civil-war succession, battle
razing, starvation, replacement, legacy migration, extended counters and both
SDL final-assault paths. [World conquest](CONQUEST.md)

The 0.46 Windows build passed all 91 CTest cases. The new fixture contains
30 numeric DOS comparisons. Gameplay and SDL regressions cover both captors,
the announcement, replay deltas, multiple successive occupants of a slot,
research inheritance through the Great Library and saved continuation.

The 0.45 Windows build passed all 90 CTest cases, including 266 numeric
comparisons with DOS routines. The state tests cover save migration, replay,
rank-based food and production costs, and read-only capital partition queries.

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

At this milestone terrain resources closed one of the 121 contracts. The native index then covered only selected spans. The current inventory above records the subsequent executable mapping and campaign comparisons. Original resources, disassembly, captures and comparison reports remain ignored local data.
