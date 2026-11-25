# Content and modding

For controlled starting maps and command replays, see [JSON scenarios](SCENARIOS.md).
The `combat` object in rules.json configures movement cost, veteran promotion,
difficulty attack percentages and stack losses. Unit flags `intercepts_air` and
`attack_exhausts_movement` select fighter/bomber behavior; existing defense,
veteran and wall percentages remain in `policies`.

## JSON documents

| Document in `assets/data/` | Purpose |
| --- | --- |
| `game.json` | Window, layout, input, turn confirmation, animation, blinking and saves |
| `rules.json` | World dimensions/generation and terrain/unit/city parameters |
| `limits.json` | Optional gameplay caps |
| `visuals.json` | Scene palette, atlas regions and terrain/city composition |
| `sprites.json` | Registry IDs and resource paths |
| `localization.json` | Selected/fallback languages and catalogue paths |
| `locales/*.json` | Interface text, placeholders and integer plural rules |
| `viewer.json` | Original resource gallery settings |

Schemas live under `data/schema/` and VS Code associates them automatically. Base
schemas describe complete documents; a partial mod may produce editor warnings
although its merged runtime document is valid.

## Caps

`limits.json` contains `map_width`, `map_height`, `map_tiles`, `units`, `cities`,
`city_population`, `money`, `research`, `turns` and `city_name_bytes`. Set a value to `null`
for no gameplay cap. Use an exact nonnegative integer, or a decimal string for
values above 9007199254740991. Map dimensions in `rules.json` choose the generated
world size; the separate caps decide what is permitted.

The default caps are null. Memory and storage types still impose physical limits;
there are no inherited 256-unit or 256-city gameplay ceilings.

## Game viewport

`game.json` window dimensions are logical pixels. The default 640x360 canvas at
`scale: 2` opens a 1280x720 window. With `resize_canvas: true`, physical resize
events recompute the canvas using that scale, exposing more map cells. City panels,
unit pickers, input regions and minimap camera bounds adapt together. The window's
minimum canvas is 320x200. Set `resize_canvas: false` for fixed-canvas integer
scaling/letterboxing. Rendering and mouse conversion use the existing SCRP/SDL
facilities; changing viewport settings does not alter saved rules or turns.
The resource gallery uses its independent `viewer.json` dimensions.

## City economy

Terrain `yield` records contain food, shields and trade. A terrain's optional `resource` provides a localized `id` and the complete replacement `yield` at a site. `world.resource_pattern` sets the block size, row and column steps, and polar exclusion. The `resource` and `shield_mark` layers in `visuals.json` bind the original artwork. [Stock values and examples](TERRAIN_RESOURCES.md)

Unit records contain
`shield_cost`, `population_cost` and `food_support`. `cities.economy` supplies food
consumption per citizen, food box base/slope, minimum center yields, the despotism
penalty threshold, worker scoring weights, default production and radius offsets.
The radius array defines eligible explored worked tiles. City centers and manual
assignments are reserved first, then automatic cities claim tiles in saved order.
No tile is worked twice. Manual locations survive turns; growth adds an available
worker, while population loss trims specialists and excess workers.

`population_per_step` converts city size n to inhabitants using `step*n*(n+1)/2`.
Civilization inhabitants sum these city counts rather than applying the formula
to combined size. Population points, roles and counters use exact unsigned 64-bit
storage. Derived inhabitants exceeding that range switch to a point display; this
does not impose a gameplay population cap. Unrepresentable economy updates are
rejected atomically. Rosters use bounded pages and sparse role exceptions, without
allocating one object per citizen.

`specialists` supplies `minimum_population`, `luxuries`, `taxes` and `science` for
`entertainer`, `taxman` and `scientist`. `specialist_cycle` contains each role once
and controls click order, skipping unavailable roles. Entertainers must remain
available at all sizes. Defaults are two points in the respective output, with
taxmen/scientists available at size 5. Falling below a role's minimum demotes it
to an entertainer. Manual allocation and sparse roles are stored in each city's
`labor` object; `research` is a saved civilization counter.

City trade is allocated to taxes, luxuries and science. Specialist income feeds the city's accounts directly. Worker ranking uses configurable priorities. The stock center minimums are zero because the original worker accumulator includes the center's tile output directly. `cities.economy.celebration` configures the minimum population and the trade bonus for each eligible government. Saves retain the rules and the city's celebration flag. [City economy comparisons](TERRAIN_RESOURCES.md)

## Turn confirmation

