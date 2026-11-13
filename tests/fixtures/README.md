# Numerical native fixtures

`local_land_routes.json` contains 104 fresh local land searches executed in root
`0x1F0B3..0x1F5B1`, with adapted map and stack queries. Each row supplies a
15 by 15 synthetic map centered on `target`, `source`, a `single` base-movement
flag, neighboring `stacks` keyed by wrapped world coordinates, and the native
zero-based JSON `direction` (-1 means failure). Map digits are 0 ocean, 1--3 land
with movement 1--3, 4 ocean city, 5--7 roaded land with movement 1--3, and 8 roaded
ocean city. Maps use the native 80 by 50 wrapped world. These are cold local
searches. The native distance helper now executes directly; its metric is
max(absdx,absdy)+min(absdx,absdy)/2. The supplied stack scalar is the query mode2
count (root0x9821/0x98FA), rather than a defensive-strength estimate. Field caching
and coarse navigation remain separate.

`land_missions.json` contains 96 city-priority cases (root0x161C5..0x16240),
128 ordinary assignment decisions (0x167A5..0x169C6),64 complete task insertions
(0x19268..0x1943E), and96 fallback scores (0x1E932..0x1E9ED). All execute owned
instructions with synthetic tables/maps and adapted external services. Priority
rows contain turn,difficulty,city-slot,human,known,peace,walls,result. Assignment
rows supply base,x,y,region,role,sleeping,in-city and tasks with
x,y,region,role,priority,assigned-count. Insertions preserve ordered task lists;
route scores use remaining dx/dy,movement,roads,single-move,direction,heading.
These are bounded comparisons, not full mission or scheduler verification.

These files contain numeric expectations from isolated branches of the owned
DOS executable. CI reads only these numbers and synthetic game state; original
assets and executable bytes are not required or distributed.

`happiness_normalization.json` rows are:

`[population, specialists, happy_in, unhappy_in, happy_out, unhappy_out]`

The 80 cases execute native `0D07:6CE6`, including its repeated pair cancellation.

`happiness_buildings.json` rows are:

`[buildings, knowledge, oracle_active, chapel_active, unhappy_out, cause_icons]`

The 192 cases execute owned root `0xFC76..0xFE2E`. Each starts with population
13, no specialists, no happy citizens and 11 unhappy citizens. Technology and
active-wonder queries receive the indicated inputs; the executable performs the
building arithmetic, cause selection and normalization.

Building and cause-icon masks use Temple=1, Cathedral=2, Colosseum=4. Knowledge
uses Ceremonial Burial=1, Mysticism=2, Religion=4. Oracle is inactive when Religion
is known, so duplicate inactive combinations are omitted. Chapel means
Michelangelo's Chapel. These cases verify this phase; complete happiness-rule
parity is tracked separately in `docs/parity.json`.

`settlement_roaming.json` rows are:

`[terrain_defense, friendly_defense, friendly_penalty, unseen_land_neighbors,
food_sum, occupied_neighbors, empty_sector_ahead, direction, previous_heading,
expected_score]`

The 136 cases execute peaceful founder scoring at owned root 0x189D7..0x19186.
Direction indexes are 0..7 in native order; previous heading -1 is unspecified.
The first two supplied inputs intentionally vary: this executable's founder
branch skips the defense-score block used by other roles. They do not contribute
to the expected score. External map/occupancy services are adapted; complete
native unit planning is a separate open requirement.

`land_garrison.json` rows are:

`[home, own_defense, other_defense, adjacent_threat, walls, continent_posture,
population, defender_count, best_after_fortifying, earlier_defenders, retain]`

The 158 native city-guard cases cover root 0x1735F..0x17544. Other defense -1
means no other selected defender. External stack/selection queries are supplied.

`land_roaming.json` rows are:

`[role, observed, terrain_movement, random_draw, terrain_defense, friendly_attack,
friendly_defense, friendly_count, own_defense, unseen_land_neighbors,
occupied_neighbors, empty_sector_ahead, direction, previous_heading, score]`

The 256 cases execute owned root 0x189D7..0x19186 for land roles 1 and 2,
including the native observed/unobserved distinction and integer division.
External map/stack/visibility/random services are adapted. Complete observer-mask
state, target selection and scheduler comparisons remain separate requirements.

`land_attack_estimates.json` rows are:

`[attack, defense, terrain_defense, fortified, fortress, walls, attacker_veteran,
defender_veteran, movement_thirds, estimate]`

The 192 cases execute owned root 0x1A19E..0x1A439 before later combat difficulty
modifiers. Terrain defense is the original factor (2 means 100%). Attack 12 uses
the native wall exception; all tested units are ordinary non-barbarian land units.

`land_attack_scores.json` rows are:

`[estimate, enemy_stack_cost, attacker_cost, city, role, posture, base_attack,
friendly_stack_attack, score]`

The 160 cases execute root 0x18C88..0x18E3F with adapted queries. Costs are native
cost units. The denominator is the attacker's cost, not the selected defender's.
They cover integer ordering, threshold and favorable/unfavorable branches. Rare
bribery/forced attacks and the full strategic dispatcher are separate open work.

`elimination.json` contains120 native gates: turn,difficulty,native victim
(0barbarian,1human,2rival),remaining city count,result. Overlay05 executes the
last-city gate0x0E67, then the age decision0x0CB5 with an available first candidate;
0x0CCE is permanent refusal,0x0D0D permits replacement. Sixteen cleanup cases
execute0x0E67..0x0FC0 with adapted text/display/unit-deletion services. They
record every deleted unit slot and confirm clearing the victim exploration bit
on all4000 cells while preserving other bits. Replacement search/technology RNG
and human defeat are not verified by these fixtures.

## Discovery origins and replacement knowledge

`discovery_origins.json` has 64 synthetic grant-metadata cases from owned root
CA63..CADD/CEA2..CEBE and 64 complete borrowing loops from overlay 05:094F..09BE.
Grant text/wonder presentation is bypassed; borrowing adapts knowledge/grant
services and the previously verified Microsoft RNG. Each loop records its exact
final random state; one covers all 67 ordinary advances plus excluded Future Tech.
No original executable bytes or assets are included. Full initializer/site-search
random draws and per-owner acquisition-source/status bits remain outside this scope.

## Military replacement search

`replacement_search.json` has 41 synthetic cases executed from owned overlay05
0A4A..0D0D. Native distance and hut code execute; nearest-city, cached quality,
terrain, regions and RNG services are adapted. It records candidate coordinates,
attempts, final random state, paired identity and success/refusal. Cases include
BC/AD occupied continents, both identity halves, reused variants, late cutoffs,
exhaustion and suitable attempt2000 refusal. It contains no executable bytes.
The borrowing fixtures above intentionally disable the later search phase to
retain an independent check of its own random draws.

## Human outcomes and starvation callers

`lifecycle_outcomes.json` contains90 native settler-census/human-defeat cases
and18 starvation/delete/callback cases. Root15E13..15F98 census classification
and02558..02597 defeat branches execute on synthetic arrays; unrelated strength,
map/sidebar and ending display are adapted. Live type0 settlers count regardless
of activity. The defeat flag is-1, with no cities AND no settlers. RootD865..D8C1
records supported-unit deletion, population reduction, city destruction and the
neutral owner argument to05:0E67. It does not execute the full ending sequence.
Army/settlement-only fixtures explicitly disable human defeat because they omit
a viable human civilization; lifecycle tests exercise the enabled standard policy.
