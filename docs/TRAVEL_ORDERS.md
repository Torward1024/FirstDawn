# GoTo and rival city routes

Select an active unit, press **G** or choose **Orders → GoTo**, then click a
square on the main map. Arrow and keypad movement keys position the target
outline and Enter confirms it. The minimap recenters the view during selection.
Escape or a right click cancels selection. To stop an order already underway,
activate the unit from its tile. Right-clicking an adjacent square in normal
play still gives a single manual move.

The unit moves immediately using its remaining allowance. Its destination is
saved and movement continues after the next turn begins. The route is
recalculated against the current map. Unknown squares have an estimated
ordinary movement cost. Newly encountered obstacles can change the route.
The order stops if there is no passage or a diplomatic audience interrupts
the unit. Ground units need a manual order to attack, take a city or board a
ship. Ships can enter friendly ports and carry their existing passengers.
A fighter or bomber sent to a visible enemy launches a strike and reserves
fuel for recovery. Ordinary flight to empty terrain can exhaust fuel. Choose
**Return to base** to route to a reachable city or carrier. [Air campaign](AIR_CAMPAIGN.md)

Ground costs use terrain and connected roads. A unit with exactly one movement
point can always enter expensive ordinary terrain. Other positive allowances
use the DOS terrain roll. GoTo charges the road rate on connected rails. A manual
step from rail onto a connected road or rail costs zero. [Movement comparisons](UNIT_ORDERS.md)
[Original manual, GoTo Order](https://www.retrogames.cz/manualy/DOS/Civilization_-_Manual_-_PC.pdf#page=52)

## Rival assaults

With `movement.improved_rival_routes` enabled in `assets/data/rules.json`,
an army plans a complete path to its assigned city. Land, roads, rails,
foreign occupants, bilateral peace and the existing rival control and attack
checks determine which steps are available. The army may initially move away
from the target to reach a passage. It rechecks the next step during movement
and plans again after a saved diplomatic pause.

Setting the switch to false selects the DOS land sectors, shared local search
and directional fallback. Both modes retain the city assignment and eligibility
rules. Saves written before this switch adopt the installed movement policy.
FirstDawn supplies directions, wrapped coordinates, costs and legal edges to
SCRP. SCRP returns a least-cost sequence and prefers fewer steps at equal cost.

## Comparison with Civilization

On an 80 by 50 plains map a chariot starts at (24,24) and aims at (30,24).
Only two tiles have roads, a mountain at (28,23) and a plain at (29,23).
The installed DOS direction dispatcher at root `1E4A4..1EA7B` returned the
same six steps for the human and rival slots. Both entered the mountain.
The comparison ran the original dispatcher and local search with synthetic
map and occupancy data, preserving the local field between steps.

| Route | Result with the chariot's ordinary allowance |
| --- | --- |
| Six steps selected by DOS, replayed through the movement model | Arrival on the third turn with this seed |
| FirstDawn GoTo along the plain | Arrival on the third turn |
| FirstDawn rival with the city as its destination | Capture on the third turn |

The model also exercises a long lake detour, a saved meeting, a wrapped seam,
unreachable targets, rail movement and naval and air terrain restrictions.
SDL checks issue the order by keyboard and mouse, then save and reload it.
Reference inputs and expected steps are numeric, so CI can run without game assets.
[Matched route fixture](../tests/fixtures/travel_routes.json) · [Model checks](../tests/travel.cpp)

## Distant land assault

On a synthetic 80 by 50 map a two-move chariot starts at (23,24) with orders
to take the city at (40,24). An inland lake blocks the direct route. The
original DOS land-sector builder and direction dispatcher ran against this
terrain with empty stacks. The recorded directions were then compared with
the rival's actual moves and capture in FirstDawn.

| Land route | Open passage | Next tile flooded after step eight |
| --- | --- | --- |
| DOS-compatible rival | 24 steps, capture on turn 12 | 24 steps, capture on turn 12 |
| Default rival | 22 steps, capture on turn 11 | 22 steps, capture on turn 11 |

Both routes head for (30,15) on step nine. Flooding it sends both through
(29,15). The tests follow each campaign from a mid-march save through capture,
and also resume a DOS-compatible army at a diplomatic meeting. A player using
GoTo reaches the friendly destination on the flooded map in 22 steps over
11 movement allowances. The unit-orders comparison also covers coastal
landings, flights, zones of control and the contextual Orders menu.
[DOS observations](../tests/fixtures/far_land_routes.json) · [Playable scenario](../tests/scenarios/far_assault.json) · [Land search](LAND_NAVIGATION.md)
