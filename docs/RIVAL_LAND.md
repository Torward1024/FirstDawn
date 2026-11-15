# Rival garrisons and local land patrols

Version 0.33.0 adds a bounded non-combat turn for military land roles 1 and 2.
These roles come from the existing JSON unit-role table. Active civilizations
with cities can retain guards, fortify them and send other eligible troops on
local patrols. Settlers keep their separate founding path. Sentries can wake for
an assigned land mission. Workers, passengers, ships, aircraft and special
civilian roles have separate movement paths.

## Garrisons

The owned city-defense branch retains a defender without a home assignment and
retains a uniquely stronger defender rather than leaving weaker protection.
Otherwise the desired guard count is population divided by a configured divisor,
plus one. Adjacent foreign land units, the palace and the current continent posture
adjust the divisor. The DOS guard tests bit 0 of the city's building mask. City
walls use bit 7 in the separate assault-priority calculation. The native count and strict comparisons include the current
unit. Selection also considers whether fortifying the current defender makes it
the strongest and how many earlier defender slots are present.

The adapter reuses the combat defender-selection score, including terrain,
fortification and veteran effects. Retained units have the existing Fortified
activity, zero remaining movement and the normal map border. Every subsequent
turn reassesses fortified military units. A city can release surplus troops or
request reinforcements for the following turn. The guard divisor uses
`palace_reduction` in JSON. Older rules and saves accept `walls_reduction`
as its former name.
Home/support assignments survive movement. Population and army sizes remain
subject to the existing configurable resource limits, which default to unlimited.

## Local movement

The numeric native branch distinguishes units not observed by other civilizations
from observed units. Unobserved offensive troops subtract twice the destination
movement value; unobserved defenders subtract the destination terrain defense
value. Observed troops prefer protective empty tiles, or score friendly stacks
using the role-specific attack/defense/count ratio. Different random ranges apply.
Heading inertia, friendly occupancy penalties, a vacant sector four cells ahead,
unseen land and occupied neighboring cells complete the score. Strict ties retain
the original N, NE, E, SE, S, SW, W, NW direction order.

Current integration derives observation from other civilizations' explored cells.
The native per-unit sight mask is not yet persisted or compared. Continent posture
uses the existing production-strategy evaluator and current forces; native stored
strategic timing remains open. These input adapters do not establish full planner
or visibility parity, even where the isolated numeric score agrees exactly.

This path stays on land, avoids foreign cities/occupied cells and skips crowded
friendly destinations. Adjacent foreign land units stop the peaceful patrol path;
strategic escape/targets and exact ZOC exceptions follow in later blocks.
Version 0.34.0 adds favorable adjacent attacks and action replay in
[RIVAL_ATTACKS.md](RIVAL_ATTACKS.md). Existing movement costs and ownership checks apply. Visited cells
bound free-rail cycles without a fixed army-size or move-count cap.

The map shows resulting positions and fortification through the current renderer.
Opponent action replay and camera following are available from 0.34.0. Full
original combat effects/sound and exact phase interleaving still need restoration. Turn updates remain atomic.

## JSON and saves

`rival_land` in rules.json controls enablement, lookahead/sector/stack preference,
random ranges, score weights and garrison divisors/adjustments. Its absence or
`enabled: false` disables this path. Unit roles remain in `rival_selection.roles`.
The policy adds no new engine API; Civ-specific rules and adapters stay in FirstDawn.

Optional `land_heading` values 0..7 retain the previous military direction.
Missing headings mean no prior direction. Existing schema-3 saves with compatible
older rules gain the policy; malformed headings reject restoration atomically.
Owner exploration uses the state introduced in 0.32.0. Rules migration restores
new suffix policies after older optional fields, preserving ordered signatures.

## Original evidence and tests

[City missions](RIVAL_MISSIONS.md) now connect the native local search and
fallback scores to ordinary offensive and defensive land turns, including saved destinations.
Version 0.57 adds the original land-sector graph and persists the local field
across units and turns. Other mission sources and owner phases remain open.
[Distant land assault](TRAVEL_ORDERS.md#distant-land-assault)

Owned root `0x1735F..0x17544` supplies the garrison decision. Root
`0x189D7..0x19186` supplies role-specific roaming arithmetic and
`0x19186..0x191EB` supplies strict ties/heading. Executable identity is in
parity.json. Isolated native execution with adapted stack/map/random services
produces 158 garrison decisions and 256 movement scores. CI uses only these
numeric fixtures and synthetic game data; original resources remain local.

Integration covers multiple owners, strongest-guard retention, surplus troops,
home ownership, human fog, public command ownership, sentries, hostile adjacency,
old/malformed saves, disabled policy, JSON validation and terminating free rails.
A generated world with Rome and research runs for 100 turns, periodically restores
a save and compares subsequent decisions, while checking both patrols and guards.
`tests/scenarios/rival_land.json` provides an eight-turn artificial map for manual
simulation or native-art inspection.

This is the first land-operations slice. City/target assignment, war decisions,
contact/treaties, the remaining guard/fortify branches outside cities, naval/air
planning, per-unit sight state and the full native scheduler remain partial.

Required PowerShell test/game builds pass. The final land suite passes 4,732
checks, including the 414 native numeric cases. All 65 CTest suites passed across
the full run and affected reruns; scenario simulation and native-art render smoke
also pass. These results cover the stated slice rather than full AI parity.
