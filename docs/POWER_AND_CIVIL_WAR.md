# Power standings and capital capture

FirstDawn 0.45 uses power standings to determine rival growth and production costs. The game
model can also preview how an ordinary capital capture would partition a rival
empire. Applying that split during play remains open.

## Standings, food boxes and production costs

At a completed turn, each active civilization scores one point per 32 treasury
units, eight per city population point, one per research advance counted and
one per ten shields of catalog cost for each living unit. The advance counter
preserves the distinction between starting knowledge and counted discoveries.
Inactive slots score zero. All seven physical slots receive distinct ranks,
with seven strongest. The earlier slot wins a tie.

The `power_standings` block in `rules.json` configures the weights and
`rival_cost_reduction_percent`. Under the stock rules, in AD years on
Prince, King or Emperor, a human in first place reduces the rivals' food-box
and shield-cost percentages by 20 points. For example, Prince changes from
120% to 100%. The shield adjustment covers the units and ordinary buildings
supported by rival production. Human cities keep their ordinary costs. The
native year comparison includes zero. The playable calendar skips from BC to AD.

Saves retain the ranks from the last completed turn in physical-slot order.
Fresh games and older saves without this field start with unknown ranks (all
zero) until the first refresh. An unrepresentable power total also leaves the
ranks unknown. Completing a turn that ends in human defeat preserves the
previous standings.

## What the capital preview calculates

`Game::civilWarPlan(capitalId)` takes the city before occupation and uses the
cached standings. The stock gate requires an ordinary capture of a rival
palace, at least five cities still belonging to the victim and a victim ranked
above the human. Even when another rival attacks, the original compares the
victim with the human. The original checks physical slots in order for a
recipient with no cities and no units other than settlers or nuclear units.
Selecting the human slot after the initial turn causes refusal.

1. Take the first palace in city-slot order as the anchor. A later palace on
   the civilization's original starting column takes precedence.
2. Keep the anchor region loyal. Visit other regions in ascending order, adding
   a region to the rebels when their population is at most the loyal total.
   Transfer whole rebel regions if their total exceeds half the loyal population
   and remains at most the loyal population.
3. Otherwise transfer the farthest eligible cities from the anchor, using
   horizontal wrap and `max(dx, dy) + floor(min(dx, dy) / 2)`. Earlier city
   slots win ties. The stock population target is one third, rounded up.
   If DOS exhausts eligible cities, it counts the last transfer again. The
   preview reports that progress counter separately from the unique city IDs.
4. For each side, pick the city with the smallest sum of distances to the
   others as its palace. Exclude the captured anchor from the loyal candidates.

`civil_war_planning` configures the city minimum, region balance and distance
and population thresholds. The native denominator includes a saved word at
`EB8A` whose gameplay meaning remains unresolved. The stock adjustment is
zero. FirstDawn numbers distinct map regions in discovery order and uses wide
counters. DOS ranks regions and groups smaller ones. The region visitation order
and resulting split can therefore differ on maps with several continents.

The preview consumes no random numbers and changes no ownership. Live capture
still needs the successor's identity and state, slot reuse across generations,
treasury and research inheritance, unit/home/stack transfers, palace updates and
the original notifications. The DOS refusal path selects a replacement palace
for the victim. Its production change also awaits capture integration.

## Native comparison

The numeric fixture contains 40 standings, 96 capital gates, 40 partitions with
palace choices and 90 food factors. It uses synthetic state. For the gate, the
split and fallback selector return through adapters. The partition cases run the
native city scan, assignment and palace selectors with synthetic region lookups
and occupancy services. Faction initialization and unit transfers lie outside
those comparisons. [Fixture](../tests/fixtures/power_civil_war.json)

The reference ranges are root `310D..32C8` (standings), `D453..D494` (rival
cost factor) and `143D2..14459` (capture gate). Unit and building production
read the same factor at `E5BA` and `EBCF`. Overlay 15 (hex `0F`) contains the city scan
at `003F..0105`, assignment at `0316..0498` and palace selector at `08BA..0979`.
