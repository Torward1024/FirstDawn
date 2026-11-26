# JSON scenarios

Scenarios use the active ruleset and can run without original resources:

```powershell
.\firstdawn.exe --simulate tests/scenarios/first_city.json
.\firstdawn.exe --simulate tests/scenarios/combat.json
.\firstdawn.exe --simulate tests/scenarios/rival_expansion.json
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --simulate tests/scenarios/rival_engineering.json
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --simulate tests/scenarios/settler_escort.json
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --simulate tests/scenarios/sea_transport.json
.\firstdawn.exe --simulate tests/scenarios/rival_land.json
.\firstdawn.exe --simulate tests/scenarios/rival_attacks_replay.json
.\firstdawn.exe --seed 1 --simulate tests/scenarios/far_assault.json
.\firstdawn.exe --seed 1 --civilization babylonians --civilizations 3 --simulate tests/scenarios/human_round.json
```

Two frontier scenarios cover a cruiser encountering loaded ships from two other civilizations and an expedition choosing between islands. Use the stock rules with seed 1, Romans and three civilizations. [Scenarios and controls](NAVAL_PATROL.md)

In `resource_coast.json`, Ostia's worker starts on Fish. Release that citizen and work Gold southeast of the center. The scenario's `expect.city_yields` checks gross food, shields and trade by city ID before consumption, support and allocation. [Ostia and the DOS yield tables](TERRAIN_RESOURCES.md)

In `coastal_lookout.json`, press Up to enter a submarine's range. Hold position or sail three squares east before ending the turn. The scenario checks the transport, its settlers and the responding cruiser's final position. [Controls and coordinates](COASTAL_SIGHT.md)

In `sentry_watch.json`, approach the Babylonian stack twice, end the turn and sail your alerted transport into Ostia. The scenario checks each passenger's activity and position after the return. [Map controls](COASTAL_SIGHT.md#the-watch-off-ostia)

In `sea_transport.json`, a rival ship meets a settler, a legion and a phalanx
at Ur. It passes a two-tile island and reaches the larger island to the east.
The phalanx and settler disembark first. The legion has an earlier roster slot
and follows the next turn. At turn 22 the rival has a new city and the ship has
returned to Ur. To play from that position, use `--script` in place of `--simulate`.

Use `--scenario-start FILE` to take control immediately after setup. The
scripted commands and end-state checks run with `--script` or `--simulate`.
`expect.absent_units` lists the IDs of units that should be gone at the end.
The naval examples use this to check battle losses and colony founding.
[Convoy and coastal assault](NAVAL_CAMPAIGN.md)

The air scenarios use `air_strike` with a unit ID and target coordinates and
`return_to_base` with a unit ID. A `goto` order to a visible occupied hostile
tile also dispatches an eligible aircraft. Entries in `expect.unit_positions`
can check `fuel`, `moves` and `return_to_base` alongside the landing position.
[Five playable air encounters](AIR_CAMPAIGN.md)

In `human_round.json` the Babylonian chariot spends its last movement in round
10. The player declines two emissaries, one in each round. Babylon then
completes a militia and selects barracks for its next project.

In `rival_engineering.json` a settler works the plain east of Ur. After five
turns the tile is irrigated. After seven it also has a road. A scenario can
check individual improvements with `expect.tile_improvements`. Each entry
gives `x`, `y` and the expected boolean value for any of `road`, `irrigation`,
`mine`, `railroad`, `fortress` and `pollution`.

In `settler_escort.json` the field phalanx starts four tiles east of the
settler. After five turns they share the irrigated plain and the fortified
phalanx still guards Ur. Each entry in `expect.unit_positions` checks a
specific unit's `id`, `x` and `y`.

