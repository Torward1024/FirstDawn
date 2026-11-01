# Roadmap

My first goal is complete reproduction of DOS Civilization. Expansions follow
verified original behaviour, with parameters and caps exposed as JSON.

## Release milestone

Version 1.0.0 requires all original Civilization gameplay systems and complete
play from civilization selection through every original victory/defeat condition.
The integrated game must be validated against the identified DOS version; complete
catalogs or isolated working systems do not satisfy this milestone. Original
resources continue to come from the user's copy. Gameplay extensions follow
original parity. Until this milestone is met, development versions remain 0.x,
including 0.10.0, 0.11.0 and later releases after 0.9.0.

## Current ranked plan

The [parity strategy](PARITY.md) defines extraction, evidence and release gates.
The [generated backlog](PARITY_STATUS.md) is the current ranked checklist; its
single source of truth is [parity.json](parity.json). CI checks every current
command, catalog entry and effect key against that inventory. Unknown native
regions remain explicit research tasks.

Current work is the original city interface. Owner finance, initial money/rates,
rival budgets/research and manual building sales have bounded implementations and
native comparisons. Production choices now use the original gray texture, turn
estimates and A/D/M, with catalog information and unit previews. The city now has
its native-size blue layout, building thumbnails, population/resource rows and
food/shield stores and a Rename/R dialog with save persistence and UTF-8 input.
HAPPY now shows native stages and cause icons, with corrected mood normalization
and numeric executable comparisons. Building content now follows the owner's
knowledge, including the native Temple/Oracle and Cathedral/Chapel conditions.
Next complete remaining happiness-rule and
same-state visual comparisons, the original MAP page and separate VIEW panorama.
Full native name editing, help pages and remaining economic
phase comparisons stay open. Special-unit completion/missions, nuclear selection, scheduled strategy
updates, further expansion and strategic orders follow. Startup still has open native
flow and presentation comparisons. The full city screen, remaining orders,
diplomacy/trade, global systems and endings follow in dependency order. Native
screens, graphics and input ship with each block.

The existing JSON caps default to unlimited money, cities and units. Add an
advanced-settings interface with unlimited, custom and verified original-limit
presets; preserve the choice in saved games. Do not reintroduce DOS counter widths.

The milestone notes below are historical increments, not current full-system
completion claims. All original gameplay, interfaces, graphics and sound remain
required for 1.0.0. Generic facilities belong in SCRP; Civ rules, screen flows,
native decoders and JSON content belong in FirstDawn.

## Available: first city (0.2.0)

- Pinned shared SCRP runtime and original resource laboratory.
- Settler movement/exploration, turn changes, founding/naming a city and saves.
- Layered terrain, native settler/city graphics and original population digits.
- JSON rules, visual bindings and optional limits; independent command scenarios.
- A memorial easter egg for my father, George Rudnitskij.

This is a development slice, not a complete game. Parts of map finalization and the menus
are scaffolds. Text uses native fonts and localization. Wall state has visual
support; wall construction remains future work.

## Available: localization and native fonts (0.3.0)

Shared language fallback, UTF-8, JSON plural rules, translated notices and original
map fonts are implemented. English is supplied; other languages provide catalogues
and any additional glyph resources they need. City-name editing preserves UTF-8.

## Available: city development (0.4.0)

Cities work a JSON radius without sharing tiles, collect food and shields, grow
or lose population, and produce settlers or militia. Production can be changed
in the city panel, which shows stores, output and worked tiles. Units retain their
home city and sleep/fortify orders; garrison icons wake them. Saves retain this state.
Unit blinking, smooth movement, scaled mouse coordinates and independent minimap
navigation work. Sentry/fortify icons and map activation use the documented unit-list flow.

This is an initial despotism economy. Trade is displayed; buildings, happiness,
special resources and other governments still need implementation.
Worker selection and minimum city yields are prototype policies awaiting DOS comparison.

## Available: turn confirmation (0.4.1)

Space skips the active unit or confirms an idle turn. Automatic completion follows
the last active unit, waits for animation/dialogs, and can require confirmation
through JSON. Empty/all-inactive turns wait, including the first-city tutorial.
The idle prompt blinks; queued confirmations cannot skip the following turn.

