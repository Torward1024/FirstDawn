# Unit orders and combat

FirstDawn 0.75.0 covers the nineteen requirements in the unit-orders package. The previous release had verified zones of control, home-city reassignment and disbanding, and trireme losses. The sixteen comparisons below cover the remaining contracts.

| Contract | Comparison |
| --- | --- |
| unit-catalog-behavior | All 28 unit definitions pass their contextual order matrix. Combat, engineering, cargo, air, diplomacy and caravan scenarios exercise their domain and ability exceptions against the executable catalog. |
| movement-cost | Sixty DOS terrain entries compare destination, remaining thirds and the next RNG state. Connecting road and rail, wrapped diagonal entry, failed occupation and disembarkation have separate tests. |
| orders-activity | The roster fixture and sentry scans cover waiting, skipping, preparation before fortification, waking, city activation and the retained or restored allowance. The stack picker uses roster-ring order. |
| orders-goto | The original and weighted player routes run from the same position. The classic land dispatcher reproduces the DOS mountain steps, while long, blocked, interrupted, unseen and wrapped routes also exercise save and resume. |
| settler-work | Worker-slot comparisons cover road, rail, fortress, irrigation, mining, clearing and pollution. Counter retention, water loss, parallel workers, Explosives and joining a friendly city have model and save coverage. |
| pillage | The native control branch chooses the nearest city for treaty consent, permits the Senate veto and consumes the allowance on a bare tile. The improvement and treaty scenarios cover protection and layer order. |
| sea-transport | Ship and cargo fixtures cover capacity, ring loading at a port, manual boarding, unloading and landfall, occupied coasts and sinking. The landing control is also exercised through SDL. |
| air-units | Fuel, contact and sortie comparisons exercise fighters, bombers, carrier recovery, a lost deck, city landing, patrol interruption, target eligibility and fuel exhaustion. |
| combat | DOS strength, defender and RNG comparisons cover terrain, veteran and movement modifiers, walls, mixed stacks, exposed stack loss, fortress and city protection. Visible battles and nuclear opening rolls use the same resolution path. |
| capture | Occupation scenarios cover census-based spoils, building loss, home units, capital and spacecraft loss, post-capture production and native-order technology selection. An unfinished decision survives saving. |
| civil-war | DOS gate and split fixtures cover power ranks, successor choice, transferred cities, both palaces, fleet and land stack order, home reassignment, treasury and knowledge after reload. |
| elimination | Native replacement-site, discovery-origin and lifecycle fixtures cover early respawn, permanent loss, cleanup, contacts, human survival and conquest. SDL exercises reported and resumed losses. |
| nuclear | Seventeen rival target selections cover warnings, reserves, range, treaties and SDI. Six native fallout runs compare city sizes, contaminated cells across the world seam and final RNG state. The protected garrison, affected neighbors, missile consumption and the DOS blast frame sequence have independent checks. |
| screen-unit-orders | The contextual DOS menu, stack icons and home cities, targeting pointer, confirmation, keyboard and mouse dispatch use installed art and checked input paths. The carrier scenario selects two units without closing the stack picker. All 28 types run through menu construction. |
| screen-combat | The CPU drawing calls yield 19 positions and holds per outcome. Every animation tick and all six IBM speaker timer streams have numeric comparisons. SDL tests cover visibility, loss reports and replay boundaries. |
| screen-capture | The captured city, spoils report, era-specific invasion, destruction news, native technology picker and civilization-loss report are connected to occupation, civil-war, elimination and save/reload scenarios. |

## Movement and orders

One movement point has three thirds. A manual land unit with exactly three thirds can always take its first step over ordinary terrain. With another positive allowance the DOS routine rolls against the destination cost. A refusal spends the allowance and leaves the unit in place. A manual unit leaving rail pays zero when both ends have roads. Entering rail from an ordinary road costs one third. A GoTo order pays the road cost in either direction. Stepping ashore spends the unused allowance.

Both players and rivals use weighted routing by default. Set `movement.improved_human_routes` or `movement.improved_rival_routes` to false to compare the classic land dispatcher in that role. The saved position retains the route policy. On the map, W delays a unit, Space spends the allowance and F starts fortification. A settler in a friendly city can add one population point with B. The stock joining limit is ten, configurable through `cities.economy.settler_join_limit`. A zero limit allows joining at any size.

## Reference and repeatability

The comparison uses the locally installed DOS executable identified by the catalog reader. Tests supply positions and inputs. The movement probe executes the original movement and random-number routines. It covers three terrain costs, five starting allowances and four seeds. The fallout probe supplies only the city and terrain lookups and records the writes and final generator state. Its target straddles the world seam and includes ocean and two cities.

The battle draw callbacks record the sprite number, position and hold time from both outcomes. Eleven approach frames hold for two ticks apiece. Eight bursts hold for four ticks apiece over the loser. The nuclear animation draws 28 source cells and repeats the last seven. The local driver comparison runs the IBM dispatch and timer entries and records the speaker reload and silence at every fast tick. The six fingerprints cover five conventional combat cues and the blast. These checks compare command output and timing. Display scaling and speaker hardware can change the final appearance or sound.

CI runs the numeric game and animation comparisons with synthetic positions and checks a hand-written tone and rest in both IBM sequence formats. To also compare the speaker periods with a local installation on Windows, run `build/cmake/firstdawn_unit_orders_tests.exe Source_Resources/ISOUND.CVL`. The public fixture contains coordinates, timing and checksums. Original pictures, driver programs, recordings and DOS save files stay local.

See [travel and navigation](TRAVEL_ORDERS.md), [air missions](AIR_CAMPAIGN.md) and the [parity inventory](PARITY_STATUS.md) for the related scenarios.
