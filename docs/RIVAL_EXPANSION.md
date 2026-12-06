# Rival settlement beyond the opening

Version 0.32.0 extends active land founders to later cities. Produced settlers and
spare founders continue moving and settling after their civilization owns a city.
The normal map displays the resulting units and cities using the existing renderer.

The DOS settler decision at `17149..17297` checks the current square and its neighbors before following a field destination. A qualifying local order replaces that destination. In the recorded Russian spaceflight, a Chinese settler headed for (68, 26) founds Mecca at (71, 13) in 1886. The licensed comparison checks the founding turn, nation, name and coordinates.

## Implemented path

The local settlement decision retains the owned executable's quality thresholds,
nearest-city condition, strict direction ties and city influence. If a rival
already has a city and this branch cannot settle/climb, a peaceful land founder
uses the native roaming score. Directions remain N, NE, E, SE, S, SW, W, NW.

The score combines heading inertia, a vacant friendly-unit sector four tiles
ahead, unexplored land and base food around that point, occupied neighbors and
the friendly-stack penalty. Stock weights and lookahead/sector sizes are exposed
in `rival_expansion` in rules.json; founding/influence data remains in
`rival_opening`. Disabling expansion preserves the opening-only path.
`stack_limit` is an AI avoidance preference; it does not limit player stacks or
stored unit counts.

Founders avoid foreign occupied cells/cities, ocean entry and already crowded
friendly tiles. The existing conservative foreign-neighbor guard remains.
Movement reuses the current game movement policy and preserves ownership checks:
public player commands cannot issue rival orders. Successful founding shares
normal naming, resource-limit and palace validation. A per-turn visited-cell set
prevents cycles on free rail movement without imposing a fixed move-count cap.

The owned role-zero branch bypasses the adjacent-defense score used elsewhere
in the unit planner. Its weight begins at zero; applying the other role's defense
formula would change founder choices. First strictly greater scores retain the
native direction order on ties. The selected heading is saved for the next move.

## Exploration and persistence

Each rival now retains its own explored cells, independently of the human map.
Current unit/city sight updates this memory; ordinary rival movement reveals only
the moved unit and its cargo, avoiding a full army scan for every step. Rival
exploration does not reveal cells or settlement notices to the human player.

Saves contain optional `foreign_exploration` entries (`owner`, unique cell indexes)
and optional `settlement_heading` on units. The save schema remains 3. Matching
older rules gain the expansion policy; older saves initialize rival memory from
current sight and start without a previous heading. Historical exploration that
was never stored cannot be reconstructed. Current saves retain the actual memory
and reproduce subsequent decisions. Invalid owners/cells/headings reject the
whole restore. JSON scenarios can supply `foreign_exploration` for isolated tests.

## Native evidence and validation

Owned root `0x1716B..0x172B3` supplies the local settlement branch. The peaceful
founder fallback at `0x189D7..0x19186` supplies scoring; `0x19186..0x191EB` retains
strict ties and stores the heading. Neighbor/stack filters are inspected at
`0x18790..0x189D7`; ahead-domain bounds are root `0x1C368..0x1C38B`.
The ahead point uses unwrapped bounds while its neighboring probes wrap. City
influence is overlay 20 `0x0386..0x0457`.
The executable identity is recorded in parity.json.

An isolated native oracle supplies map, occupancy and visibility service inputs.
Its 136 numeric score cases run in CI without original assets. This executes the
specified branch, not the complete native unit dispatcher. Integration checks
cover two owners producing founders, reaching four cities each over 100 turns,
save/reload at every turn, human-map independence, fog retention, disabled policy,
city limits, malformed state, world-seam scoring and terminating free-rail movement.

A separate generated-world run starts with the human founding Rome, selects
available research and advances 100 turns, with periodic saved continuation.
The checkpoint reaches 17 cities with all six rivals expanding and verifies
continued decisions after periodically restoring saves.
A deterministic artificial example is available as
`tests/scenarios/rival_expansion.json`; it begins with two rival cities ready to
produce settlers and ends after 100 turns.

## Remaining original behavior

Full AI and owner scheduling remain partial. Native settler engineering priorities,
join-city/density decisions, the complete strategic dispatcher, exact ZOC/diplomacy
exceptions, naval settlement and movement-chance/phase comparisons require further
restoration. The present path keeps the established slot/entity order and existing
movement/turn boundary. Its generated-world regression does not establish a full
original-game comparison. The founder-only generated regression disables the
later military policy to preserve its independent checkpoint. Version 0.33.0 adds
city guards and local land patrols in [RIVAL_LAND.md](RIVAL_LAND.md); target/attack
paths and opponent action presentation follow.
