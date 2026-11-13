# Military rival replacement

Version 0.43 connects ordinary non-human last-city military losses to replacement
settlement. This extends the [late loss](RIVAL_ELIMINATION.md) and
[knowledge initializer](REPLACEMENT_KNOWLEDGE.md); it does not implement human
defeat, civil war or the ending sequence.

## Behaviour

After capture or battle destroys a rival's last city, remove its remaining units,
exploration, treasury, government/rates, research progress and diplomatic state.
Captured technology is selected first. If this needs human input, save the pending
loss and resume initialization only after the choice, including after reload.
Borrow eligible knowledge using the existing native loop before searching.

Search consumes two scaled Microsoft random draws per candidate. It uses the
configured map margins, cached site quality/regions, nearest-city wrapped distance,
relaxing quality/distance/site-count thresholds and the hut lattice. Site-count
requirements also relax by turn. After AD 0, a candidate region containing any
city is rejected. This tests cities, not units or visibility.

The native budget is 2000 candidates. An exhausted search consumes candidate 2001
before refusing. A suitable candidate on attempt 2000 is also too late. Search
still runs before refusing an expired replacement window or an already-used
paired identity, preserving subsequent random state.

Before the difficulty-dependent cutoff, a successful first replacement changes
the slot to its paired civilization and creates one new starting unit. It resets
the government and personality-based budget rates; its treasury defaults to zero.
Borrowed advances remain known but become the count-exempt initial package: the
default successful research counter is one. The same slot cannot replace a second
time. Failed searches, reused variants and late losses permanently remove it.

The loss message names the former civilization. Replacement coordinates are not
announced. Rival-turn presentation includes the new unit in the committed capture
or battle delta; it cannot appear before the action that removed the old units.
Reloading a paused contact continues without repeating initialization or draws.

## JSON and saves

`replacement_search` owns `enabled`, `turn_relaxation` (16),
`empty_continent_after_year` (0) and `money` (0). Existing `generator.start` and
`competition` settings own margins, quality, distance, site thresholds and budget.
`rival_elimination` owns the difficulty-dependent last replacement turn.
`start_unit`, `default_government`, `finance_policy` and `research.initial_advance_count`
provide the new package. Missing search policy disables this added phase; normal
older-save policy migration adopts the current configuration.

The pre-polar site cache is recorded in `replacement_sites`: `cells` contains
quality/region pairs and `site_counts` preserves each region's eligible count.
Counts remain independent of quality, including modded zero-quality sites.
Later terrain changes and reload do not silently recalculate it. Scenarios
which explicitly replace terrain regenerate the cache for their synthetic map.
Legacy saves lacking a cache migrate once from their current terrain; lost
original geography cannot be reconstructed. Region IDs remain wide and include
all components, extending the original four-bit continent representation.

`replacements` records owner, captor, turn, previous/new civilization and start
coordinates. Early permanent loss records additionally use `no_site` or
`variant_used` in `eliminations`. Restoration validates cache shape/ranges,
identity pairs, unique owners, chronology and consistency with participants.
Entity IDs, turns and treasury values keep exact unsigned serialization; configured
limits and ID overflow reject the complete action atomically.

## Evidence and remaining scope

Owned overlay 05 `0x0A4A..0x0D0D` establishes identity switching, candidate order,
thresholds and refusal gates. `C140` is the calendar year; the region-occupancy
table `6B16` counts cities. `0x0D0D..0x0E30` creates the settler, updates identity
strings and overwrites the research counter. The map-occupancy service is adapted
to FirstDawn's entity representation.

`tests/fixtures/replacement_search.json` contains 41 numeric cases executed from
the owned search/refusal code. City lookup, terrain, quality, region and RNG
services are adapted; the native distance and hut routines execute. Cases cover
both paired identities, reused variants, BC/AD occupancy, thresholds, exhausted
search and exact attempt-2000 refusal. Model tests add capture/size-one destruction,
borrowed packages, saved choices/contacts, wide IDs/maps/turns, cache persistence,
legacy migration and atomic rejection. Three SDL paths cover visible, hidden and
zero-duration replacement replay/save/load. CI needs no original assets.

This is the ordinary military NPC path. Original barbarian removal near the new
start depends on the still-missing barbarian subsystem. Native per-owner status
and acquisition-source bits, observer/cache invalidation timing, precise phase
interleaving, native loss popups and complete
ending/score/continuation remain open. It is not a complete native initializer or
full Civ1 parity.

Version0.44 adds [starvation callbacks and human defeat](CIVILIZATION_LIFECYCLE.md),
including a frozen saved outcome and a functional summary. Other original ending
artwork and scoring remain open.

Capital civil war can reuse an eliminated slot after 0.46. Replacement and loss
records retain their original generation. [Capital capture](POWER_AND_CIVIL_WAR.md)
