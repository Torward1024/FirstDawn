# Roadmap

My first goal is complete reproduction of DOS Civilization. Version 1.0.0 requires
all original gameplay, screens, graphics, input, sound and every victory/defeat
path, verified against the owned executable. Expansions follow original parity.
Development versions remain 0.x; their numbers do not measure completeness.

## Current checkpoint: 0.35.0, 2026-11-04

The [implementation audit](IMPLEMENTATION_STATUS.md) separates completed delivery
slices, partial systems and missing systems. [parity.json](parity.json) remains
the source of requirement statuses; [PARITY_STATUS.md](PARITY_STATUS.md) lists all
121 current requirements. This roadmap defines the active delivery order.

Garrisons/patrols now include favorable adjacent land attacks and visible opponent
action replay. Native comparisons cover 192 estimates and 160 tactical scores.
A generated 100-turn game with Rome/research reaches 18 cities and 16 battles,
with periodic saved continuation. See [RIVAL_ATTACKS.md](RIVAL_ATTACKS.md) for the
bounded path, presentation/input coverage and native-comparison limits.

[Diplomatic reception](DIPLOMACY.md) now interrupts eligible human land encounters
before combat and saves Yes/No, contact history and return state. This is the
first slice of block 1. The received-audience page is a development summary.
Next: native peace/war offers and leader presentation, then sight/rival-turn
contact scheduling. Distant land targets and rival city occupation follow.
Remaining city-happiness detail stays in the backlog unless it blocks play.

## Active delivery queue

Each row is a bounded delivery block. Its exit condition includes a usable screen
path, synthetic regression coverage, original evidence and save/reload continuation.
The named requirement can remain partial after its narrower block ships.

| Order | Block | Required result | Backlog anchors |
| --- | --- | --- | --- |
| 1 | First contact and peace/war | Contact opens the original meeting flow, available choices change persistent relations, and cancellation/return work. Further negotiations follow as separate blocks. | `contact`, `treaties`, `negotiations`, `ai-diplomacy`, `screen-diplomacy` |
| 2 | Distant land targets and rival occupation | Restore native target selection/continuation and full owner-aware empty-city occupation, spoils and research consequences. Extend the current tactical attacks/replay rather than duplicating combat. | `ai-movement`, `capture`, `movement-cost`, `combat`, `screen-capture` |
| 3 | World special resources | Restore placement, yields and matching map artwork for original specials and grassland shield patterns. Verify normal and expanded map settings. | `world-specials`, `city-yields`, `graphics-terrain`, `screen-map` |
| 4 | Native city MAP page | Replace the development overview with the original MAP page, controls and return flow, compared in DOSBox using the same state. | `screen-city`, `graphics-screens`, `input-parity` |
| 5 | Multi-turn Goto | Restore route selection, continuation, stopping/interruption, cursor/keyboard flow and saved routes. | `orders-goto`, `movement-cost`, `screen-unit-orders`, `save-state` |
| 6 | Huts and event decisions | Restore native hut outcomes, eligibility and event dialogs with deterministic continuation. | `huts`, `screen-events`, `screen-map`, `save-state` |

The immediate investigation is native peace-offer evaluation and leader presentation.
Local founding, garrisons, tactical attacks and action presentation provide
foundations. Observer masks, distant targeting, occupation, full strategy,
engineering/naval paths and exact native phase comparisons remain open.

## Priorities for the remaining scope

All priorities are required before 1.0.0. P0 identifies campaign blockers, P1
completes original functionality and associated screens, and P2 closes exhaustive
comparisons and presentation details on already usable paths. A defect blocking a
current path takes precedence regardless of its category.

| Priority | Scope | Next acceptance checkpoint |
| --- | --- | --- |
| P0 | Rival expansion, land decisions and native owner scheduling | A deterministic multi-city scenario continues beyond the opening with independent production, finances and research. The same game survives a mid-turn save/reload. |
| P0 | Contact, relations, elimination and eventual victory/defeat | Opponents interact persistently; a campaign can ultimately reach original endings. Implement contact before later diplomatic actions and endgame work. |
| P1 | Specials, huts and barbarians | Restore their separate placement/event/decision paths and original feedback. |
| P1 | Remaining unit orders, home/disband, ZOC, naval/air rules, diplomats and caravans | Every original unit has usable native abilities, consequences and controls. |
| P1 | Governments, all building/wonder/advance effects, pollution and global events | Complete rules and transitions with native dialogs, ownership and expiry. |
| P1 | City MAP/VIEW, city events, main menus, advisors, reports and Civilopedia | Restore each original player path and its artwork; split work by screen/interaction. |
| P1 | Audio formats and playback foundation | Identify the original formats early enough to add sound/music triggers to delivery blocks. SCRP already supplies audio facilities; Civ resource decoding and bindings belong in FirstDawn. |
| P1 | Spaceship, scoring, retirement and ending sequences | Complete every original outcome and its saved state, UI and presentation. |
| P2 | Remaining happiness edge cases, exact text editing, animations, palette/input comparisons | Close bounded native comparisons without extending the current topic indefinitely. Move an item to P0 when it causes an observed campaign defect. |
| P2 | Original-save import and final full-game validation | Import the supported original state, classify reachable native branches and compare full games across difficulties/civilizations and every ending. |

## Delivery discipline

- Finish one independently reviewable original behavior or screen path per block.
  Record remaining branches under their stable IDs and move to the next block.
- Review the queue after each block. Further polishing requires an observed defect,
  a current acceptance dependency or an explicit change to this queue.
- Keep graphics, input, feedback and applicable sound triggers with the behavior.
  A final presentation pass remains necessary for complete comparisons.
- Maintain an integrated new-game/turn/save/reload scenario alongside isolated
  native oracles. The first campaign checkpoint targets continued expansion over
  100 turns; passing it does not establish full-game parity.
- Package ranks in the parity inventory describe dependency structure. Start a
  later block once its specific foundations exist and are tested; broad partial
  packages do not require every edge case to be exhausted first.
- Generic facilities belong in SCRP. Civ rules, screen flows, original-format
  decoders and JSON bindings belong in FirstDawn. Normal builds use the pinned
  engine revision. Original resources and private research stay untracked.
- JSON money/city/unit caps already default to unlimited. Keep those choices;
  the advanced-settings UI and original-limit presets remain later work.

## Completion gate

Promote a broad requirement to verified only after every acceptance clause has
native evidence, regression coverage and a recorded comparison. Complete startup,
ordinary play, diplomacy, global systems, all interfaces/audio and every ending
remain required. [PARITY.md](PARITY.md) defines the extraction and release gates.

Historical milestone descriptions are in [DEVELOPMENT_HISTORY.md](DEVELOPMENT_HISTORY.md).
Release entries are in [CHANGELOG.md](../CHANGELOG.md). These describe delivered
increments; the active queue above determines the next work.
