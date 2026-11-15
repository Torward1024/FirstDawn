# Rival city missions

Rivals assign land units to occupy foreign towns and reinforce their own.
Combat and entry use the same movement and occupation rules as adjacent orders.
[Adjacent occupation](RIVAL_OCCUPATION.md)

## Planning and movement

After processing its cities and before moving its settlers, each rival considers requests from the last
turn in the order the guards made them, then builds city tasks in stable
city-slot order. Foreign cities receive offensive priority 5, or 3 with
walls. Recorded peace suppresses offense. One quarter of city/turn combinations
skip offensive task generation. An unseen human city is excluded while
`turn * difficulty <= 200`; non-human city tasks have the original separate
visibility behavior. An empty friendly town creates a defensive task of
priority 4. An empty foreign town creates one of priority 2. These tasks share
planning slots with assault orders. FirstDawn applies its treaty and occupation
checks before sending troops to a foreign destination.

Task insertion preserves the native priority ordering, duplicate behavior and
32-slot default. `task_limit: 0` removes that planning capacity limit. Assignment
starts each task with `clamp(non-settler/non-nuclear units / 8, 3, 99)` and minimizes
`distance * assigned / (priority + 1)`. It keeps strict first-task ties, matching
roles/land regions and the native quota/distance gate. Distance is the wrapped
`max(dx, dy) + min(dx, dy) / 2`, with integer division.

Ordinary land attackers take offensive tasks and defenders take defensive tasks.
Active units can receive orders. In the field, sentries and fortified units can
wake for a qualifying assignment. In a town those two activities exclude a unit
from fresh assignments. Initial foreign adjacency leaves the unit with the
existing tactical handling. Unit traversal uses stable entity order.

## Reinforcing a garrison

A guard normally compares its city's defender count with the desired number,
including itself. A shortage posts a priority-2 request for the next planning
pass. At the desired count the guard holds its position. A guard without a home
city, or one covering only weaker troops, takes the immediate hold branch.
These early holds do not post a request. The palace, nearby foreign land units
and continent posture affect the desired number. A field unit can answer a
friendly request even when rival combat and occupation are disabled.
[Garrison calculation](RIVAL_LAND.md)

Requests for one city share one entry. They survive saves and diplomatic pauses.
Capture, destruction or transfer in a civil war removes the former owner's
request. A marching defender records the destination's owner and rechecks it
before continuing. Its home city still supplies the unit.

With the DOS movement policy, assigned units try a local search near the goal.
For distant destinations and failed near searches, the sector graph supplies an
intermediate waypoint. Armies moving toward the same waypoint share its local
cost field. If the searches fail, the fallback scores distance, terrain, roads
and heading changes. Failed fallback and reverse-heading cancellation end
the current attempt. A blocked local
step waits with its destination intact. Routes honor terrain, peace, ordinary
land control and existing favorable-combat eligibility. Battles and subsequent
entry remain separate actions, with rewards credited to the actual owner.
[Land navigation](LAND_NAVIGATION.md)

## State and configuration

`rival_missions` in `rules.json` controls enablement, planning capacity, quotas,
priorities, schedule/visibility thresholds and fallback weights. Search costs
remain in `rival_land.local_navigation`. The local tie uses stack count, not
defensive strength; the canonical weight is now `stack_weight`. Earlier saves
using the misleading `defense_weight` name migrate without changing its value.

Cities persist a unique unsigned `planning_slot`. Founding reuses the lowest free
slot; capture preserves it and razing frees it. Older saves assign missing slots
in saved city order. This does not recover original slots lost before migration.
Counter arithmetic is widened and checked rather than inheriting signed-word
limits. Global map, unit and city limits remain independently configurable.

The optional `garrison_requests` list contains city IDs in issue order within
each civilization. `rival_missions.reinforcement_priority` sets the weight of a
shortage request. Unit `land_destination` stores coordinates and, for a defensive
unit, the destination's `owner`. Old offensive orders retain their coordinate pair. Assignment
runs once before the movement queue and consumes no random draws. Closing a
meeting resumes the existing allowance without repeating city food, production
or money processing. Arrival, loss of the target or peace clears the destination.
Existing replay, deferred saving and input handling present the committed moves.

## Evidence and remaining work

`land_missions.json` has 96 native city priorities, 128 assignment selections,
64 task insertions and 96 fallback scores. `local_land_routes.json` has 104 cold
native searches and executes the native distance helper. Another 66 comparisons
cover vacancy and the DOS city-reserve byte (8), guard holds and reinforcement
requests with separate palace and wall bits (28), and assignment to defensive
tasks (30). Original stack, map and region services receive synthetic inputs.
[Defensive comparisons](../tests/fixtures/garrison_dispatch.json)

Model regressions cover multiple targets, obstacles, defended and empty cities,
wrap seams, disconnected regions, peace/target removal, slot reuse, large exact
slots, older/malformed saves and saved meetings. Three additional SDL paths check
visible, hidden and zero-duration route replay with save/load, and a CLI scenario
completes a three-turn assault. These comparisons do not establish full native
mission, combat, visibility, route-cache or owner-phase parity.

The remaining comparisons include hidden city-reserve storage, other sources
of military requests, human admission, and obsolescence
and disbanding. The stock movement policy selects complete weighted city routes.
[Travel orders and comparison](TRAVEL_ORDERS.md)

Version 0.55 assigns missions after production for each owner and consumes only
that owner's carried requests. Later rivals plan against the changed map.
[Owner and city turn order](ORIGINAL_LOGIC.md#civilization-and-city-turn-order)

Version 0.56 assigns defenders in per-owner roster order and dispatches them in
the same movement pass as settlers. Newly produced units can use a vacant
earlier slot in that turn. [Unit slots](ORIGINAL_LOGIC.md#unit-slots-within-a-rival-turn)