## Available: settler engineering (0.5.0)

Roads, irrigation, mines, clearing and planting forest use JSON terrain work tables.
Projects consume turns, persist in saves and can be canceled by activating the unit.
Roads connect in eight directions and accelerate travel between paved cells.
Improved yields feed city production; new cities receive roads and eligible irrigation.
Irrigation/mining effects and durations were checked against the local executable's table.
Work phase timing, irrigation routing and parallel-worker policy still need DOS comparisons.

## Available: population and specialists (0.6.0)

Cities retain manual workers and native citizen/specialist rosters. Tile clicks
release/employ citizens; specialist clicks cycle entertainer, taxman and scientist,
with minimum city size and yields in JSON. Growth, starvation and settler production
repair allocations. Roster paging and scrollable previews support expanded rules.
Civilization totals sum city inhabitants, points, workers and roles; specialist
taxes/science feed saved treasury/research counters. F1 opens the population summary.
Happiness, trade allocation and discoveries remain future work.

Work markers show R/I/M/P. P cleans existing pollution with saved progress and
restores rounded tile yields; industrial/nuclear generation and original pollution
artwork remain pending. Map city names are centered and clipped to the world panel.
The game opens at 1280x720 with 2x pixels; resizing changes visible map area while
preserving pixel scale. A scale selector in settings remains future work.

## Available: research and city development (0.7.0)

The complete technology/unit/production catalogs and all fourteen civilization
name sets are checked against the local CIV.EXE. Research, trade rates, technology
production gates, buildings, city wonder bonuses, corruption, disorder, pollution
and BC/AD dates are implemented. Catalog completeness is separate from behavioral
parity: combat, diplomatic/caravan actions, government transitions, spaceship
assembly still require implementation. Geographic compensation is restored in 0.16.0.

## Available: combat encounters (0.8.0)

Ordinary attacks use verified native defender selection, defense modifiers,
independent strength rolls, veteran promotion and stack loss. Combat consumes
movement without advancing the attacker. Unwalled city damage and destruction
are implemented. JSON scenarios provide controlled encounters with stationary
foreign defenders; normal new games still have no opponents or AI turn.
City occupation, nuclear attacks and diplomacy remain pending.

## Available: city occupation (0.9.0)

Empty enemy cities can be occupied by land units. Population/building losses,
shield reset, food retention, remote home-unit losses, gold and a choice of one
acquired advance follow the inspected executable. Rules and foreign fixture state
are JSON; pending choices and inherited production survive saves. Capital-capture
civil wars, elimination and later production legality still need restoration.

## Available: railroads and fortresses (0.10.0)

Bridge Building enables river roads. RailRoad enables road upgrades; Construction
enables settler fortresses. Terrain-dependent work, manual rail movement and original
map layers follow the inspected executable. Progress and matching older saves load;
engineering fixtures cover prerequisites, completion, cancellation and movement.
Work scheduling/cooperation still needs controlled DOS comparison.

## Available: pillage (0.11.0)

Shift+P removes improvements in the original order, using JSON unit eligibility
and priority. P remains pollution cleanup. Saves retain the resulting flags and
cancelled railroad work; independent fixtures exercise the full sequence.
Treaty-breaking checks and consequences remain part of future diplomacy work.

## Available: worker timing corrections (0.11.1)

Independent worker counters and completion ordering are covered by regressions.
Explosives no longer doubles default work speed. An obsolete project consumes no
movement before its worker acts; earlier contributors remain exhausted. Matching
older saves retain accrued progress.

## Available: road work continuation (0.11.2)

An unfinished R order can continue into rails after another settler completes the
road, preserving its own accrued counter. The road finisher stops normally.
Research, worker ordering, save/load, JSON duration changes and overflow rollback
are covered by regressions and an independent replay. The complete DOS turn-phase
sequence still needs comparison.

## Available: eligible research and terrain work (0.11.3)