`game.json` supplies `turn_flow.confirm_end_of_turn`: `false` advances after the
last active unit finishes, and `true` waits for confirmation. A turn starting with
no active units always waits. Automatic advancement pauses while movement or a
dialog is in progress, including the new city's panel. If founding consumes the
only remaining unit, the empty army waits for confirmation, as in the manual's tutorial.
Loading an idle save also waits rather than advancing it on arrival.

`keys.skip` applies to the selected active unit. With no active movement left,
`keys.continue_turn` confirms the turn (Space and Return by default).
`keys.end_turn` retains explicit early completion (Return by default). These are
interface settings, outside saved rules, so changing confirmation preserves saves.
Simulations still advance only through explicit `end_turn` commands.

## Settler engineering

Each terrain has `work.road`, `work.irrigation` and `work.mine` records:
`turns`, `bonus` and `result`. Zero turns disables an action. A null result keeps
the terrain; bonuses affect trade/food/shields respectively. A terrain ID as the
result converts the cell, clears irrigation/mines and preserves roads. Unit
`work_per_turn` controls capability and progress; zero disables engineering.
Counters accept exact decimal strings. There is no small work-duration cap.

`improvements` defines road movement in thirds, automatic city roads/irrigation,
water-source terrain IDs, self-supplying terrain, offsets and whether cities can
supply water. The default uses cardinal water/irrigation neighbors; cities interrupt
the chain. Clearing forest/jungle/swamp does not require water. `bridge_terrains`
lists terrains whose road work requires `bridge_technology` (river and Bridge
Building by default). Automatic city roads still work on rivers.

Railroad requires an existing road and `railroad_technology`; fortress construction
requires `fortress_technology`. Both require land outside cities. `railroad_turns`
is multiplied by terrain movement; `fortress_turns` is added to terrain movement.
The defaults are four times movement and four plus movement, respectively. These
are work requirements before unit progress/optional mod technology multipliers. Overflow is
rejected. Matching 0.9.0 saves migrate the earlier engineering settings.

`road_auto_railroad` defaults to true: an unfinished road order re-evaluates a road
completed by another worker and continues as railroad if its owner has the required
research. Its accrued work counts toward the railroad duration. The worker that
completed the road stops; it does not automatically start a new project. If the
road appeared after a worker's turn slot, that worker keeps its road task and
counter in the save until its next slot. Matching 0.11.1 rulesets migrate this option.

`terrain_change_work` lists orders that re-evaluate changed terrain at their next
work slot; the default is `["irrigation", "mine"]`, and an empty list disables this.
The order must remain supported on the new terrain. Accrued work counts toward
the new duration, including a shorter requirement that is already satisfied.
Unprocessed workers retain their previous terrain/duration in saves until their
next slot. Matching 0.11.2 rulesets migrate this policy.

Unit `can_pillage` enables pillage. `improvements.pillage_priority` is a nonempty,
unique ordered list drawn from `irrigation`, `mine`, `railroad` and `road`.
The first present layer is destroyed, consuming remaining movement. The default
order matches that list; destroying a road also clears any railroad on it, even
if a mod places road before railroad. City tiles and embarked units are excluded.
Matching 0.10.0 saves migrate these fields. Shift plus the configured cleanup key
selects pillage; the unmodified key retains pollution cleanup.

Irrigation and mining exclude each other. Work starts by spending the current turn;
it continues after city processing on subsequent turns. A completed worker has
spent that turn and regains movement next turn. Activation cancels the task without
refund. Concurrent workers keep separate progress; obsolete tasks are canceled,
without applying a bonus twice. Cancellation preserves the worker's current
movement: a worker already processed this turn remains exhausted, while one whose
slot follows another worker's completion keeps its new movement. Exact interaction
with the complete DOS turn cycle still needs comparison.

The default Explosives advance has no work-speed effect. Mods can still set a
`worker_multiplier` technology effect; pollution cleanup ignores that multiplier.
Matching saves from 0.11.0 and earlier migrate the former incorrect bonus without
resetting accrued work. The corrected default speed applies to subsequent ticks.

Saves record tile flags and each worker's task, origin terrain and remaining work.
Matching 0.4.x saves migrate missing improvement fields and city-center improvements;
unrelated ruleset changes still prevent restore. Matching 0.5.0 saves also migrate
automatic workers, zero research and missing pollution state.

`improvements.pollution_cleanup_turns` and `pollution_yield_divisor` configure P
cleanup and rounded-up yield reduction (defaults 4 and 2). Cleanup uses independent
worker progress, without acceleration from adding settlers. A sixth tile field in
saves records pollution; original five-field tiles load with no pollution. Industrial
and nuclear pollution are implemented; global warming is pending. `visuals.improvements.pollution`
contains temporary palette rectangles; original DOS smudge artwork is unverified.

