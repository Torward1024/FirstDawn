# Rival city occupation

Version 0.39.0 makes ordinary occupation owner-aware and enables adjacent empty
city targets for rival military land units. The human can lose a city; rivals can
also take cities from each other. This is a bounded campaign step, not complete
native military strategy or civilization elimination. SCRP/pin are unchanged.

## Playable behavior

After the existing garrison decision, eligible rival military land units evaluate
neighboring empty foreign cities. The stock preference replaces the ordinary
roaming score with 999. Recorded peace prevents entry. A city with defenders
still requires combat; winning does not enter its tile. A later movement action
occupies it when movement remains. [Ordinary city missions](RIVAL_MISSIONS.md) now connect offensive land targets
and saved local/fallback routes; remaining native routing branches stay open.

Ordinary entry reuses the existing land movement charge. Occupation transfers the
surviving city to the moving unit's owner, reduces population by one, clears its
shields, preserves food and applies the existing correlated building-survival
groups. Size-one cities are destroyed. Wonders retain their city/controller
relationship or their destroyed history. The occupier keeps its own home city.
Remote units homed in the lost city are removed, including transport/cargo
consequences. Losing the human capital clears its saved capital reference.

Gold comes from the former owner's treasury and goes to the captor. With former
treasury G, pre-loss city size S and total former-owner population points P, the
existing formula uses `G*S/(P+1)` below the JSON multiplication threshold and
`(G/(P+1))*S` otherwise, preserving integer order. Amounts remain checked 64-bit
counters; money limits default to unlimited. Overflow or a configured cap rejects
the attempted capture atomically. Neither city effects nor payment are published.
This adapter recomputes P from current cities; exact native cached-total timing
across multiple captures remains unverified.

The captor also receives one eligible ordinary advance, even after razing. Human
capture retains its mandatory saved chooser. A rival automatically chooses the
highest `base + personality*coefficient` value; ties favor the higher original
technology ID. There is no prerequisite filter or research-menu rotation, and
Future Tech is excluded. The former owner keeps its knowledge. Normal discovery
effects apply to the recipient, with checked advance counters. The captured rival
city then uses the existing bounded production selector; the human's queue is
preserved by the earlier occupation path. Remaining production/mission branches
are not claimed complete.

Visible occupation interpolates movement and applies the city ownership change
and collateral unit losses in the action replay. Remote units removed through
home/cargo links keep normal fog visibility; only the occupier and local stack
are forced into the visible action. Human city loss reports the
captor, gold and acquired advance when applicable; hidden rival-only captures do
not expose a technology notification. No human research chooser opens for a rival
reward. quick save/load and post-capture diplomatic pauses retain committed rewards and
continue the turn without granting them again.

## JSON and persistence

Optional `rival_occupation` contains `enabled` and `empty_city_score`. Absent typed
policies are disabled; stock JSON enables the native score 999. Valuation uses
the existing `rival_research.advance_weights` and civilization personalities,
even when ordinary rival research is disabled. Enabled occupation requires that
valuation catalogue. Movement, limits, building losses and normal texts remain
in their existing JSON documents.

Schema-3 state already stores city owners, owner treasuries/knowledge and the
saved human capital. No new capture-specific save fields are needed. Compatible
older rules adopt the optional policy without performing an occupation. Pending
turns retain the existing queue/path/cache/events and discovery results. Action
replay itself remains transient presentation of committed model state.

## Evidence and checks

The supported owned executable hash is in [parity.json](parity.json), checked
again for this delivery. Root `0x14394` handles occupation, `0x145A0` building
masks, `0x145FD..0x14614` both treasury owners, `0x146BB` the new city owner,
`0x148E4` acquired knowledge and `0x149DC` rival production. The earlier ordinary
effects audit is in [ORIGINAL_LOGIC.md](ORIGINAL_LOGIC.md).

Root `0x14A94..0x14C49` scans acquired advances in descending native ID order;
the deterministic value helper at `0xD045..0xD076` uses signed weight bytes and
the recipient's personality. Ninety-six independent synthetic cases execute
those owned selection/value branches with knowledge/string services adapted.
They include ties, already-known candidates and Future Tech exclusion.
Root `0x18F67..0x18F8C` supplies twenty empty-city priority cases, with the map
flag query adapted. These are isolated numeric comparisons, not a whole native
turn or controlled DOS capture replay.

`tests/occupation.cpp` adds 908 checks: human/rival victims, treasury isolation,
knowledge without prerequisite closure, production, capital loss, razing, home
and cargo cleanup, peace, disabled policy, wide-counter rollback, separate combat
and entry actions, saved post-capture contact continuation and old-rule migration.
Three independent SDL paths cover visible, hidden and disabled-animation replay
with queued input and quick save/load. A CLI scenario exercises one complete capture turn.
A zero-duration replay case verifies that queued Return/Space confirmations do
not advance a second turn. Save/load barriers observe events and full saved state.
CI fixtures contain no original assets.

Capital civil war/replacement palaces, spaceship resets, elimination/respawn,
barbarians, complete contact/reputation effects, native observer masks, all
movement exceptions and full conquest presentation remain open. Next are distant
remaining native routing/task branches and civilization lifecycle work in the
complete [roadmap](ROADMAP.md).

Version0.41 adds [late military rival elimination](RIVAL_ELIMINATION.md). Earlier
replacement, initializer effects and the original human/ending branches remain open.