The research chooser filters out locked/known nonrepeatable advances, handles empty
lists and resumes pending choices after loading. Capture research uses its separate
eligibility rules. I/M work can continue across terrain conversion with preserved
progress and JSON policy; loss of irrigation water cancels without spending new
movement. Ordinary research also uses the native slot order and modulo-three offer
cycle above Chieftain. Original screen layout and full DOS sequence comparisons
remain open. Version 0.16.0 adds native geographic bonuses and preserves their
turn-zero discovery-count semantics.

## Available: startup and saved player settings (0.12.0)

Main/new/load/resume, difficulty, civilization and leader-name screens form a
working startup path. Native LOGO/DIFFS artwork retains its own palettes; resource
roles, portrait regions and layout are JSON. Difficulty affects implemented game
systems and persists with the leader name. Back/cancel and malformed saves preserve
the current game; older saves migrate. Independent state/navigation tests and
four diagnostic screen renders cover the new path.

Terrain stages and configurable map sizes arrived in 0.13.0. Version 0.14.0 adds
polar belts, site evaluation and first-player placement without a forced clearing.
Version 0.15.0 adds competition, native paired identities, rival placement and
per-participant palettes. Five isolated native traces match identities, coordinates
and RNG. Version 0.17.0 adds opening settlements; complete independent turns
still require implementation.
Version 0.16.0 adds geographic bonus units/advances, per-civilization knowledge and
saved starting-grant provenance. Next: independent rival turns and the remaining
native startup sequence;
special-resource/hut gameplay and native navigation graphs also remain open.
EARTH, hall of fame, creation narrative and full native layout comparisons remain open.

## Next: establish an original reference

Identify the DOS build/localization, capture representative original screens and
turn sequences, and compare native terrain variants, palettes and city states.
Document confirmed behaviour separately from hypotheses. Add original UI font
layouts and original world/save import from MAP/SVE when their structures are known.

## Available: rival opening settlements (0.17.0)

Generated rivals move toward local settlement maxima and found their first cities.
The local decision branch, direction order and city influence have native evidence;
JSON exposes their parameters. Saves preserve progress and hidden actions preserve
player fog. Cities get civilization-specific names and separate palaces.

Next: per-civilization economy/production state and the native initial production
selector, then research, continued expansion and strategic movement. Exact native
turn interleaving, original screens/animations and the remaining startup sequence
are still required. Current rival cities do not grow or produce units.

## City and civilization simulation

Complete the original city screen, production buildings and units, resource
specials and remaining improvement/transport orders. Complete global
warming and government transitions. Replace prototype worker policies with verified
behaviour and compare the implemented calendar, research and happiness calculations
against original turn sequences.

## Complete game

Complete combat, diplomacy, AI, wonders, advisers, Civilopedia, victories and sound.
Validate complete scenarios against the identified DOS version. Original resource
files remain supplied by the user throughout this work.

## Extensions after parity

Extend the configurable larger worlds with expanded rules and new content through JSON and mods.
Create an original open source asset set. Keep generic facilities in SCRP and
Civ-specific behaviour in FirstDawn.

## Available: civilization economy isolation (0.17.1)

City output and production eligibility use the owning civilization's government,
trade rates and technologies. Foreign policies persist in saves and JSON scenarios;
human exploration no longer controls foreign workers. Human-wide wonder checks
work when a rival founded first. Synthetic tests cover independence and save/replay
compatibility. Native rival city phases, production decisions, difficulty modifiers
and policy selection remain the next work; this does not enable rival growth.

## Available: city food phases and rival stores (0.18.0)

All cities resolve the preceding food store before collecting new yields. Native
growth thresholds, next-box granary retention and starvation branches have isolated
executable comparisons. Supported settlers are lost before citizens; size-one cities
can disappear. Rivals collect food/shields and grow without sharing human finances
or exploration. Difficulty factors live in JSON; saves preserve food debt. Full
worker/yield parity, celebrations, ranking discounts, native phase interleaving and
rival production/financial/research decisions remain pending.

## Available: rival military production (0.19.0)