## Overlay example

```text
my-mod/
  data/
    limits.json
    rules.json
    visuals.json
```

A partial cap overlay can contain:

```json
{"units": 512, "cities": null}
```

Run with `firstdawn.exe --mod my-mod`. Repeat `--mod` to apply overlays in order.
Objects merge recursively; arrays replace the previous array, and explicit null
replaces the previous value. Records are not implicitly merged by `id`.

The gallery's `viewer.json` follows whole-file VFS replacement. The included
`modtemplate` demonstrates that behaviour.

## Original graphics

`game.json` sets `animation.unit_move_ms` (zero disables interpolation) and
`selection.blink_half_period_ms`. Animation affects presentation only; commands
and saved positions use whole tiles. Subsequent input waits for a slide to finish.
`visuals.json` supplies `unit_activity.sentry_tint`, `fortify_color` and
`fortify_thickness` in native tile pixels. City garrison and wall layers remain separate.
Its `improvements` object supplies eight `road` and eight `railroad` layers in
N/E/S/W/NE/SE/SW/NW order, `isolated_road`/`isolated_railroad` palette rectangles,
and `fortress`, `irrigation` and `mine` layers. A connection uses railroad artwork
when both paved endpoints contain a railroad or a city. Map and city previews
compose these above terrain and below cities/units.

Sprite names and filenames belong to `sprites.json`. Atlas palette, transparent
index and simultaneous palette remaps belong to `visuals.json`. Terrain backgrounds,
16 overlay variants, coast quadrants, corner masks and river-mouth regions are all
configured there. A terrain can connect to a configured set of other terrain IDs.

Cardinal variant bits are north=1, east=2, south=4 and west=8. Extended coast masks
use northeast=16, southeast=32, southwest=64 and northwest=128. Each of the four
coast quadrants selects one of eight entries based on its three adjacent cells.

The native scene explicitly applies `SP257.PAL` after decoding. Index zero is
transparent in overlay atlases; the original black index remains opaque. Unit
civilization colors are remapped simultaneously, without chained substitutions.
Rules' RGB colors are for diagnostic rendering and the minimap.

City background, icon, population digit, garrison frame and wall frame are distinct
layers. The font registry points to the user's `FONTS.CV`.
Optional `dialog_pattern` uses the same atlas/region layer format for the production
chooser background. The default is the 32x16 gray region at (288,120) in `civ1_coast`
(SP299.PIC with SP257.PAL). It tiles without stretching; omission uses a flat
diagnostic background. It references the user's existing atlas, not a copied asset.
`population.workers` and `population.specialists` select native 8x16 figures through
atlas regions. Their independent atlas retains citizen colors without unit remaps.

```powershell
.\firstdawn.exe --tile-catalog
.\firstdawn.exe --reveal-map
.\firstdawn.exe --tile-catalog --smoke-test --capture local/exports/tiles.bmp
```

Create `local/exports` before capturing. Catalogues and captures are local derived
resources and must not be committed. Game saves contain state and IDs, not artwork.

UI fonts use the `body`, `menu` and `small` roles in `visuals.json`. Each role
selects a registry atlas and FONTS.CV index; optional `codepoints` maps decimal
Unicode values to stored glyph slots. See [localization](LOCALIZATION.md).

## Research and production catalogs

New games save `setup.difficulty` and `setup.leader` independently of the ruleset.
`research.difficulty` is now the default for a new game or a pre-0.12.0 save; changing
the selected difficulty does not rewrite rules.json or prevent loading a game of
another difficulty. All existing difficulty-dependent systems use the saved value.
Save schema 2 requires this `setup` block. Schema 1 saves without it migrate to the
old default and the selected civilization's catalog leader. Invalid names/levels
reject the save without replacing current state. Pre-0.12.0 executables reject
schema 2, preventing silent loss of the selected difficulty.
`limits.json` optionally caps `leader_name_bytes`; null or omission disables that cap.

`game.json.startup` supplies native canvas dimensions, panels, portrait regions,
row height and artwork roles. `sprites.json` resolves these roles to LOGO.PIC and
DIFFS.PIC; their own palettes are preserved. Normal startup text uses localization.
The implemented route is main menu, difficulty, civilization, leader name and start.
World customization and geographic compensation are still pending.

