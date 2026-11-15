# Local land navigation

`localLandRoute` restores the cold local land search from the owned executable's
root routine `0x1F0B3..0x1F5B1`. Version0.40 connects it to
[ordinary rival city assaults](RIVAL_MISSIONS.md), with saved destinations and
the native fallback score when a local search is unavailable.

The original search works backwards from its destination in a 15 by 15 window.
It relaxes costs in FIFO direction order, using a ring queue and a processing
boundary. Connected roads cost one; ordinary steps cost three, multiplied by
terrain movement for units with more than one base move. Land units can traverse
a city on an otherwise water cell. This cost field deliberately preserves the
native signed-byte representation and queue ordering. It is not a replacement
with a different shortest-path algorithm.

The next step uses the lowest neighboring cost. Equal costs prefer the lowest
wrapped native distance (`max + min / 2`) plus four times the stack count. A final
tie keeps the first JSON direction. The callback supplies map cells and
stack counts; combat eligibility remains in the game adapter.

`rival_land.local_navigation` in `rules.json` configures the search radius,
queue budget, initial candidate-cost limit, road/step costs and stack weight.
These are local-search parameters, not global map/unit/city limits. Missing
configuration in older rules/saves uses the original defaults. Invalid or
duplicate configuration is rejected. The API returns no direction for a failed
search, a destination outside the local window, or an already reached goal.

## Verification and limits

`tests/fixtures/local_land_routes.json` contains 104 independently executed native
answers on synthetic maps. Cases combine wrap seams, polar edges, water/city
passages, terrain costs, roads, stack counts, both movement classes and
unreachable destinations. External map/stack services are adapted; the native distance helper executes
without a distance stub; no original
assets or executable bytes are required by CI. Model checks also cover expanded
maps, failure bounds, invalid directions, overflow and older save migration.

This verifies fresh local searches under the supplied services. It does not
verify the native cached-field reuse, coarse navigation grid, global fallback,
strategic mission table, naval/air routing, owner scheduling or observation masks.
Ordinary rival city destinations now use this search. FirstDawn 0.53 also provides weighted player GoTo and rival city paths.
[Travel orders and comparison](TRAVEL_ORDERS.md)