Open the resulting map with the Roman observer just west of Ur.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --reveal-map --script tests/scenarios/rival_engineering.json
```

To play the prepared combat map with local original resources:

```powershell
.\firstdawn.exe --script tests/scenarios/combat.json
```

`combat.json` is an artificial development fixture. It places friendly units near
foreign defenders, a fortified hill, an exposed stack and a walled city. It does
not add opponents to ordinary new games or provide an AI turn.

`rival_land.json` shows retained city guards and peaceful patrols. With local
resources, use `--script tests/scenarios/rival_land.json --reveal-map` to inspect
the resulting positions and fortification. It does not provide an AI war turn.

A scenario has a required `commands` array and optional `setup` and `expect`
objects. An empty command array prepares a map for interactive play. Commands
execute in order. Any invalid setup, unexpected command result or failed
expectation rejects the whole scenario and preserves the previous game state.
The optional `expect.city_owners` array checks the owner at each listed
`x`, `y` coordinate. The distant assault uses it to check the captured city.

Optional setup `discovery_origins` is an array of `technology`/`owner` records.
Owner 0 is the human; `null` means an unknown first discoverer. An empty array
clears history. Current knowledge overrides retain history unless this field is
explicitly supplied. See [replacement knowledge](REPLACEMENT_KNOWLEDGE.md).

Optional setup `power_rankings` supplies the last completed standings under
native rules. Give one rank per physical civilization slot, in slot order.
Stock ranks form a permutation of 1 through 7, with 7 strongest. An all-zero
array represents unknown standings. [Power standings](POWER_AND_CIVIL_WAR.md)

`capture.json` places a chariot next to two empty foreign cities with treasury and
knowledge state. Move east to occupy, select an acquired advance, then inspect the
city. `capture_replay.json` performs both occupations and choices automatically:

```powershell
.\firstdawn.exe --script tests/scenarios/capture.json
.\firstdawn.exe --simulate tests/scenarios/capture_replay.json
```

`engineering.json` provides three settlers for railroad, river road and fortress
construction, plus cavalry beside a road/rail connection. The required technologies
are already known. `engineering_replay.json` completes all three projects:

```powershell
.\firstdawn.exe --script tests/scenarios/engineering.json
.\firstdawn.exe --simulate tests/scenarios/engineering_replay.json
```

`pillage.json` places cavalry on irrigation, railroad and road, with a fortress
and pollution underneath. Use Shift+P on three successive turns to remove the
improvement layers; fortress and pollution remain. `pillage_replay.json` performs
the sequence automatically:

```powershell
.\firstdawn.exe --script tests/scenarios/pillage.json
.\firstdawn.exe --simulate tests/scenarios/pillage_replay.json
```

`rival_attacks.json` prepares an adjacent attack: use `--script` and end the turn
to watch it. `rival_attacks_replay.json` resolves the attack for simulation.
Optional `peace_treaties` in setup supplies
canonical owner pairs, for example `[[0,3]]`. The full diplomatic flow is pending.

## Setup

`rival_production.json` advances a nearby foreign city with enough shields to
produce veteran militia. It leaves the human settler available for inspection:

```powershell
.\firstdawn.exe --script tests/scenarios/rival_production.json
.\firstdawn.exe --simulate tests/scenarios/rival_production.json
```

Rivals reselect supported land/economic queues after completion. Settlers and
ordinary buildings also complete; other special completion paths remain pending.
Foreign production consumes its own stores without human money, research or
notifications. See ORIGINAL_LOGIC.md for candidate and strategy limitations.

`naval_production.json` places a defended coastal city with Bronze Working and
Map Making. It finishes militia, selects a trireme and completes it on the second
turn. The scenario uses synthetic terrain/state and needs no original assets for
headless validation:

```powershell
.\firstdawn.exe --simulate tests/scenarios/naval_production.json
.\firstdawn.exe --script tests/scenarios/naval_production.json
```

`air_production.json` gives a defended rival city Flight, Advanced Flight, Writing
and Trade, alongside two human bombers. Over three turns it completes militia,
then selects/completes a fighter and a bomber. Diplomat/caravan alternatives are
scored, and the fighter limit prevents selecting a second fighter:

```powershell
.\firstdawn.exe --simulate tests/scenarios/air_production.json
.\firstdawn.exe --script tests/scenarios/air_production.json
```

`budget.json` uses luxury/tax/science rates of 20/40/40 and two independent city
owners. The human treasury grows from 20 to 22 after two turns; a foreign city
also collects taxes and pays its library. Inspect the F2 budget directly:

```powershell
.\firstdawn.exe --simulate tests/scenarios/budget.json
.\firstdawn.exe --script tests/scenarios/budget.json --budget
```

`expect.money` checks the human treasury, including exact wide unsigned values.

Setup starts from the current game snapshot. It does not embed a ruleset or change
map dimensions. The normal save validator checks entity IDs, terrain, cargo,
buildings, production availability and configured limits before accepting it.
Unknown setup fields and duplicate tile overrides are errors.

| Field | Meaning |
| --- | --- |
| `default_terrain` | Replace every tile's terrain and clear its improvements. |
| `terrain_rectangles` | Paint in-bounds rectangles in list order after the default terrain and before individual tiles. Each takes `x`, `y`, `width`, `height` and `terrain`. Painting clears improvements. |
| `explored` | Boolean exploration flag applied to all tiles. |
| `tiles` | Coordinate overrides applied after the defaults. |
| `units` | Replace the unit roster. Omission preserves it; `[]` clears it. |
| `cities` | Replace the city roster and clear the capital ID. Omission preserves both. |
| `capital` | Set an existing owned palace city's ID, or zero for no capital. |
| `money` | Replace the treasury, subject to `limits.json`. |
| `known_technologies` | Replace player knowledge with unique technology IDs. The current research target is preserved and must remain valid. |
| `foreign_treasuries` | Replace foreign balances: `[{"owner": 1, "money": 101}]`. |
| `foreign_knowledge` | Replace foreign knowledge: `[{"owner": 1, "known": ["writing"]}]`. |
| `foreign_economies` | Replace foreign policies: `[{"owner": 1, "government": "republic", "trade_rates": [0, 4, 6]}]`. |
| `foreign_research` | Replace rival counters: `[{"owner": 1, "progress": 9, "future_technologies": 0}]`. No committed target is stored. |
| `peace_treaties` | Replace recorded peace: `[[0,3],[2,4]]`; pairs are sorted, distinct valid owners with no duplicates. |
| `foreign_exploration` | Replace rival map memory: `[{"owner": 1, "cells": [0, 1]}]`. Cell indexes are unique, zero-based row-major positions; current sight is added during restore. |
| `random_state` | Explicitly set the saved 32-bit random state. Omission preserves it. |

Each tile override requires integer `x` and `y`. Optional fields are `terrain` and
the boolean flags `explored`, `road`, `irrigation`, `mine`, `pollution`, `railroad`
and `fortress`. A single tile override preserves unspecified flags. Inconsistent
combinations, such as a railroad without a road or improvements on ocean, fail
validation.

Each unit requires `id`, `type`, `x` and `y`. Optional fields are `owner`, `moves`,
`activity`, `veteran`, `fuel`, `home` and `transport`. Owner zero is the player;
foreign owners use the remaining civilization indices. Defaults are player
ownership, normal movement and fuel allowances, active activity and no veteran,
home or transport status. `veteran` is a boolean. Supported setup activities are
`active`, `sentry` and `fortified`; worker progress must come from normal commands.
Use `roster_slot` and `stack_order` to stage a specific mixed formation. An optional `seen_by` array sets initial observation marks. An entry under `expect.unit_positions` may check the unit's `activity` alongside its coordinates.

Each city requires `id`, `x`, `y` and `name`. Optional fields are `owner`,
`population`, `food`, `food_deficit`, `shields`, `production`, `buildings` and `walls`. Defaults are
player ownership, one citizen, empty stores and building roster, the ruleset's
default production and automatic worker allocation. Wall buildings imply the
wall flag unless it is supplied explicitly. `food_deficit` is the unsigned magnitude
of a negative food store; it cannot coexist with positive `food`. A deficit is
resolved at the next city phase, before new yields are collected. Omission means zero.
Home city and transport references
must identify entities in the resulting state.

Foreign state requires unique valid non-player owners. Knowledge lists contain
unique technology IDs; acquired advances may omit their prerequisites. Missing
foreign balances/knowledge mean no spoils of that kind. Foreign economy entries
require a known government ID and three integer trade rates (luxury, tax, science)
from 0 through 10, summing to 10. Missing entries use `default_government` and
`cities.economy.trade_rates` from the active ruleset. Government prerequisites do
not restrict scenario state, matching the human save loader. Unknown fields,
duplicate owners and invalid policies reject the entire scenario.

Foreign city queries use their owner's policies and knowledge. Worker allocation
within their radius does not depend on human exploration; it still uses the
prototype worker ranking. Foreign cities collect food/shields, resolve growth and
starvation, and complete ordinary units, settlers and ordinary buildings. They use
the bounded land/naval/air/economic production selector documented in ORIGINAL_LOGIC.md.
Civilian alternatives participate in scoring, but a civilian winner or unsupported
candidate set retains the queue. Each owner collects taxes and pays upkeep when
foreign finances are enabled. Stock rules also enable automatic rival budgets and
per-city research; disable their optional policy blocks for fixed economy fixtures.
Generated rivals have the bounded opening settlement behavior described in the
README; general AI decisions remain pending. During a capture choice, `research` selects the acquired advance
and all other commands are rejected until the choice is resolved.

IDs are unique across units and cities. The next entity ID is advanced as needed.
Unsigned counters accept ordinary JSON integers within the exact numeric range
or decimal strings for larger values, matching the save format.

## Commands and expectations

Orders are `move`, `found_city`, `skip`, `end_turn`, `production`, `research`,
`trade_rates`, `buy_production`, `sell_building`, `sentry`, `fortify`, `activate`, `road`, `railroad`, `fortress`, `irrigate`, `mine`,
`clean_pollution`, `pillage`, `work_tile`, `auto_workers`, `cycle_specialist` and `unload`.

`purchase.json` buys a unit's shields, repeats a zero-cost purchase, switches to a
granary, funds its remainder and advances the ordinary production phase. It checks
the resulting treasury. `--purchase --script tests/scenarios/purchase.json` opens
the confirmation for the first player city; add `--smoke-test --capture FILE.bmp`
for a local render. The preview does not spend money.

`sell_building` takes `city` and `item`. It revalidates the sale, removes the
building immediately and credits its refund. `building_sale.json` checks a sale
and rejection of a second sale in the same city. `sale_preview.json` has no orders;
use `--buildings` to browse its city or `--sale library` to inspect confirmation.
`sale_catalog.json` exercises paging through all ordinary buildings. All fixtures
are independent of original resources; add `--diagnostic` for CI rendering.

`--production --script tests/scenarios/sale_preview.json` opens the production
chooser without changing the current order. Add `--smoke-test --capture FILE.bmp`
for a local render, or `--diagnostic` to render without original assets.
`--production-help settlers` opens catalog information above that chooser; any
valid unit/building/wonder ID can be previewed, even when unavailable in the city.
This option does not unlock or select it. In play, H/F1 or Help Available opens
the highlighted product; Enter/Escape returns to the chooser. Information blocks
underlying city actions. Arrows/PageUp/PageDown, Home/End and the wheel scroll it.

The chooser estimates turns from the current stock and net shield output, using
one shield per turn when output is zero as in the native display. Estimates do
not predict later output changes or disorder. Wide values have no DOS display
cap; an unrepresentable economy displays an unknown estimate instead.

`buy_production` takes `city`, rechecks ownership/availability/funds, and fills the
current product's shields without creating the product or ending the turn.

Use `unit` or `city` to identify the command target. Without `unit`, the first unit
in the roster is selected. Movement and worker assignment require integer `dx`
and `dy`; city founding accepts `name`; production uses `item`; research uses
`technology`; trade rates use integer `luxury` and `tax` tenths; specialist cycling
uses `index`. Set `accepted: false` when testing an intentionally rejected order.
Other commands must succeed. Scenario `road`/`railroad` and `fortify`/`fortress`
are explicit orders; interactive R/F keys choose the appropriate order for the
selected unit and tile.

`audience` takes the foreign owner in `dx` and `name: "request"`, `"receive"`,
`"decline"` or `"leave"`. A received ordinary proposal is answered with
`peace`, the same `dx`, and `name: "accept"` or `"reject"`. Tribute acceptance
opens a separate peace proposal; a signed confirmation uses `audience`/`leave`.
See [DIPLOMACY.md](DIPLOMACY.md), `tests/scenarios/peace_replay.json` and
`tests/scenarios/contact_replay.json`. An `end_turn` can stop at an emissary
before incrementing the turn counter. Answer the audience and any following
meetings to complete the saved turn; do not issue a second `end_turn`.

`tests/scenarios/rival_occupation.json` starts an empty human border city beside
a rival army; end the turn to observe capture. `occupation_replay.json` includes
that turn for headless verification. See [RIVAL_OCCUPATION.md](RIVAL_OCCUPATION.md)
for the implemented ownership, reward, replay and save behavior.

`expect` can check the final `turn`, `units` count and `cities` count. For example:

```json
{
  "setup": {
    "default_terrain": "grassland",
    "units": [{"id": 1, "type": "settlers", "x": 16, "y": 25}],
    "cities": []
  },
  "commands": [{"order": "found_city", "unit": 1, "name": "Camp"}],
  "expect": {"turn": 0, "units": 0, "cities": 1}
}
```

`late_elimination.json` enters the post-replacement military loss branch using
optional setup `turn` and `year` values. Both pass the normal save validators;
they are development-fixture clock inputs, not calendar conversion rules.

Explicit `default_terrain`, `terrain_rectangles` or `tiles` setup rebuilds the replacement site cache for
the synthetic map. Other setup changes preserve it. Ordinary save/load retains
its original quality, eligible counts and regions; see [rival replacement](RIVAL_REPLACEMENT.md).

`human_defeat.json` checks that military survivors without cities/founders lose
at the next human admission and cannot end another turn. `starvation_loss.json`
exercises unattributed late NPC collapse without human conquest rewards. Neither
fixture requires original resources; both can also drive an original-art render
smoke. See [civilization lifecycle](CIVILIZATION_LIFECYCLE.md).

`firstdawn --simulate tests/scenarios/civil_war.json` captures a rival capital
with 101 gold in its treasury. The successor takes three cities and 50 gold.
The player's treasury rises from 10 to 44. Use `--script` with the same file
to continue from the split and select the conquered advance.
