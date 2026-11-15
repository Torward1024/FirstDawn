# Local land navigation

`localLandRoute` restores the land search at root `0x1F0B3..0x1F5B1`.
FirstDawn uses it for ordinary rival city missions under the DOS movement policy.
[Rival missions](RIVAL_MISSIONS.md)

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
duplicate configuration is rejected. A failed search or a destination outside
the local window returns no direction. The unit dispatcher ends an order on arrival.

## Land sectors and shared field

Overlay 07 builds a land graph over 4 by 4 sectors. It samples the four
central tiles and uses a bounded one-move land search to link neighboring
sectors. The DOS map has 20 columns and 13 rows. FirstDawn derives these
dimensions from the map and clips partial sectors at its edges.

The dispatcher tries the final city directly within six tiles on each axis.
Otherwise it searches the graph backwards from the destination. A unit in
an unlinked sector can use a nearby reachable sector as its entry point.
Of the neighbors with the fewest remaining hops it chooses the center
closest to the final city, keeping direction order on an exact tie. The
JSON settings `sector_size`, `sector_link_budget` and `sector_entry_budget`
default to 4, 20 and 18. The two cost budgets are strict upper bounds.

The native dispatcher reuses the local field when the target is unchanged
and the new source has a nonzero stored cost, even for another movement class.
The next-step check still reads the current terrain and stack. FirstDawn
retains the field across units and turns and saves it with the campaign.
An older save starts with an empty field.
The sector graph is derived from land terrain and rebuilt after a load or
a change in land/water terrain.

## Verification and limits

`tests/fixtures/local_land_routes.json` contains 104 independently executed native
answers on synthetic maps. Cases combine wrap seams, polar edges, water/city
passages, terrain costs, roads, stack counts, both movement classes and
unreachable destinations. External map/stack services are adapted; the native distance helper executes
without a distance stub; no original
assets or executable bytes are required by CI. Model checks also cover expanded
maps, failure bounds, invalid directions, overflow and older save migration.

Version 0.57 compares all 260 land-sector masks on one island, five endpoint
and waypoint selections, and every waypoint, cold fill, reuse and move on two
24-step assaults. A separate native probe changes the movement class while
retaining the field and selects a different step from a fresh search. Expanded
maps use bounded indices and dynamic sector depths. Other domains and complete
campaign traces remain open. In the numeric fixture, `c` records a cold fill
and `w` records reuse of the existing field.
[Distant assault](TRAVEL_ORDERS.md#distant-land-assault) · [Numeric observations](../tests/fixtures/far_land_routes.json)