`technologies` define `requires`, repeatability, effect keys and removed buildings.
Optional `rival_research` enables independent rival science. `cost_factors` lists
the five difficulty multipliers; `random_multiplier`, `personalities` and
`advance_weights` control selection at discovery. The selector shares the native
slot order from `research.offer_selection.order`, without the human offer filter.
`suppression_difficulty` selects the difficulty with delayed discoveries (`-1`
disables that gate); `suppression_range` draws a value and only zero succeeds
when the human lacks the selected advance. Turn zero skips this gate.
`excluded_technologies` contains `future_tech` in stock rules, matching the owned
executable's inaccessible rival prerequisites. An empty list permits repeatable
research after its normal JSON prerequisites are met. Absent policy means disabled.
`finance_policy.legacy_science_bias` identifies the shifted 0.25.0 personality
table for migration only; runtime policies use the corrected `science_bias`.
Existing stored rates and balances survive the correction.
Saved `foreign_research` entries hold owner, progress and future_technologies as
exact unsigned counters. Missing entries default to zero. Matching older rule
snapshots adopt this block; existing human and foreign knowledge remains intact.

`research` supplies difficulty/cost factors and explicit starting advances. These
starting lists and `bonus_technologies` are mod policies; original geographic
compensation is not yet implemented. Civilization records select names, leaders
and additional starting lists. F6 chooses research; F2 edits trade-rate tenths.

`research.offer_selection.order` maps native slots to technology IDs, with `null`
for unused slots. Every technology must appear exactly once. The default native
table has 72 slots; the alphabetical JSON catalog is not the native table order.
Above `minimum_difficulty` (inclusive), `period` filters out slots whose remainder
matches the discovered-advance count, after `protected_choices` eligible entries.
Defaults are difficulty 1, period 3 and two protected choices. Period zero disables
this additional filter. Prerequisites still apply. The count includes
`initial_advance_count` and known ordinary advances. A committed valid target stays
visible; capture acquisitions use separate eligibility and ordering. These policies
participate in save matching and matching pre-0.11.3 saves migrate.

Products carry technology prerequisites and obsolescence. Buildings add maintenance,
effects, category/scope, locations, required buildings/wonders and exclusion groups.
`enabled: false` keeps cataloged spacecraft products out of production until their
assembly is implemented. Effect keys without a consumer (diplomacy or
victory) are catalog metadata awaiting those systems, not functioning features.
Government effect sets and the calendar are also JSON. Terrain `shield_pattern`
is null or `[x_multiplier, y_multiplier, mask]`; the native grassland/river pattern
is `[7, 11, 2]`. Saves retain knowledge, rates, buildings, random state and calendar.

## Occupation rules

`capture.population_loss` controls the citizen loss on occupation.
`capture.gold_multiply_threshold` preserves the original plunder rounding branch.
`capture.building_survival_groups` contains alternative lists of ordinary building
IDs. One shared random draw chooses the surviving group; wonders are independent.
An empty group is valid; an empty group collection, duplicate IDs within a group,
unknown IDs and wonder/spacecraft IDs are rejected. These fields participate in
save ruleset matching. Matching pre-occupation saves migrate automatically.

## World generation and sizes

`generator.algorithm` selects `civ1` or the retained `development` generator;
legacy documents without that field use development ellipses and weights.
`generator.civ1` defines the native terrain-stage budgets, walks, latitude bands,
rainfall, erosion transitions, river attempts and default values 0..2 for
`land_mass`, `temperature`, `climate`, and `age`. `generator.sizes` is a list of
`{id, name, width, height}` presets; `world_size.<id>` optionally localizes the name.
The original reference is 80x50; larger maps scale area budgets and latitude.
Preset dimensions must be at least 8x8, as with existing world rules. There is no
new upper gameplay cap: `limits.json` and allocation checks apply before generation.
The canonical rules fingerprint retains base dimensions; saved `setup.world`
contains each session's chosen dimensions/settings. Loading uses those dimensions
for tile counts, entity/worker coordinates, wrapping, camera and minimap mapping.
A missing world block in an older save uses the rule document's base dimensions.
Changing gameplay or generator parameters still rejects an incompatible ruleset;
matching old ellipse-only documents have an explicit migration path.


### Building sales

Optional `rules.json` block `building_sale` contains `enabled`, `refund_percent`
(0..10000), `once_per_city_per_turn` and unique `categories` from building/wonder/
spaceship. Stock uses 100 percent, one sale per city per turn and ordinary buildings.
Omission disables manual sales. Refund arithmetic is exact and checked; `limits.json`
money caps apply to the resulting treasury. Categories do not make assembled ship
parts into city buildings. Saved `has_sold_building` and `sold_turn` record manual
sale history independently of bankruptcy liquidation. Older sentinel-only saves
remain readable, and matching old rule snapshots adopt the new block.