Rival cities complete ordinary land, sea and air unit queues, preserving surplus
shields and using JSON difficulty costs. Units receive their owner, home, movement,
fuel and barracks veterans. Synthetic cases cover all 24 ordinary types, owner
isolation, limits and replay; 724 isolated owned-code cases establish native branch
expectations. Current queues repeat provisionally. Next: native queue selection,
special-unit/building completion, independent finances/research and strategic orders.

## Available: rival production choices (0.20.0)

Rivals choose land/economic orders after founding or completion using native
scoring branches and JSON preferences. Garrison urgency, units and other queues
on the continent, output and civilization personalities influence the choice.
Ordinary buildings and settlers complete, with native size-one/last-city rules.
Workers and later cities remain valid when a city loses population or disappears.

The current posture is explicitly fixed in JSON and uses no-war scoring. Native
strategy updates, special/naval/air scoring, wonders and other special completions
remain open. Unresolved candidate sets keep their queue; new settlers do not yet
carry out further expansion. Rival finances/research are the next economy phase.

## Available: continent strategy and naval choices (0.21.0)

Queue selection now calculates a continent posture from native force/city/capacity
and technology branches. Ship scoring uses continent defense, global unit/queue
counts and transport/warship roles. JSON contains the weights and exclusions.
An independent two-turn scenario chooses and completes a trireme. Owned isolated
execution covers 288 strategy inputs and 216 naval decisions.

Live relationships remain unknown until diplomacy is implemented. Full per-owner
strategy timing, automatic reselection, native cached geography, special/air
scoring and fleet orders remain open. This adds ship production, not naval warfare.

## Available: aircraft and civilian score comparisons (0.22.0)

Rival choices now include fighters and bombers. The fighter threshold depends on
human bombers and globally active/queued fighters. Native diplomat/caravan scores
participate in comparisons, including diplomat random draws before the geographic
opportunity check. JSON contains weights, unit bindings and knowledge groups.
280 supplied-candidate decisions and random-call arguments match owned execution;
a three-turn scenario selects and completes a fighter followed by a bomber.

A winning civilian choice retains the current queue until its native completion
and mission phases are restored. Trade-route creation, diplomacy, nuclear selection,
spacecraft, full candidate/caller parity and strategic air orders remain open.

## Available: owner treasuries and draft budgets (0.23.0)

Each city credits its owner's taxes, pays upkeep and resolves insolvency, including
anarchy and owner-specific barracks technology. Completion affects that city's
current tax/upkeep pass. Native comparisons cover 462 rate allocations and 648
income/upkeep cases. F2 previews draft rates and current yields without changing
the game until Apply/Enter. Wide-money and extended-roster saves are covered.
Purchases, automated policies and full original financial presentation remain open.


## Available: rival research (0.26.0)

Rivals accumulate independent science, attempt discoveries per city, select native
weighted advances and apply owner knowledge/effects. Optional JSON policies, exact
saved counters and synthetic native fixtures cover this bounded phase. Government
reactions, first-discovery rewards and the complete native owner scheduler remain
open. Next: manual building sales and original city interfaces, followed by the
remaining civilian missions and strategic rival decisions in the parity ledger.


## Available: manual building sales (0.27.0)

Native sale eligibility/refunds, per-city sale history and immediate effects are
implemented with JSON policies and keyboard/mouse city controls. The building
list supports paging at classic and modern canvas sizes. Full city artwork,
layout, production dialogs and remaining economy/owner-phase comparisons are
still open; continue with the original city interface before civilian missions.

The city now also has a separate paged production chooser, with available products,
costs, draft selection and explicit commit/cancel.

## Available: production choices and information (0.28.0)

The chooser uses the original gray pattern, cyan selection, estimated turns and
unit A/D/M. H/F1 or the help footer opens localized catalog facts; returning keeps
the draft choice. Enter or a row click commits, and Escape cancels. Native unit
sprites show the city's current order and the inspected unit. Tests cover nine
SDL input replays, catalog details and wide estimate boundaries.

This is a partial presentation restoration: dialog dimensions and information
layout remain development UI. Restore the full city layout and building thumbnails,
then the separate View panorama and original illustrated help pages. Original
assets remain local; resource regions and interface text are JSON bindings.
