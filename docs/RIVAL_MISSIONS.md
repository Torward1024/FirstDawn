# Rival city assaults

Version 0.40.0 connects ordinary land attackers to city missions and route
execution. It extends [adjacent occupation](RIVAL_OCCUPATION.md); it does not
complete the original strategic dispatcher or naval/air operations.

## Planning and movement

At the start of the existing military phase, each rival builds city tasks in
stable city-slot order. Foreign cities receive offensive priority 5, or 3 with
walls. Recorded peace suppresses offense. One quarter of city/turn combinations
skip offensive task generation. An unseen human city is excluded while
`turn * difficulty <= 200`; non-human city tasks have the original separate
visibility behavior. Empty towns also contribute defensive tasks to competition
for task slots. Hidden native city-reserve units are not represented yet.

Task insertion preserves the native priority ordering, duplicate behavior and
32-slot default. `task_limit: 0` removes that planning capacity limit. Assignment
starts each task with `clamp(non-settler/non-nuclear units / 8, 3, 99)` and minimizes
`distance * assigned / (priority + 1)`. It keeps strict first-task ties, matching
roles/land regions and the native quota/distance gate. Distance is the wrapped
`max(dx, dy) + min(dx, dy) / 2`, with integer division.

This delivery dispatches ordinary active or eligible fortified offensive land
units. Initial foreign adjacency leaves them with existing tactical handling.
Fortified troops in towns stay out of offensive assignment. Defensive task
dispatch, sentry wakeup, obsolescence/disband and other mission sources remain
open. Unit traversal uses stable entity order, pending full native unit slots.

Under the legacy movement policy, assigned units try the [native local search](LAND_NAVIGATION.md) near the goal.
Elsewhere they use the restored fallback distance, terrain/road and squared
heading-change score. This adapter uses the wrapped destination directly; the
native coarse waypoint grid and cached cost fields remain open. Failed fallback
and native reverse-heading cancellation end the current attempt. A blocked local
step waits with its destination intact. Routes honor terrain, peace, ordinary
land control and existing favorable-combat eligibility. Battles and subsequent
entry remain separate actions, with rewards credited to the actual owner.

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

Unit `land_destination` coordinates survive saved diplomatic pauses. Assignment
runs once before the movement queue and consumes no random draws. Closing a
meeting resumes the existing allowance without repeating city food, production
or money processing. Arrival, loss of the target or peace clears the destination.
Existing replay, deferred saving and input handling present the committed moves.

## Evidence and remaining work

`land_missions.json` has 96 native city priorities, 128 assignment selections,
64 task insertions and 96 fallback scores. `local_land_routes.json` has 104 cold
native searches and now executes the native distance helper too. External map,
region and stack services are adapted; CI needs no original resources.

Model regressions cover multiple targets, obstacles, defended and empty cities,
wrap seams, disconnected regions, peace/target removal, slot reuse, large exact
slots, older/malformed saves and saved meetings. Three additional SDL paths check
visible, hidden and zero-duration route replay with save/load, and a CLI scenario
completes a three-turn assault. These comparisons do not establish full native
mission, combat, visibility, route-cache or owner-phase parity.

In 0.53 the stock movement policy selects complete weighted city routes.
[Travel orders and comparison](TRAVEL_ORDERS.md)
