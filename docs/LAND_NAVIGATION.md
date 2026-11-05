# Local land navigation foundation

`localLandRoute` restores the cold local land search from the owned executable's
root routine `0x1F0B3..0x1F5B1`. It is a model component; rival turns do not call
it yet. Patrols, adjacent combat and occupation keep their existing behavior.
Strategic task assignment and route continuation remain the next P0 work.

The original search works backwards from its destination in a 15 by 15 window.
It relaxes costs in FIFO direction order, using a ring queue and a processing
boundary. Connected roads cost one; ordinary steps cost three, multiplied by
terrain movement for units with more than one base move. Land units can traverse
a city on an otherwise water cell. This cost field deliberately preserves the
native signed-byte representation and queue ordering. It is not a replacement
with a different shortest-path algorithm.

The next step uses the lowest neighboring cost. Equal costs prefer the lowest
wrapped Chebyshev distance plus four times the local defender estimate. A final
tie keeps the first JSON direction. The callback supplies map cells and native
defender estimates; it does not receive game ownership or invent combat odds.

`rival_land.local_navigation` in `rules.json` configures the search radius,
queue budget, initial candidate-cost limit, road/step costs and defender weight.
These are local-search parameters, not global map/unit/city limits. Missing
configuration in older rules/saves uses the original defaults. Invalid or
duplicate configuration is rejected. The API returns no direction for a failed
search, a destination outside the local window, or an already reached goal.

## Verification and limits

`tests/fixtures/local_land_routes.json` contains 104 independently executed native
answers on synthetic maps. Cases combine wrap seams, polar edges, water/city
passages, terrain costs, roads, defender estimates, both movement classes and
unreachable destinations. External map/defender services are adapted; no original
assets or executable bytes are required by CI. Model checks also cover expanded
maps, failure bounds, invalid directions, overflow and older save migration.

This verifies fresh local searches under the supplied services. It does not
verify the native cached-field reuse, coarse navigation grid, global fallback,
strategic mission table, naval/air routing, owner scheduling or observation masks.
No automatic rival destination or human Goto order is enabled by this foundation.
