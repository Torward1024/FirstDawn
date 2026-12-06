# Original behaviour notes

These notes separate reference-backed behaviour from prototype assumptions. The
local DOS executable version/localization has not yet been identified conclusively.

## Treasuries and trade budgets (0.23.0)

Owned root `0xF973..0xF9F8` allocates trade after corruption: round luxury and
tax shares by adding five before division by ten, cap taxes to the remainder,
then assign science what remains. All 66 valid rate combinations are compared
at seven trade/corruption pairs (462 cases). The implementation uses quotient
and remainder arithmetic to retain these rules without overflowing wide counters.
Specialists and building bonuses continue after allocation. F2 edits luxury/tax
in tenths, with science as the remainder; saved foreign policies use the same
calculation and remain independent of the human rates.

`0x12F07..0x12F24` credits the active owner's city taxes unless its government
is anarchy. `0x135F9..0x13770` then visits ordinary buildings in native catalog
order, excluding the palace flag. Anarchy also skips upkeep. Barracks add one
maintenance for each of Gunpowder and Combustion known by their owner. Unlike a
different executable used for navigation, this owned branch has no difficulty
surcharge. If a charge makes the treasury negative, it clears the shortfall,
removes that building, adds its shield cost and continues charging later buildings.
648 synthetic cases compare income, surviving buildings and final treasury across
owners, governments, funds, taxes and barracks technologies. Local adapters skip
presentation calls and provide only the native shift/technology/clamp services;
public fixtures contain numeric state and content IDs, not original assets/code.

FirstDawn now applies these branches to each owner, with an optional
`rival_finances.enabled` block enabling cash flow in the existing rival city phase
(`city_growth.enabled`). Income is recalculated
after completion so new buildings affect that city's taxes and upkeep immediately;
abandoned cities do not collect taxes. Human settler completion repairs worker
allocations before this recalculation. Other owner balances and human notifications
remain independent. Matching older saves adopt the block; disabled/omitted foreign
finances retain the prior behavior. Exceeding any configured treasury cap or the
counter range rolls back the entire turn, including RNG and every owner's state.

F2 provides a read-only draft budget until Apply/Enter. It displays current-city
taxes, upkeep, balance, science and luxury yields; growth, production and forced
sales can change actual next-turn cash flow. This is a development panel, not the
complete original budget interface. `--budget` opens it directly. The independent
`tests/scenarios/budget.json` checks two turns and a final treasury of 22.

Money/city/unit caps remain JSON options, defaulting to `null`; DOS narrow counters
and ceilings are not imposed. Owned root `0x2507..0x251A` explicitly clamps the
active owner's treasury to 30,000; that legacy ceiling is not copied into gameplay.
Tests preserve exact balances above `2^53` and saves
with 257 cities and 1,100 units. A user-facing advanced-settings selector for
unlimited/custom/verified original limits remains planned. Rush purchases, complete
initial treasury policy, automatic rival rates/research and exact full owner-phase
timing are still pending. No SCRP change was needed for these Civ-specific rules.

## Aircraft and civilian production scores (0.22.0)

Owned root `0xBD44..0xBD8F` admits fighters when globally active plus queued
fighters are below half the human bomber count and treaty bit 2 is absent.
The non-land weight at `0xBDB0..0xBE02` applies to aircraft as well as ships:
continent defense must reach eight, then global active/queued counts scale by
defense and army size. `0xBF01..0xBF14` doubles the aircraft score after the
cost/strength/movement ratio, before later military weights.

Caravans at `0xBAA5..0xBAF2` use economic scoring. With fewer than three routes,
their base is `max(3, 10 - trade / 2 + 2 * routes)`; otherwise it is 99.
Diplomats at `0xBB18..0xBBB9` also default to 99. With a human player, no treaty
bit 2 and no globally queued diplomat, the branch draws one of five knowledge
words **before** checking its geographic opportunity flag. If the sampled word
contains human knowledge missing from the rival and that flag is set, the base
is `clamp(own discoveries - human discoveries + 10, 5, 10)`.
Both civilian scores receive the building branch's posture, personality and
barracks adjustments. Strict comparison preserves the first candidate on ties.

The opportunity flag is written at `0x16540..0x16568`: some continent must have
positive owned defense and more than one human city. The game derives this from
current physical land components, not human exploration. Native cached statistics
and exact update timing remain pending. Five explicit JSON knowledge groups follow
native technology order (16 entries per full word); all technologies must belong
to exactly one group. Group count, unit bindings and numerical weights are moddable
through optional `rival_extended_selection`. Matching older saves adopt the block;
omitting/disabling it restores the preceding selection behavior.

280 synthetic supplied-candidate decisions match isolated owned execution: 160
aircraft, 72 caravan and 48 diplomat inputs. Comparisons include random-call counts
and arguments, with treaty, queue, route, knowledge and threshold boundaries.
The test adapter supplies the native RNG and clamp services; fixtures contain no
original instructions or resources. Integrated tests cover aircraft owner/home,
fuel/veterans, save/replay, rollback after a consumed random draw and disabled rules.
`tests/scenarios/air_production.json` selects/completes a fighter and bomber in
three turns without original assets.

Diplomat/caravan winners currently preserve the queue: their native completion
and mission branches are still pending. They are compared rather than filtered
out, so they can prevent a military choice. Nuclear/spacecraft candidates still
defer selection. Runtime diplomacy and trade-route creation are not integrated;
the treaty/route branches are verified with synthetic inputs. Full availability,
caller/phase parity, special completions and air missions remain open. SCRP is
unchanged; these rules and adapters belong to FirstDawn.

## Continent strategy and naval choices (0.21.0)

Owned root `0x162DE..0x165A5` assigns continent postures from force/city totals,
relations, area, settlement capacity and technology. Local isolated execution of
288 synthetic inputs verifies posture codes 0, 1, 2 and 5, including war, treaty,
barbarian-city and threshold branches. The technology gate at `0x16492` is native
advance 7, **Map Making**, in the DOS advance table. Each ship also has its own prerequisite.
The branch's aggregate roster includes the evaluating civilization. Public fixtures
contain only synthetic numeric inputs and results, with no original code or assets.

`0x15E93..0x15EEE` counts unit attack and defense on non-ocean tiles. DS `0x6C2C`
holds defense, despite an external reference naming it attack. FirstDawn collects
actual units/cities for every owner on the current eight-connected land component;
ships in the ocean do not defend that land component. It derives area and raw
settlement-site counts from current physical terrain and the existing site rules.
Native stored geography, packed virtual garrisons and phase-cached statistics are
not reproduced by this collection pass.

When selecting a rival queue, `rival_strategy.enabled` replaces the fixed posture
with this calculation. JSON supplies the technology gate and ratio/capacity weights.
The live game has no diplomacy state yet, so relationships remain unknown: no war
or treaty is inferred from human fog or nearby units. The isolated war/treaty
branches are verified but are not yet reached through an integrated diplomacy
phase. Scheduled per-owner strategy updates, automatic reselection on a changed
posture and the selector's separate strategy-5 flag remain pending. If custom rules
lack native site metadata, `rival_selection.weights.strategy` remains the fallback.

Naval scoring at `0xBDB0..0xBE02` requires at least eight points of continent
defense, then scales global active/queued units by that defense and the army size.
`0xBE4E..0xBE73` permits transport-role ships only under posture 5 and multiplies
their intermediate score by 3/2. `0xBEE3..0xBEFD` applies a warship factor of 2
or 4 for strategic postures. Carrier type 23 is skipped at `0xBC88`; this excludes
it from automatic choice, not from human production. All these parameters and
the excluded-unit list are JSON. 216 synthetic decisions match owned execution.
Ordinary ship completion reuses the existing owner/home/veteran/cost path.

Old matching saves adopt the new optional block. Disabling/omitting it retains
the earlier fixed-posture selector and defers naval candidate sets. Air, diplomat,
caravan and spacecraft candidate sets still retain the current queue; remaining
special completions, fleet orders and full opponent play are pending. No SCRP
interface or engine pin changed. `tests/scenarios/naval_production.json` exercises
selection and completion of a trireme after a militia in two turns.

## Rival economic production choices (0.20.0)

The owned root selector begins at `0xB16C`. Isolated execution from `0xB69A`
supplies the candidate list after availability/UI work, along with synthetic
city/unit records. Adapters provide continent lookup, tile occupancy and defender
count. It verifies score selection, not the complete caller or candidate builder.
258 independent public input/output fixtures match this branch without shipping
executable bytes or original assets. Roles come from DS `0x1148` in each 34-byte
unit record; economic personalities come from DS `0x1516` in 58-byte civilization
records (skipping the barbarian record).

`0xB856..0xB874` selects militia for an empty army under an early government.
`0xB895..0xB8FA` sets garrison urgency from occupancy, population and defender count.
`0xBCD8` filters settlers using net food and existing/queued founders. Land scores
at `0xBD8F..0xBEDF` combine continent counts and queues, role, cost, movement,
attack/defense and personality. `0xBF14` penalizes large armies; `0xBF26` applies
the peaceful multiplier. Strict comparison preserves the first equal minimum.
Ordinary building formulas use shields, trade, corruption, population and food;
`0xBC20` applies strategy/personality/barracks factors with signed truncation.

JSON `rival_selection` enables these branches and supplies roles, personalities,
building formulas and weights. `army_threshold: -1` disables the score penalty;
it is not a unit cap. This historical increment configured `strategy: 0` and
the native no-war multiplier. The original per-continent planner, its strategy-5
flag and diplomacy state are not integrated. Unsupported special/naval/air unit
candidates or spacecraft leave the current queue unchanged rather than silently
removing a potential winner. Low-priority wonder scores can still select a wonder,
whose completion remains pending. Ordinary availability uses the existing partial
owner-aware checks; it has not been compared end-to-end with this native caller.

Selection runs while a founding settler is still present, matching overlay 20's
call order. Completed units/buildings trigger reselection. Regions reuse the
eight-connected, non-wrapping game labeling without native four-bit packing, but
are recalculated from the physical map rather than stored in the native region
table. Yield/worker policies remain provisional. Score arithmetic is checked
64-bit arithmetic; overflow rolls back the turn instead of emulating DOS overflow.
Older matching saves adopt the optional block; omitting/disabling it preserves
the previous queue behavior. No reusable SCRP API changed.

Rival settlers now complete when selection is enabled. `0xE5C6..0xE5F4` leaves a
size-one founder pending on Chieftain. `0xE6F3..0xE73F` removes one citizen after
allocation; at size one, higher difficulties preserve the last city or abandon
another city. DS `0x6AE6 + owner * 2` supplies that city count. Native reallocation
after abandonment leaves a unit without a home or barracks veteran flag. The
equivalent persistent unit survives FirstDawn's city cleanup; manual workers are
repaired after population loss. Twenty isolated founder cases cover these branches.
Further expansion orders for the resulting settlers remain pending.

Ordinary buildings use the same rival difficulty factor (`0xEBB5..0xEC79`), set
their owner's building bit (`0xECD2..0xED01`) and discard surplus shields
(`0xEE36..0xEE44`). 315 isolated cases cover all 21 ordinary types, five
difficulties and below/exact/above-cost stores. Rival completion cannot replace
the human capital or publish human notices/free advances. Modded ordinary
buildings granting free advances stay pending until rival research is supported.
These building completions require `rival_production`, independent of selection.
Wonders, diplomats, caravans, nuclear units, spacecraft, finances/research,
automatic strategy and exact native city/owner phase interleaving remain open.

## Rival military production (0.19.0)

Owned root `0xE5A6..0xE60E` compares and subtracts the unit's catalog cost times
the city cost factor. The base factor is 10 for the human and 16/14/12/10/8 for
rivals across the five difficulties. JSON `rival_production.cost_percent` expresses
those rival prices relative to human shield prices as 160/140/120/100/80.
Unit and ordinary building shield thresholds at `0xE5BA` and `0xEBCF` read the
same factor as rival food boxes. Version 0.45 applies the ranking adjustment
to both kinds of production.

`0xE636..0xE65E` passes owner, unit type and city coordinates to allocation;
`0xE6C0..0xE6F3` applies the barracks veteran flag. The allocation routine at
`0x92C7` assigns the same-owner city at those coordinates as home. Ordinary rival
units reach `0xEAFA` with the unspent shields; human completion reaches `0xEB08`
and clears them. The prior `0xE55E..0xE594` branch suppresses shield income during
disorder but still permits completion from sufficient stored shields.

FirstDawn completes at most one ordinary unit per rival city phase, with its owner,
home, movement, fuel and veterans. All 24 ordinary land/naval/air types are covered.
It uses the owner's technology and location eligibility and leaves human balances,
notices and exploration untouched. `limits.json` replaces the fixed native roster:
at a configured cap the pending store is retained without allocating an ID.
Modded percentage prices round down with a minimum of one shield. The optional
`rival_production.enabled` block requires the existing `city_growth.enabled` rival
city phase; omitted/disabled production leaves those cities accumulating shields.
Earlier matching saves adopt the block without resetting their current stores.

Private isolated execution checked 724 cases in the owned branch: 24 unit types,
five difficulties, human/rival ownership, threshold boundaries, surplus, barracks
and disorder. Public tests use synthetic states and numeric expectations only.
The native call at `0xEAFA` reselects the queue; 0.20.0 adds the bounded selector,
settlers and ordinary buildings described above. Diplomats, caravans, nuclear
units, wonders and spacecraft still do not complete for rivals. Neither this
increment nor the existing movement initialization restores strategic unit orders,
full rival unit phases or exact native owner/city interleaving.

## City food phases and rival stores (0.18.0)

Owned root 0xD453..0xD494 selects the native city cost factor: 10 for the human,
16/14/12/10/8 for rivals at difficulty 0..4. Root 0xD775..0xD9CE resolves the
preceding turn's signed food store; 0xE53A..0xE55E adds new food minus citizen
and settler consumption afterward. Shield accumulation is at 0xE55E..0xE594,
with civil disorder suppressing the new shields. These branches were executed
locally with synthetic city/unit records and adapters for deletion/redrawing.
CI uses independent numeric fixtures, never executable code or original assets.

Reaching `(population + 1) * factor` grows once and discards the old food surplus.
A granary retains `5 * (new population + 1)`, including for rivals; this uses
the human-sized next box rather than half the rival threshold. The aqueduct gate
is applied afterward: blocked growth still resets food, including the granary's
value calculated for the attempted increase. JSON growth caps and retention effects
generalize these constants. Configured population limits prevent growth and cap
food at the current threshold as an extension.

A negative store first removes the first supported settler in native unit-slot
order, otherwise one citizen. Size zero destroys the city. FirstDawn chooses the
supported founder with the lowest per-owner roster slot. Food debt is stored
separately as unsigned `food_deficit`, mutually exclusive
with positive food, preserving the full counter range. Old saves default it to zero.
The city panel displays negative stores and existing generic event messages report
human losses/growth; foreign events do not expose hidden city names.

`city_growth.enabled` enables these phases for all owners and rival food/shield
collection. `rival_food_box_percent` scales the existing JSON food-box formula by
difficulty, with stock values 160/140/120/100/80. Omitting the block retains the
older prototype city loop for custom rulesets. Earlier matching stock saves adopt
the new block without changing their current population, stores or terrain.

Native food phases also allow growth from previously sufficient stores during
disorder. New yields and worker assignments use the resulting population. Worker
ranking and general yield formulas remain provisional. From year zero, when the
human leads the standings on difficulty 2 or higher, rival food boxes use a
factor two points lower. Version 0.45 implements this branch with saved ranks.
[Power standings and capital capture](POWER_AND_CIVIL_WAR.md)

Celebration growth, exact per-owner/city interleaving, native
starvation dialogs, rival queue decisions, finances and research remain pending.
Ordinary rival unit completion was added in 0.19.0 as described above.

## Civilization economy isolation (0.17.1)

City queries now resolve government, trade rates, technology prerequisites and
technology effects from the city's owner. Foreign manual/automatic workers use
physical tiles in their city radius independently of human exploration. This fixes
ownership leaks in the existing economy formulas; it does not validate those
formulas, worker ranking or foreign difficulty adjustments against native turns.

The optional `foreign_economies` save/scenario array stores each foreign owner's
government and trade rates. Omitted entries use JSON starting defaults, including
in earlier saves. Version 0.25.0 adds native initial treasury/rate policy and
automatic rival budget decisions (described below); government decisions remain pending. Human commands retain ownership checks even though
production availability can now be queried for a foreign city. Rival spacecraft
availability remains disabled until independent spacecraft state exists.

Pyramids and Great Library human-wide effects resolve a human city even when a
rival founded first. World-wide wonder obsolescence remains shared intentionally.
Synthetic tests exercise those ownership boundaries and save/replay compatibility.
Rival growth, production completion, research and native production selection are
still pending; this release does not advance those foreign city phases.

## Terrain generation and larger worlds (0.13.0)

The terrain stages are reconstructed from the supported local CIV.EXE (SHA-256
in `parity.json`), overlay 07. Land deposition is at 0x08BE..0x0A32; its caller
at 0x0073..0x01B0 accumulates cloud pixels and repairs diagonal connections.
The budget is 640/960/1280 deposited pixels, including overlaps between clouds,
not a requested final land percentage. Temperature occupies 0x01B1..0x02A3,
west/east rainfall 0x02A4..0x046C, erosion 0x046D..0x0573 and river attempts
0x065C..0x08BD. Direction tables are at DS:0x1882/0x18E4 and the scratch-color
to terrain table at DS:0x2B56. Rainfall changes a tile even when that tile's
random moisture subtraction exhausts the incoming rain. River attempts restore
the previous terrain when they fail; accepted sources alter nearby forests.

A private emulator executes these original routines with pixel, blit and RNG
adapters and skips presentation. For seeds 1, 42, 12345, 0 and UINT32_MAX with
five different setting tuples, the C++ result matches every one of the 4,000
terrain cells and the final RNG state. CI checks the resulting synthetic-input
hashes/states and all 81 customization combinations without original assets.
This validates these terrain stages, not a complete native new-game sequence.
Version 0.14.0 adds the finalization and isolated start stages described below.
Special-resource/hut gameplay, river-bank orientation and navigation graphs
remain pending. Geographic bonuses and multi-civilization allocation are
described in the 0.15.0 and 0.16.0 sections below.

`generator.civ1` stores the stage parameters and default land mass, temperature,
climate and age. `generator.sizes` supplies selectable width/height presets:
80x50, 120x75 and 160x100. The latter two are extensions: deposition/erosion and
river targets scale by map area, latitude uses the original reference height,
and cloud walk size remains configurable. There is no hardcoded maximum world
size; JSON limits and representable/allocatable dimensions still apply. A map
without hills terminates river generation instead of repeating source search.
New Game uses configured defaults; Customize World exposes all four parameters.
Native CUSTOM.PIC supplies artwork. Exact original popup placement/transitions
and random defaults for the uncustomized DOS path are not yet claimed.

Saved `setup.world` records dimensions and the four settings. Loads restore the
map directly and update camera/minimap dimensions without regenerating it.
Matching pre-generator saves migrate with their original terrain and RNG intact.
The old development generator remains available for legacy/modded rule documents.

## Polar terrain and first-civilization placement (0.14.0)

Overlay 07 labels eight-connected land and water regions at 0x0A33..0x0DCD,
without connecting across the horizontal seam. This region pass does not alter
the terrain. Its navigation graph builders at 0x1142..0x170B remain unimplemented.
City-site evaluation at 0x0EC4..0x1141 precedes the polar pass at 0x0DF0..0x0EBE:
the first and last map rows become arctic, then twenty iterations place tundra at
random columns on rows 0, 1, 48 and 49, in that order.

Only plains, grassland and river centers receive site scores. The evaluator uses
the 21 offsets at DS:0x2498/0x24C2, with double weight for indices below nine and
another doubling for index zero. Index zero is the north neighbor, not the center.
Base scores combine the native ordinary/special yield records with potential
terrain work: a negative irrigation descriptor contributes `-1 - descriptor`;
otherwise a negative mining descriptor contributes twice that value. The
grassland/river shield-pattern adjustment and center penalty are applied before
clamping and encoding the final quality. All weights, score pairs and thresholds
are editable under `generator.civ1.finalization`; they are site-selection values,
not additional special-resource yields in the city economy.

The special/hut coordinate lattice is confirmed at root 1B05:1828/1886.
Site evaluation considers special potential and the start sampler avoids hut
positions. The game also uses the resource lattice for map art and worked income. Hut discovery and rewards remain open. [Terrain resources](TERRAIN_RESOURCES.md)
Overlay 05 at 0x0A54..0x0C16 samples candidate coordinates inside an eight-tile
margin. Initial quality 12 relaxes every 32 attempts, and the minimum 32 eligible
sites in the region relaxes every 64 attempts. Version 0.14.0 restored this sampler
for the first civilization with no pre-existing cities or rivals. Version 0.15.0
extends it with the initial rival allocation and distance checks described below.

Five private original-code executions match all 4,000 final terrain cells, every
quality value, the selected coordinate and final RNG state. The inputs are the
same five terrain traces above; native scoring/clamp/resource routines execute
with the DOS shared data/stack segment. Public tests store only the resulting
hashes and numerical outcomes and run without original files. These comparisons
validate isolated procedures, not an entire original new-game sequence.

Two extensions are deliberate. Region storage retains every connected component
instead of DOS's fourteen ranked regions and pooled remainder. Extremely fragmented
maps can therefore select different starts; normal trace regions produce identical
results. Polar patches scale with world width, and placement retains eight-tile
margins where possible on larger worlds. A configurable search budget defaults
to 4,096 attempts, followed by a deterministic best-quality land scan outside
the poles; an impossible map reports an error. This avoids an unbounded native
human-start loop on modded/tiny worlds. No land is manufactured for the start.

Game saves retain their existing tiles and random state. Matching 0.13 rule
documents migrate by adding only finalization configuration, without regeneration.
The legacy development generator alone keeps its fixed cleared start for explicit
test fixtures and modded development rules.

## Competition and initial participants (0.15.0)

Overlay 05 at 0x012E..0x01C0 offers seven through three total civilizations.
Slots pair Romans/Russians, Babylonians/Zulus, Germans/French, Egyptians/Aztecs,
Americans/Chinese, Greeks/English and Indians/Mongols. A count N enables the first
N slots; the native menu lists their primary identities, then their alternatives.
The JSON `competition` object holds these pairs, menu choices and placement settings.
`--civilizations 1` provides an additional solo mode with every identity available.

Initial slots are processed in ascending order, including the human's chosen slot.
At 0x09E7..0x0A48 each rival repeatedly draws a native identity until its slot
matches; this rejection sampling preserves intervening RNG calls. Start sampling
requires distance `max(dx,dy) + min(dx,dy)/2` from earlier starts, with horizontal
wrapping. The minimum distance starts at ten and relaxes every 64 attempts.
The native rival failure path at 0x0CB5..0x0D0C removes unsuccessful participants;
the human retains the bounded fallback described above. Extended/tiny worlds
never place opposing initial settlers on the same cell and may have fewer rivals.

Five private executions of the original identity and placement procedures match
all participant identities, coordinates and final RNG states, including human
slots other than one. They begin after the verified polar stage with no cities
and the native initial negative continent-occupation flag. These are isolated
procedure comparisons, not a replay of every initialization call in DOS.

Saves record requested competition, identities, slots and initial coordinates.
Older matching saves retain their original solo state without creating rivals.
Each identity has JSON-bound unit/city atlas variants using the existing SCRP
indexed-image API. Version 0.16.0 adds the compensation below; 0.17.0 adds
opening settlement actions. Independent economies and complete native turns/screens
remain open.

## Startup settings and presentation (0.12.0)

Overlay 05 at 0x003A..0x005E builds the five-entry difficulty menu and stores the
selected index in DS:0x6B06. The string is at root image 0x2D686. Native setup uses
DIFFS.PIC; the portrait rectangles are x=21/80 alternating, y=6+35*level, 53x47.
After choosing difficulty, the native handler copies the chosen portrait to x=20,
y=100 and presents the competition/civilization sequence. These image bindings
and the five difficulty values are used by the current startup screens.

The reconstructed route currently supports new/load/resume, difficulty,
competition, civilization and editable leader identity. Versions 0.13.0-0.15.0 add
the terrain stages, world customization and competition described above.
The full original route also has EARTH and the creation narrative. Version
0.50 adds the main-menu Hall of Fame. Initial native
resolution comparisons use the owner's LOGO.PIC/DIFFS.PIC with embedded palettes;
complete DOS transition/menu fidelity remains open.

Difficulty is saved per game and feeds the existing research, happiness, combat
and pollution implementations. Their broader native parity remains independently
tracked. The leader name is saved independently of civilization defaults. The
optional name cap is a JSON mod policy; the engine supplies UTF-8 primitives.

## Research offers and starting knowledge (0.11.3)

The native research selector in the unpacked root image at 0xC8BA..0xC987 tests
prerequisites before building its list. At 0xC911..0xC915 it protects the first two
eligible choices. Above Chieftain, later slots are omitted when the native slot
number minus the discovered-advance count is divisible by three (0xC91F..0xC932).
The loop covers all 72 native slots; four unused slots precede Future Tech.
The JSON catalog is alphabetical, so explicit native slot IDs are necessary.

`research.offer_selection` preserves this mapping and policy. With the default
initial advance count of one and no bonus knowledge, Chieftain offers Alphabet,
Masonry, Bronze Working, Ceremonial Burial, Horseback Riding, The Wheel and Pottery.
Higher difficulties omit Ceremonial Burial and Horseback Riding on this first
cycle. Acquiring knowledge changes later offers. Prerequisite eligibility remains
separate from the offer list for other acquisition paths. Existing committed
targets remain visible in FirstDawn; full DOS chooser/phase comparison is open.
Capture uses its own eligibility; its current reverse JSON-catalog display order
has not been established as the native slot order.

## Geographic starting compensation (0.16.0)

Overlay 05 0x0FCF..0x143D scores each active civilization using its original
pre-polar continent. The nearest rival on that continent contributes 0/1/2 points
at distances below 10, below 20, or at least 20; isolation contributes four.
Two or more river cells in the surrounding 3x3 add two points. Otherwise three
or more grassland cells add one. Continent area divided by 50 selects bonuses
0, 0, 1, 1, 2, with larger bands retaining two. Ocean regions are counted separately
in DOS; their similarly numbered regions must not inflate a continent's area.

Each participant receives compensation relative to the highest score. A deficit
greater than three first grants an extra starting unit (a settler in the default
rules) and consumes three points; each remaining point grants an advance.
Root 0xC2B9..0xC3D9 checks prerequisites in native slot order and draws a value for
every eligible advance. Its range is `4 * (base_weight + personality * adjustment)`; strictly greater
values replace the winner. The weights
at DS:0x0B0A and personality at DS:0x1516 in each civilization record feed the
valuation routine 0xD045..0xD076. All weights and scoring parameters are JSON.

Root 0xCA63..0xCADA sets knowledge but skips discovery-count increments and normal
discovery side effects on turn zero. FirstDawn records these initial grants
separately, so they unlock prerequisites without raising the first research cost
or shifting the offer cycle. Later discoveries increment the count normally.
Schema-3 saves retain this distinction; matching older saves load without adding
units or knowledge. Modded fixed starting lists/bonus counts retain their separate
policy; geographic compensation is enabled only for native generated starts.

Five isolated executions of the native scoring/grant routines match scores,
settler counts, advance sequences and final RNG states for every participant.
Public fixtures contain numerical outcomes only. They include deficits exactly
three and above three, different personalities, prerequisite chains and later
human slots. Synthetic tests cover score boundaries, wrapping, river precedence,
invalid JSON, unit-limit atomicity, discovery counts and save replay/migration.
Full DOS startup call order, starting economy defaults and narrative remain open.

## Terrain connections and exploration

The map and city views select connected terrain variants from the actual eight
neighbors, including neighbors still hidden by fog. Exploration controls whether
a tile is drawn, not its coast, river, hill, mountain, forest or desert mask.
Progressively revealing adjacent cells therefore leaves an existing tile's atlas
regions unchanged. Independent regression fixtures cover all six types and the
horizontal seam; undiscovered cells remain hidden.

## First-city commands

The original manual describes eight-direction movement, founding with B, naming
the new city and consuming the settler. A new city starts at population one.
Space skips a unit, W selects another and C centers the selected unit.

Terrain movement costs are configured in JSON and represented in thirds of a
movement point. Land settlers cannot enter ocean without transport. The prototype's
permission for an expensive first step is a configurable hypothesis awaiting a
controlled DOS comparison. Sight radii and exact fog edge behaviour also need
that comparison. The default generator now restores the verified terrain stages above; native
world finalization and starting branches are documented above. Special placement is covered by full native map masks. Calendar steps now
follow the inspected executable and the map panel displays BC/AD dates.

## Native graphics

Local resource inspection and reference screenshots confirm that map cells are
composed from ground plus terrain overlays, rather than single opaque terrain
sprites. Connected relief/rivers use neighbor variants. Ocean edges include
quadrants, diagonal corners and river mouths. The scene uses its original palette.

Settlers use the SP257 wagon region, not the citizen figures. Cities combine a
background, icon and population digit. A thin frame marks sleeping/fortified units
in the city; an unoccupied city has no garrison frame. Walls add a separate thicker
layer. Sleeping/fortified states and walls persist in FirstDawn saves. S/F orders
and waking units are implemented; researched walls can now be constructed.

Public reconstruction sources help cross-check atlas coordinates and font layout.
These are references, not a substitute for comparisons against the exact DOS build.
FirstDawn implements its own decoders and composition using user-supplied resources.

## City development

The original manual describes two food per citizen, stored surplus, starvation,
worked tiles around a city, shield production, unit support and settlers consuming
population when built. Under despotism, yields of three or more are reduced by
one; supported units above the city's population consume shields. These rules are
represented in the current JSON economy, with settlers and militia as the first
production choices. The food box formula `10 * (population + 1)` is cross-checked
against CivOne's reconstruction, pending a controlled DOS turn comparison.

The current simulation reserves city centers and manual assignments, then assigns
automatic workers in city order
to the highest weighted food/shield/trade output. The scoring weights are configurable. The stock center uses its worked tile output. Grassland and river shields and all ten special sprites now have original comparisons. [Terrain resources](TERRAIN_RESOURCES.md)
Building bonuses, happiness and trade allocation are implemented below. Government
effects exist in state/rules, but revolution and government selection are pending. The city panel is a development interface, not the original layout.

Granaries retain half the old food box after growth; otherwise it empties.
Shield overflow is discarded after production completion.
Starvation currently preserves a size-one city. Settler production also waits for
sufficient population rather than abandoning a size-one city. Insufficient unit
support clamps shield output at zero; automatic disbanding is not implemented.
Configured growth/unit caps retain a completed box until the restriction is lifted.
These edge cases need original reference sequences before parity can be claimed.

## Population and specialists

The manual describes clicking a worked city square to create an entertainer and
an unused square to employ a citizen. The center always works; unexplored squares
are unavailable. Specialists consume food. Clicking their figures changes roles;
taxmen and scientists require city size 5. These inputs and prerequisites are
implemented with native SP257 figures and JSON specialist rules.

CivOne cross-checks two points per specialist, the entertainer/taxman/scientist
cycle and city inhabitants `10000*n*(n+1)/2`. Civilization population sums city
inhabitants, with points and roles tracked separately. These numeric policies
still need comparison against the identified DOS version.

Specialists contribute before tax/luxury/science building bonuses. Luxury points
now influence calculated happy/unhappy counts and disorder. The population graphics
now include mood-specific figures and the staged HAPPY page. Full happiness-rule
comparisons remain open; see CITY_SCREEN.md. The separate automatic-worker button, roster pagination,
scrollable modded radius and population summary are development UI conveniences.
Population loss consumes spare citizens before workers; new manual-city growth
adds one available worker. These allocation policies need DOS reference sequences.

## Settler engineering

The manual describes R/I/M engineering, terrain conversions, automatic city roads
and irrigation on eligible city centers. Roads use one third of a movement point
between paved cells. Irrigation/mining bonuses apply before the despotism penalty.
The local executable's improvement table supplies numeric effects and durations;
see [the data notes](ORIGINAL_DATA.md) for its fingerprint and table offset.

Work occupies the issuing turn, continues after city processing, and consumes the
completion turn. Activating a worker cancels its progress without returning spent
movement. Inspected handlers increment each worker's own counter once; they do not
pool progress or apply an Explosives multiplier. In 0.11.1 the incorrect default
speed bonus is removed. Completed/converting cells cancel obsolete projects rather
than applying duplicate bonuses. Cancellation before a worker acts preserves its
movement; cancellation after it acted does not refund it. The complete city/unit
turn-phase sequence still needs controlled DOS comparison.

The local executable's R handler rechecks road bit 0x08 at root 0x5438 and requires
RailRoad (technology 0x31) when it is set. At 0x54F4..0x5526 it selects a two- or
four-times-movement duration, then increments the existing worker counter without
resetting it. Version 0.11.2 follows this continuation when another worker completes
the road. A worker whose slot already ran waits until its next slot, retaining its
counter through save/load. The road finisher clears its own order normally.

The I/M handlers also read the current terrain each time: root 0x562A..5647 and
0x5853..5870 select its current work result; 0x5716 and 0x58EB increment the
existing counter. Version 0.11.3 retains pending I/M work across terrain changes
when the new terrain supports that order. Clearing forest can therefore be followed
by irrigation from another worker with its own accrued progress. Unsupported work
still cancels. The water rejection at 0x5691..56D9 precedes the movement write at
0x56FF; cancellation after water loss now preserves unspent movement.

Inactive native counter retention after early rejection, low-duration mining
conversion counter quirks and the full automatic-order sequence still need comparison.
The save model currently discards progress when an order is canceled.

Cardinal water sources and city interruption follow CivOne's reconstruction,
pending DOS verification. Clearing terrain bypasses water requirements. The current
city-center policy prevents settler projects inside cities. Terrain conversion updates the resource at the same coordinate.

The local executable's F/R routines confirm the 0.10.0 engineering additions:
river roads require Bridge Building, railroads require RailRoad and an existing
road, and settler fortresses require Construction. Railroads and fortresses cannot
be built inside cities or on ocean. Road work requires twice terrain movement,
railroads four times movement, and fortresses four plus movement. JSON terrain road
tables and engineering parameters express these values. Modded technology speed
multipliers remain supported but are absent from the default advances. Original
automatic R can continue toward railroad when another worker finishes the road;
FirstDawn's explicit road projects currently stop there. That continuation and its
preserved progress still need implementation.

F selects fortress construction for settlers; R upgrades a road to railroad. Manual
movement between paved cells is free when entering railroad, including entry from
an ordinary road. Returning to an ordinary road costs one third of a move. A unit
must still have movement remaining to receive an order; goto is not implemented.
Original rendering uses eight railroad layers and a separate fortress overlay.
A paved connection uses rail artwork when both ends contain a railroad or city;
isolated rails use a black dot. These source regions and palette indices are JSON.

The manual distinguishes P cleanup from Shift+P pillage. Cleanup takes four turns;
additional settlers do not accelerate it. Pollution halves yields, rounding up.
P cleanup, saved pollution/progress and R/I/M/P work letters are implemented.
Timing follows the existing work scheduler and still needs DOS turn comparisons.
Pollution markers currently use temporary JSON palette rectangles. Industrial/nuclear generation is implemented; global warming remains absent.

In 0.11.0, Shift+P pillage follows the local executable's uppercase P handler:
city tiles and unit IDs 14 (Fighter), 26 (Diplomat) and 27 (Caravan) are excluded.
It removes irrigation/mining first, then railroad, then road and spends all remaining
movement. Fortress and pollution flags are untouched. FirstDawn keeps eligibility
and priority in JSON, rejects empty targets without spending movement, and cancels
railroad work whose prerequisite road was destroyed. Its existing scenario model
has no treaties: the original nearest-city diplomacy check, treaty-breaking prompt,
Senate veto and diplomatic consequences remain pending with diplomacy.

## Input and selection

The manual's End of Turn section (PDF page 21) describes automatic completion
after the last active unit when the End of Turn option is off. Enabling it requires
confirmation; a turn with no active units requires confirmation either way. The
manual documents Enter for that confirmation and Space as No Orders for the active
unit. FirstDawn follows this flow and additionally accepts Space at the idle prompt.
`game.json` controls the confirmation policy. Automatic completion waits for slides
and dialogs, and cannot repeatedly advance a turn with only sleeping/fortified units.
An empty army waits too, including after founding with the only settler in the tutorial.
Loading an idle save requires confirmation. A failed turn update is reported once
instead of retrying on every idle frame.

Waiting selected units blink; sleeping/fortified units do not. Minimap clicks move
the camera without changing selection. Interface regions consume their own clicks.
SDL logical rendering scales mouse events automatically, so the game must not
convert those coordinates a second time. Regression tests exercise normal, scaled
and letterboxed windows. Left-clicking a city opens production and garrison controls;
clicking a garrison icon activates that unit. The manual's Activating Units section
specifies a left-click on the map tile to open a unit list, followed by a click on
the chosen icon. This is not a double-click gesture. In the city display, a single
click on the garrison icon activates it. Sentry icons are faded and fortified icons
have a heavy black border. FirstDawn uses this selection flow, with scrolling for
large stacks. Activation preserves remaining movement; it does not grant new points.

Movement slides interpolate the sprite after a successful command, including at
the horizontal world seam. The configured default duration is a presentation
policy pending timing comparison with DOS; the original game state is still discrete.
Other orders wait until the slide completes; saving does not persist an animation.
Foreign proximity can activate sentries. Fortification contributes to land defense
and the choice of defender. [Sentry rules and comparisons](COASTAL_SIGHT.md#the-watch-off-ostia)

## Validation status

Synthetic tests cover commands, caps, saved state, growth, starvation, production,
support, disjoint worked tiles, font boundaries, layers and scaled SDL input.
`tests/scenarios/first_city.json` is an independent prototype scenario,
not a captured DOS golden result. Native catalogues and local frame captures aid
visual review. Full game parity and combat are not established; economic policies
still require comparison against the identified DOS executable.

## References

- [Original MicroProse manual PDF](https://www.retrogames.cz/manualy/DOS/Civilization_-_Manual_-_PC.pdf)
- [Manual transcription](https://www.civfanatics.com/content/civ1/manual/civ1_man.htm)
- [CivFanatics text transcription](https://civfanatics.com/content/civ1/txt/civ1_man.txt)
  is an edited transcription; prefer the original PDF when wording differs.
- [Civ1 lists](https://civilization.fandom.com/wiki/Category:Lists_(Civ1))
- [Civ1 game concepts](https://civilization.fandom.com/wiki/Category:Game_concepts_(Civ1))
- [Civ1 controls](https://civilization.fandom.com/wiki/Control_bindings_(Civ1))
- [Civ1 city](https://civilization.fandom.com/wiki/City_(Civ1)),
  [food](https://civilization.fandom.com/wiki/Food_(Civ1)) and
  [production](https://civilization.fandom.com/wiki/Production_(Civ1))
- [CivOne city simulation](https://github.com/Solen1985/CivOne/blob/master/src/City.cs)
- [CivOne settler reconstruction](https://github.com/Solen1985/CivOne/blob/master/src/Units/Settlers.cs)
- [Executable table research](https://forums.civfanatics.com/threads/modding-civilization-i-data-tables.331078/)
- [SDL logical rendering and mouse events](https://wiki.libsdl.org/SDL2/SDL_RenderSetLogicalSize)
- [CivOne map tile composition](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/Sprites/MapTile.cs)
- [CivOne unit graphics](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/Sprites/Unit.cs)
- [CivOne city icons](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/Icons.cs)
- [CivOne font layout](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/FontSet.cs)

## Executable-backed research and economy (0.7.0)

The local executable fingerprint and table reader are documented in ORIGINAL_DATA.md.
Its numeric tables take precedence over manuals and reconstructions for this build.
All ordinary prerequisites, unit statistics/costs and building costs/maintenance are
checked directly. Future Tech is the repeatable fallback after all ordinary advances.
The native unused technology rows are excluded. Civilization leaders and sixteen
city names per civilization also come from these tables.

Research uses the discovered count, difficulty, early minimum factor, AD multiplier
and periodic catch-up factor traced in the executable. Overflow is discarded after
discovery. Knowledge unlocks products, obsolete units leave the production list,
and Gunpowder/Combustion remove existing barracks. Geographic starting grants and the research offer cycle are restored above; full
native research-screen and initialization-sequence comparisons remain open.

Trade loses distance/government/courthouse corruption, then rounds luxury and tax
allocations before assigning the remainder to science. Specialists are added before
bonuses. Marketplace/Bank compound; Library/University each add half the same base.
Newton adds one third per Library/University until Nuclear Fission; Copernicus
doubles city science without expiry. SETI adds half city science during research
collection. Great Library expires at University in this executable.

Manufacturing replaces the Factory's percentage rather than stacking another 100%.
Power bonuses require industry; pollution uses gross shields, a divisor and the
Industrialization/Automobile/Mass Production/Plastics population contribution.
Mass Transit removes the population contribution. Nuclear meltdowns remove the
plant, halve affected cities with upward rounding and can pollute surrounding land.
The saved random stream uses the executable's Microsoft runtime recurrence.

Ordinary buildings charge maintenance, including their completion turn. Palace's
raw table value is five, but the executable excludes it from maintenance. Barracks
maintenance increases at Gunpowder and Combustion. Treasury shortfall resets gold
and sells the building for its shield cost. Unique wonders and their expiry are
tracked globally; Darwin provides two advances selected through the research dialog.

Original per-city processing order, worker allocation, trade
routes, support-deficit disbanding and complete happiness edge cases still require
controlled DOS comparisons. Six government effect sets are available in JSON/state;
changing governments, diplomatic wonder behavior and victory rules are pending.
Catalog completeness must not be presented as complete game parity.

## Ordinary combat (0.8.0)

The inspected build selects the first defender with the highest score in circular
stack order, starting with the lowest occupied roster slot. Selection
uses unit defense, terrain, fortification and veteran status, excluding walls and
fortresses. Ocean stacks score only sea units; the first unit remains the fallback
when there are no scored candidates, so a lone aircraft can still defend at sea.
Battle defense then applies
fortress or fortification to land units; sea/air units use their base defense.
Walls replace those modifiers for non-air defenders, including ships in cities.
The original attack-value-12 wall exception is represented by the unit's JSON
`ignores_walls` flag. Veteran bonuses follow these calculations.

Attack strength is reduced for less than one full move remaining, then adjusted
for difficulty. Two independent scaled random draws resolve the battle: defense
first, attack second; the attacker must exceed the defender. Zero strength still
consumes a draw. A third draw can promote the winner, even if already veteran.
The saved Microsoft runtime stream makes save/reload outcomes reproducible.

The surviving attacker stays on its tile and spends one move; a bomber spends all
remaining movement. A lost transport at sea removes the land passengers in its
stack; a carrier also loses stacked aircraft. Docked land cargo can defend and
survives a ship's loss. Victory removes
the defending stack outside cities/fortresses, otherwise only the chosen defender.
Land units cannot attack from ocean, submarines cannot attack land, and only a
fighter can attack an aircraft outside a city. Diplomat/nuclear actions are separate
and remain unavailable. Zero-attack human units are not silently given attack power.

A victorious attack from land reduces an unwalled city's population, except a
Chieftain human defender's city. Reaching zero destroys the city, its home units,
non-land units on its tile and tile improvements. Destroyed wonders remain recorded
in world history. Barbarian modifiers, diplomacy and AI are pending.
Independent fixtures test these rules; controlled DOS visual/turn comparisons are
still needed for full parity.

## City occupation (0.9.0)

An ordinary land unit enters an empty foreign city using normal movement; winning
combat alone does not move it. Settlers can occupy, including an empty-city landing
from a transport. Sea/air units cannot occupy; diplomat, caravan and nuclear actions
remain separate pending systems. The present movement approximation still lacks
native random partial-movement attempts and zone-of-control/diplomacy checks.

Occupation loses one population point even with walls, independently of preceding
combat damage. Shields reset; food and the human production choice survive this
boundary. Zero population destroys the city. Wonders survive ownership changes or
remain recorded as destroyed. Remote units homed to the lost city disappear;
transport/carrier cargo follows the same loss rules as combat.

The executable applies ordinary-building mask 0xFBB6, then 0xAAAA shifted by one
Random(2) result, and clears the second building word. This is one correlated draw,
consumed even for an empty roster or a razed city. JSON survival groups represent
these outcomes without embedding resource offsets in the game implementation.

For former-owner treasury G, captured pre-loss size S and that owner's total
population points P, plunder is floor(G*S/(P+1)) when G < floor(32000/S), otherwise
floor(G/(P+1))*S. The different truncation in the overflow-avoidance branch is
preserved; counters use checked 64-bit storage. The native total is cached; this
slice recomputes P from its current cities. Missing foreign treasury state means
zero gold. A failed counter/limit check rolls back the entire occupation.

If the former owner knows any unknown ordinary advance, the player must select
exactly one, regardless of prerequisites. Future Tech is excluded. Gold and the
advance remain available after razing. The choice uses the research dialog, blocks
other orders until resolved, and survives save/load. Researching an advance still
requires its prerequisites; already acquired knowledge need not be a closed tree.

Verification traced the owner's unpacked CIV.EXE occupation at 0x14394, building
mask at 0x145A0, gold helper at 0x14A0F and technology choice at 0x14A7A. Synthetic
fixtures exercise these effects without original assets. Controlled DOS replays
are still needed. Capital civil wars, replacement palaces, spaceship resets,
barbarians, civilization elimination and diplomacy/contact effects are not restored.
The captured production choice is preserved and saved; the next ordinary production
update uses current availability rules. Native later completion legality remains
unaudited. The compact city/research panels are development UI.

When a movement wonder is lost or expires, remaining moves are capped to the new
allowance so the state remains reloadable. Acquiring its bonus does not refill
movement mid-turn; exact native mid-turn bonus accounting still needs comparison.

## Rival opening settlements (0.17.0)

The owned executable's root-image range `0x1716B..0x172B3` selects a local
settlement action. A zero current quality bypasses this branch. It scans the
neighbors in N, NE, E, SE, S, SW, W, NW order, retaining the first strictly greater
quality. A settler can settle or move to that neighbor when the best quality is
at least 8, quality plus nearest-city distance is at least 15, and the current
cell is outside a foreign zone of control. A local maximum returns the build
order. The native turn-zero EARTH override is outside this implementation.

City founding overlay 20 `0x0386..0x0457` replaces the center and city-radius
qualities with the native owner slot and caps eligible cells in the surrounding
ring at 8. The 45 ordered offsets come from DS `0x1882`/`0x18E4`. JSON
`rival_opening` exposes thresholds, direction order, exclusion and ring offsets.
The underlying site-quality evaluation is shared with the verified world-start
stage. All of this is Civilization logic and stays in FirstDawn.

Generated rivals without a city now run this opening branch at the existing
end-turn boundary in native slot order. Only active, untransported founders
participate. Strict quality improvements bound movement even on zero-cost roads.
The implementation uses the existing game movement policy, blocks occupied
foreign cells, respects city/population/name/entity limits and consumes a settler
only on successful founding. Founding shares validation with the human command;
first cities receive their owner's palace without changing the human capital.
Hidden actions do not reveal terrain or leave foreign names in player notices.
Bonus settlers remain when the first city consumes another settler.

Private Unicorn comparisons execute the owned branch with external map/zone
services adapted. Synthetic boundary/tie cases and local paths over five native
quality maps agree. Public CI fixtures contain only inputs and numeric outcomes.
Saved units/cities already preserve opening progress; older matching rules gain
this optional policy without recreating the world or participants.

This is a bounded opening slice. Once a rival owns a city its remaining units
wait. Rival cities now collect food/shields, grow and complete ordinary military
queues, but do not yet research or choose governments. The complete
native production selector, strategic target fallback, rebuilding after losses,
per-owner movement/economy phases, cached influence changes, diplomacy, EARTH
and action animations require further extraction and integration. These isolated
branch checks do not establish complete original AI or turn-order parity.

## Production purchases (0.24.0)

The owned unpacked root branch at `0x11B36..0x11C1E` computes the missing shields
and price; `0x11CFD..0x11D57` gates the confirmation, and `0x11D79..0x11DB7` rechecks
funds, fills the shield stock and subtracts gold. City records use DS `0x706C`
with a 28-byte stride, production byte `0x7075`, stock word `0x707A`, and owner
treasury `0xC0F6 + 2*owner`. These are executable offsets, not save-file offsets.

For R missing shields the ordinary unit price is `2*R + floor(R*R/20)`; ordinary
buildings cost `2*R`, while wonders and spacecraft cost `4*R`. A zero shield stock
doubles the result. Unit purchases are blocked by civil disorder; building
purchases are not. Insufficient money hides the affirmative choice. Cancellation
does not change money or stock. The branch has no once-per-turn purchase gate;
fully funded production can be bought again for zero and excess stock is reset
to the product cost. Availability still uses FirstDawn's existing production gate.

The owned branch caps R at 999 and uses 16-bit arithmetic. FirstDawn deliberately
uses checked uint64 counters without that cap or the native 30000-gold ceiling.
`production_purchase` in rules.json controls activation, the disorder gate and
all six pricing coefficients. Omitted blocks keep purchases disabled; matching
older stock saves adopt the block. Overflow rejects payment without changing the
city, treasury or random stream. Large balances remain exact in JSON saves.

Buying only fills shields. The ordinary production phase completes the order;
population and configured unit limits may defer completion. Native shield
accumulation at `0xE55E..0xE594` sets new production to zero during disorder but
still reaches the unit (`0xE5BD`) and building (`0xEBD2`) stock comparisons.
FirstDawn now permits already funded human orders to complete during disorder.

`tests/fixtures/purchase.json` contains 657 synthetic numeric input/output cases
from the isolated owned branches: all 28 unit and 45 building/special table rows,
empty/partial/full/excess stock, insufficient/exact funds, cancellation and disorder.
No executable bytes or original artwork are included. Game tests cover ordinary
units, buildings and wonder quotes, independent treasuries, save/reload, purchase
restrictions and capped completion. Complete special-product side effects, native
city-loop timing, production switching/overflow and original dialog presentation
still require broader comparisons. The new confirmation uses development styling.

## Initial finances and rival budgets (0.25.0)

Owned overlay 05 `0x07DC..0x0809` clears a civilization's money and initializes
temporary rates. `0x0C89..0x0CB5` gives rivals 10% luxury, science of
`(3 + science_bias)*10%`, and the remaining tax. The bias is the signed word
at DS `0x1516 + 58*leader`; it is mapped by native leader names to JSON civilization
IDs. The human override at `0x05DB..0x05F9` selects 50% tax / 50% science and grants
50 gold only at difficulty zero. Other difficulties retain zero. Overlay 05
`0x0223` initializes the policy flags to `0x0F`, enabling bit 4's budget branch.

The owner city loop at root `0xAD58` collects two signals: any city in disorder,
and any city above size 5 whose final happy-minus-unhappy count is exactly zero.
Root `0xAE04..0xAEDA` skips the human and applies these rival decisions:

- Increase luxury by one tenth for disorder while below four tenths.
- Every fourth turn, with neither signal, reduce luxury by one tenth if above two.
- Clamp luxury to zero through four tenths. Science is the civilization bias plus
  `floor((10-luxury)/2)`; add one if treasury is strictly greater than `turn+100`.
- Owning Robotics (native technology 63) sets science to zero. Tax is the remainder.

The call at root `0x24FF` processes city finances before adjusting rates. FirstDawn
collects current city happiness and the post-finance treasury, changes rates for
the following city phase, and leaves the human's choice unchanged. Living rivals
without cities still adjust rates; historical owner records without units/cities
do not. Scenario owners without a civilization identity use neutral bias zero.
The detailed happiness and worker rules still have open comparisons.

### Civilization and city turn order

The DOS loop at root `0x24B9..0x2612` reads the active mask as it visits each
physical civilization slot. For an ordinary round the call at `0x24FF` scans
occupied city records in ascending slot order and tests their current owner.
The city service runs at `0xADA3`. The budget branch follows the scan.
The caller then invokes mission assignment at `0x2528`, resets that owner's task
table at `0x2533` and dispatches units at `0x25A1`. The separate DOS saved-game
entry can skip earlier slots and the admitted human's city pass.

Four local traces execute both loops. They cover a human in the first and
middle slots, a city transferred between passes, and the DOS saved-game entry.
The city update, movement, planning and display calls receive synthetic inputs.
The recorded events establish dispatch order. [Reference events](../tests/fixtures/owner_turns.json)

FirstDawn uses the human civilization's configured slot in each End Turn round.
Each owner processes the current cities in saved planning-slot order, updates
rates, assigns units and consumes carried garrison requests. A later owner sees
earlier captures. A completed unit is eligible for its owner's movement. Saving
during a sighting records which owner and unit to resume. Older FirstDawn saves
with a global movement queue finish that queue using their already-settled cities.
[Playable two-meeting scenario](../tests/scenarios/owner_turns.json)

### Rival settler engineering

After the founding decision, root `0x17FB2..0x184D5` tests local work before
the peaceful settler movement fallback. The nearest city is measured in the
original distance metric. Equal distances retain the first physical city
slot. On an eligible tile one or two squares from its own city, a settler
checks work on its square first. Plains and hills qualify early. Knowing
Monarchy adds grassland and river. Strategic posture 5 also admits other
current terrain. Ordinary hills require a city of size three or larger. A
special deposit on the hills qualifies at smaller sizes.

The project helper at `0x7F38` excludes cities and tiles already irrigated or
mined. It tests mining before irrigation. Water at `0x7FA0` comes from the
river tile itself or a cardinal neighbor with water or irrigation. A city
on the neighboring tile cannot pass water. The current-tile checks continue
with roads on improved farmland and rail upgrades. Rail Road requires at
least one shield on a road or two shields before building the road. The R
handler checks Bridge Building on a river crossing, including an existing
road. Pollution cleanup precedes the search for another tile and can clear a polluted city center.

Within one square of the city, the settler rotates the starting direction by
turn, excludes occupied neighbors and picks the first suitable project in the
city radius. Road fallbacks connect opposite roads or extend a straight road
on one-movement terrain. The DOS work counter advances on the issuing turn.
The same unit slot handles the next increment, including after a saved meeting.

The 25 synthetic cases record 64 decisions from the local DOS planner and
order handlers. They include tile flags, remaining movement and work-counter
increments. For a neighboring project the comparison uses the selected adjacent
destination as one supplied step. The source comparison covers local work
with ordinary map queries and fixed strategic inputs. The local protection
request now has separate comparison cases. Remote land and sea missions remain open.
[Settler protection](RIVAL_MISSIONS.md#settler-protection-and-city-reserves)
[Planner cases](../tests/fixtures/rival_engineering.json)

The DOS shield calculation at `0x13960..0x13B3A` uses the seeded resource
lattice and clears grassland and river shields when coordinate mask bit 1 is
set. The base shields on specials are three for plains, two for hills and
four for swamps. Forty comparisons cover all twelve terrain types, both
grassland/river mask outcomes and mined rail tiles with and without pollution
under despotism. The full worked-yield and artwork comparisons now cover all twelve terrain records. [Shield cases](../tests/fixtures/tile_shields.json) · [Terrain resources](TERRAIN_RESOURCES.md)

### When the player gets control

Six local traces follow the dispatcher through two rounds. They execute the
human movement refresh, unit selection and Space handling. The keyboard hook
at `0x4692` supplies Space and records the selected unit slot. City production
and rival movement use controlled inputs. In the middle-slot trace, slot 3
acts after the human orders in round 10. The round increments at `0x26DF`,
slot 1 acts in round 11, then the human city completes a unit. Both units have
their full movement before the first keyboard request. The newly occupied
slot 0 receives orders before the older chariot in slot 2.
[DOS input traces](../tests/fixtures/human_rounds.json)

With confirmation enabled, Space skips the last active unit and the game then
asks for an end-turn input. The game also waits if it began with only a sentry.
A loaded human turn skips the city pass and retains the chariot's single
remaining movement point until the following round. FirstDawn saves at either
rival meeting retain the side of the year change, including when the new year
has reached a configured turn limit. Barbarian dispatch, other strategic
services and original campaign save import remain open.
[Playable Babylon scenario](../tests/scenarios/human_round.json)

### Unit slots within a rival turn

The ordinary DOS unit pass starts at root `0x402A`. It refreshes movement
before acting (`0x40A0..0x4144`), then visits occupied slots from 0 through
127. The initial sight call at `0x4210` precedes the order and movement tests.
The strategy call at `0x44B2` handles settlers and military in the same scan.
The loop at `0x7C15` can keep the current unit for another step. New units
take the first empty slot in their owner's table. The ordinary allocator at
`0x92C7` searches slots 0 through 126.

Seven traces execute both scans and the movement loop with one legal direction
and controlled sight and strategy inputs. With a settler in slot 1 and militia
in slot 9, the meeting occurs at RNG state 12345 before the militia moves.
Swapping slots puts its eastward step before the meeting, at RNG state
2644521496. Both runs end at the same position and RNG state. The comparisons
also cover two adjacent observers, sentry and fortified orders, and slot 127.
Four allocation cases check reuse of holes. [DOS observations](../tests/fixtures/unit_turns.json)

FirstDawn saves each unit's per-owner `roster_slot` independently of its
entity ID and supports 64-bit slots under the configured unit limit. A campaign
without slot data assigns the lowest available slots by increasing entity ID.
A meeting preserves the current slot, its remaining movement and the positions
of units that already acted. Earlier saves finish their original separate
settler and military queues. Engineering, naval and air dispatch and the wider
strategic and visibility services still require comparisons.
[Playable encounter](../tests/scenarios/unit_turns.json)

Optional `finance_policy` contains `initial`, `rival_rates` and `science_bias`.
Both policies default disabled when the block is omitted, and are enabled in stock
rules. Human defaults use `initial.human_rates`; legacy defaults remain under
`cities.economy.trade_rates`. All amounts, thresholds and civilization biases are
JSON values. Modified rate parameters clamp science to the remaining budget.
Unsigned wide treasury/turn comparisons avoid the DOS signed-word wrap and do not
overflow `turn+reserve`. Money caps are checked before replacing a new session.

Matching older saves adopt the policy block while preserving saved treasuries,
human rates and any stored foreign rates. No starting grant is applied on load.
Subsequent rival city phases may legitimately adjust their current rates.

`tests/fixtures/budget_policy.json` contains synthetic numeric results from 70
startup combinations and 1,514 isolated budget decisions. Adapters supply the
native clamp and technology-query services; executable bytes stay local. Tests
also cover real generated starts at every difficulty, independent owners, an
income crossing the treasury threshold, a civilization without cities, save/replay,
wide counts, rejected initial caps and whole-turn rollback. Fixed development
fixtures disable these policies explicitly to retain their controlled economy.
Rival research was added as the following separate phase in 0.26.0 below.


## Rival research (0.26.0)

The owned executable's root `0x131A4..0x13384` processes science per city.
It adds DS `7066` to the owner's stock at `6D6E + 2*owner`; anarchy contributes
zero, and active SETI adds half the city's science, rounded down. The comparison
is strict: stock divided by the era multiplier must exceed the discovered count
times `(14 - difficulty + catchup)`. Equivalently, the minimum stock is
`(count * (14 - difficulty + catchup) + 1) * (BC ? 1 : 2)`.
The human-only early floor and Chieftain catch-up yield do not apply to rivals.
Stock is cleared before the grant attempt, including excess and failed attempts.

Root `0xC2B9..0xC3DA` chooses an advance at that moment, without a committed target.
It traverses native slots, rejects known/ineligible advances, and uses valuation
`base + coefficient * personality` from `0xD045..0xD077`. Each candidate consumes
a native scaled random draw with range four times its valuation. Strictly greater
scores replace the winner, so ties retain the earlier slot. At nonzero turns on
Chieftain, if the human lacks the winner, a further `random(2)` must return zero.
Failure grants nothing; the caller has already discarded the research stock.
Native Future Tech (slot 71) has inaccessible prerequisite bytes `127,127`, so
rivals never select it. The human research menu has a separate repeatable path.

FirstDawn keeps the factors, weights, personality mapping, suppression settings
and exclusions in optional `rival_research`. Leader names map the owned table's
identities to civilization IDs. Unknown scenario identities use neutral bias zero.
The leader record starts at DS `0x14E2 + 58*identity`; identity zero is reserved,
Romans use one, and the alternate civilizations use nine through fifteen. This
corrects 0.25.0's off-by-one name-to-personality mapping in `finance_policy` too.
The corrected mapping agrees with the existing geographic starting-bonus table.
`legacy_science_bias` records the identified old mapping solely for save migration.
Matching old snapshots adopt the corrected table without changing stored rates
or treasuries; modified policies are not silently replaced.
The policy does not depend on initial-finance or geographic-bonus enable flags.
Removing the stock Future Tech exclusion enables repeated grants for modded rules.

The city phase calculates its allocation after production, attempts research,
then settles upkeep against the updated knowledge and buildings. A later city may
make another discovery. Starting grants remain excluded from the discovered count.
The AD transition doubles saved research for every owner. Exact unsigned counters
replace signed-word wrapping; configured research caps and overflow reject the
whole turn without changing science, money, knowledge or the random stream.

Discoveries now belong to their owner: product eligibility and technology effects
use that knowledge, Gunpowder/Combustion clear that owner's barracks, and wonder
obsolescence sees world knowledge. Root `0xCE0E..0xCEA2` clears native barracks;
`0xCF62..0xCFDD` transfers a shared advance to the active Great Library owner
without checking its research prerequisites. The corresponding game path handles
human and rival recipients. Only human discoveries create human discovery notices.

`tests/fixtures/rival_research.json` records 1200 executions of the science branch
and 700 executions of the selector. Synthetic inputs cover all difficulties and
civilization personalities, BC/AD, cost boundaries, anarchy, SETI, partial/all
knowledge and Chieftain suppression. The native selector's grant and government
services are intercepted; its eligibility, valuation, random calls and winner are
executed. These fixtures contain numeric states/catalog IDs, not executable bytes.
Game tests cover effect ownership, shared discovery, multiple city discoveries,
starting grants, wide counters, optional repeatable grants, saved continuation,
legacy migration, malformed state, caps and atomic rejection.

This is not the complete native research/discovery flow. The native post-grant
government decision (`15DA:38D4`), presentation, first-discovery rewards and full
per-owner phase interleaving still need verification/implementation. Human research
keeps its existing end-turn phase. No new original discovery screen is claimed.


## Manual building sales (0.27.0)

Owned root `0x125DF..0x12772` maps the building-list click to an owned building.
The list starts at slot zero (Palace), checks the city's building bits and rejects
another manual sale when status bit `0x80` is set. It offers ten times the native
cost word at DS `0xBD0 + 30*building`, equivalent to the JSON shield cost. A dialog
result of one credits that amount, clears the building bit and marks the city as
sold. City Walls also request a redraw. City processing clears the flag at
`0xD77D`. Disorder is not an eligibility check. Limits are per city, not per empire.
The branch traverses slots 0..23; legal city building flags use 0..20. Spacecraft
components are assembled into the civilization's ship, not owned city buildings;
wonders use separate storage and cannot be selected through this sale list.

`building_sale` exposes enabled, refund_percent, once_per_city_per_turn and
categories. Stock enables sales of ordinary buildings at 100 percent; absent policy
disables the command. The game revalidates ownership, presence, category, current
sale history, money caps and arithmetic at confirmation. Sale removes benefits
and upkeep immediately, clears capital identity for the sold palace, and removes
the wall visual/defense flag when its source is sold. Food, shields, production
queue and existing dependent buildings are preserved. Bankruptcy liquidation
remains a separate phase. Native signed-word treasury wrapping is not reproduced.

Saved cities retain sold_turn and an explicit has_sold_building flag, distinguishing
an unsold city from a sale at UINT64_MAX. Older saves infer the flag from the old
sentinel. Matching rule snapshots append the new policy without changing money.
Rejected commands leave game state unchanged. The development interface provides
a paged building list and a separate confirmation; Enter initially cancels and Y
or explicit selection confirms. This does not claim original city layout/artwork
or complete native dialog navigation parity.

`tests/fixtures/building_sale.json` contains 672 executions with 21 ordinary building
types, ownership-presence flags, prior sales, disorder, cancellation/acceptance and
two treasury values. Only shift/string/dialog/display services are adapted; native
eligibility, prices, credit, removal and sale flags execute. Public fixtures hold
synthetic inputs/results, never original bytes. Game tests cover independent cities,
owner isolation, walls/capital/science/upkeep, saved continuation, legacy history,
wide money, UINT64_MAX turns, configured caps/overflow and modded sale policies.
Seven asset-independent SDL replays exercise default cancellation, confirmation,
mouse/keyboard controls, modal input isolation, repeated-sale rejection and paging
at 320x200. Original resource renders are inspected locally and remain untracked.

## Production presentation (0.28.0)

Owned root `0x10DB1..0x10DDC` draws the current unit order with sprite index
`unit + (owner << 5) + 0x40`, through dispatcher `1DDE:0098`. The building branch
at `0x10DDF..0x10E28` copies and centers the product name. This describes the
current-order block only: the separate owned-building list also has thumbnails,
restored in 0.29.0 (see CITY_SCREEN.md).

The estimate helper at `0xC222..0xC262` clamps net shield output
`DS:705C - DS:E216` to 1..99, computes `(10 * cost_word - stock - 1) / rate + 1`
and clamps the display to 1..999. FirstDawn uses exact wide ceiling division of
remaining cost by at least one shield per turn, with a minimum estimate of one.
The 99-output and 999-turn display caps are deliberately absent. Estimates use
current output, not a prediction of later growth, disorder or output changes;
an economy that cannot be represented displays `?` instead of a numeric estimate.

The user's DOS screenshots show a gray chooser, cyan selection, turn estimates,
unit A/D/M and a green help footer. The local SP299.PIC atlas contains the gray
32x16 pattern at (288,120), now bound by optional `visuals.json.dialog_pattern`.
It uses the existing SP257.PAL mapping and tiles at native size. No original
resource bytes or extracted images are distributed with this binding.

H/F1 or the help footer opens localized facts from the JSON catalogs: costs,
prerequisites, obsolescence, unit statistics and applicable building constraints.
Building upkeep is shown before government exemptions. This is a development
information view, not the original illustrated Civilopedia or complete effect
descriptions. Closing it preserves the draft choice; keyboard browsing does not
commit until Enter, while a row click selects immediately. Full original dialog
dimensions/navigation, city management layout and the separate View panorama
remain open.

`tests/production_ui.cpp` checks all catalog entries, wide estimate boundaries,
unknown estimates and nine asset-independent SDL input replays. These exercise
commit/cancel, help input isolation, draft retention, scrolling and page/footer
boundaries at 320x200. Local native captures also inspect the gray texture and
civilization-colored unit previews; they are not a complete screen parity claim.

## Completed production attention (0.29.1)

In the owned unpacked executable, root `0x117E6..0x1182B` tests whether the
selected ordinary improvement is already present and sets local `BP-0xBE`.
`0x11876..0x118AB` also sets it when the selected wonder exists. The idle loop
at `0x11910..0x11987` increments this state and alternates palette replacements
9 -> 14 and 14 -> 9 in rectangle (231,106,32,8), with WaitTime(10). This is the
CHANGE button's blue/yellow flash, not an automatic Militia selection.

Human building completion retains the production byte at `DS:7075 + 28*city`;
the completion path clears shields at `0xEE36..0xEE44`. The already-built check
skips a second completion without spending newly accumulated shields. FirstDawn
derives attention from its selected product and building/wonder state, permits
that state in saves, and keeps unit repetition separate. Presentation queues city
screens after the existing whole-turn update and pending research choices.
Native completion news/panorama, spacecraft/capped-unit attention and full native
owner-phase interleaving remain separate incomplete requirements.

The source executable hash remains the one recorded in `parity.json`; bytes and
disassembly stay in ignored local research. Isolated executions check 84 native
attention cases (21 improvements and 21 wonders, absent/present) and both palette
replacement phases. Asset-independent completion tests
cover existing orders, save continuation, a discovery refresh, accumulated stock,
invalid replacement rejection, two cities competing for a wonder and repeating
units. Four SDL replays cover manual/automatic turn completion, cancellation and
two-city decisions; the production UI suite now has thirteen replays.

## Continued rival settlement (0.32.0)

The opening-only restriction is replaced by a bounded peaceful land-founder path.
Owned root 0x189D7..0x19186 supplies roaming scores and 0x19186..0x191EB resolves
strict ties and heading state; 136 numeric cases compare the isolated branch.
Rival exploration is retained independently of the human map. Produced founders,
100-turn synthetic/generated worlds, saved continuation and free-rail termination
are covered. See [RIVAL_EXPANSION.md](RIVAL_EXPANSION.md) for input adapters,
configuration and the remaining full-dispatch/engineering/ZOC/phase comparisons.

## Rival city guards and land patrols (0.33.0)

Owned root 0x1735F..0x17544 supplies city guard retention, with 158 numeric
comparisons. Role-specific local roaming at 0x189D7..0x19186 has 256 comparisons,
including observed/unobserved scoring and integer divisions. Integration retains
fortified guards, moves surplus/offensive land troops, preserves headings and
exploration, and compares periodic continuation in a 100-turn generated world.
Native observer-mask state, strategic target/attack paths, action presentation
and complete phase ordering remain open. See [RIVAL_LAND.md](RIVAL_LAND.md).

## Tactical rival land attacks (0.34.0)

Owned estimate root 0x1A19E..0x1A439 has 192 numeric comparisons. Tactical
preference at 0x18C88..0x18E3F has 160 comparisons, including the attacker-cost
denominator, city/posture/force multipliers and integer threshold. The game
integrates favorable adjacent battles, minimum remaining movement, saved peace
pairs and visible action replay. Hidden events, city destruction, checked
arithmetic, save continuation and SDL input boundaries are tested. Native full
strategy/observer masks and combat effects/phase timing remain partial. See
[RIVAL_ATTACKS.md](RIVAL_ATTACKS.md).

## Ordinary rival occupation (0.39.0)

[RIVAL_OCCUPATION.md](RIVAL_OCCUPATION.md) extends the earlier human occupation
path to the actual captor's city, treasury and knowledge state. The owned advance
selector and empty-city priority have 96 and 20 independent native cases.
Adjacent occupation, action replay and saved contact continuation are integrated;
the original cached totals and further lifecycle comparisons remain open.

## Local and distant land navigation

Owned root `0x1F0B3..0x1F5B1` supplies a reverse FIFO cost field and next-step
selection. The independent model compares 104 native answers on synthetic maps,
including connected roads, terrain costs, water-city passages, wrap/polar edges,
long detours and stack/distance ties. Ordinary mission assignment and saved
routing were integrated in 0.40. Version 0.57 adds the shared field and
intermediate waypoints. Overlay 07 at `1142..13DE` tests links between land
sectors. Root `1EA7C..1F0B2` projects the endpoints and chooses the next
sector, using `1F5B2..1F630` for bounded land checks. The public comparisons
follow both paths around a synthetic lake. [Land navigation](LAND_NAVIGATION.md)

## Ordinary rival city missions (0.40.0)

[RIVAL_MISSIONS.md](RIVAL_MISSIONS.md) connects city priorities, quota assignment,
native local search and fallback scores to ordinary land assaults. 384 isolated
native cases cover priorities/insertion/assignment/fallback. The local query
mode2 at root0x9821/0x98FA counts stack units, and distance0x1DFE6 uses
max+min/2; both are corrected before gameplay integration. Saved destinations
and stable city slots are tested through meetings, capture, razing and founding.
Further native task sources and owner timing remain open.

## Late rival elimination (0.41.0)

Owned overlay05 `0x0E67..0x0FCE` removes a rival without cities, excluding human
and barbarian victims. Its initializer has the late replacement gate at
`0x0CB5..0x0D0D`: turn strictly greater than350-50*difficulty refuses another
start.120 gate and16 unit/exploration cleanup cases execute owned instructions.
[The bounded integration](RIVAL_ELIMINATION.md) persists late military losses and
defers human cleanup until a captured advance is chosen. Earlier replacement,
initializer draws, human loss and complete original ending/popup flows stay open.


## Discovery origins and replacement knowledge (0.42.0)

Owned root `0xCA63..0xCADD` skips first-owner marking on turn zero or a redundant
ordinary grant. `0xCEA2..0xCEBE` records the first post-turn-zero recipient while
retaining an existing origin. Overlay05 `0x094F..0x09BE` visits human-held advances,
excludes unknown/human-first origins and Future Tech, and grants on `Random(2)==0`.
The failed initializer resets its research base to zero.64 metadata cases and 64
complete borrowing loops compare synthetic state and final RNG;3121 model checks
cover the connected late path, saves/capture choices/GL/legacy and wide rollback.
Root `0x13B3B..0x13B93` still queries current knowledge in every owner slot for
wonder expiry; history alone must not obsolete a wonder. Remaining initialization,
site-search draws, early respawn and ending work stay open. See
[replacement knowledge](REPLACEMENT_KNOWLEDGE.md).

## Ordinary military replacement (0.43)

Overlay05 0A4A..0D0D toggles the paired identity, runs candidate search and then
checks identity reuse/age. C140 is the year, not a replacement counter: after
AD0, reject regions with any cities (per-owner region table6B16). Search uses
12-attempt/32 quality, 10-attempt/64 distance and
32-attempt/64-turn/16 eligible-site thresholds. Failed searches still consume
candidate2001; attempt2000 acceptance is refused. Late/used-variant refusal
also occurs after these draws. Success0D0D..0E30 creates the settler and resets
the discovery counter to1, retaining borrowed advances as initial knowledge.
The public41-case fixture executes this bounded search/gate; see
[RIVAL_REPLACEMENT.md](RIVAL_REPLACEMENT.md) for adapters and remaining scope.

## Starvation and human outcome (0.44)

Root15E13..15F98 counts live type0 settlers in7FE8, independently of activity;
other military units do not increment it. Human admission02558..02597 requires
both city6AE6 and settler7FE8 counts to be0 before overlay02:1523 and EB68=-1.
RootD865..D8C1 starvation removes a supported settler before reducing population;
zero population destroys the city and calls05:0E67(owner,0). E797 is the corresponding
settler-production caller, with a last-city guard atE715..E72E. Owner0 in the native
callback is unattributed/barbarian, not FirstDawn's normalized human owner0.
See [civilization lifecycle](CIVILIZATION_LIFECYCLE.md) for90/18 native fixtures,
service adapters, saved outcomes, current model phase boundaries and remaining scope.

## World conquest (0.47)

Overlay 05 removes the final active rival at `0CCE..0D08`. The root dispatcher
increments the round at `026DF`, then skips the continue-playing prompt at
`02BC9`. Overlay 14 replaces the normal score at `1215..1243`. Numeric fixture
columns, save migration and the playable final assault are documented in
[World conquest](CONQUEST.md).

## Retirement and the final year (0.48)

The Game menu at root `1CAE2..1CAF5` selects immediate retirement.
Root `02A1A..02AAD` compares the completed year to two difficulty-based dates.
Root `02B39..02C0C` handles the final notice, the scoring flag and the choice
to continue. The native menu, calendar and scoring-dispatch fixture is described
in [Retirement and continued play](RETIREMENT.md).

## Civilization score (0.49)

Overlay 14 temporarily gives the scored civilization four luxury tenths,
counts citizen and wonder points, applies the global and technology modifiers,
then clamps the total at zero. Overlay 03 computes the displayed difficulty
rating independently of its Hall of Fame insertion order. See the native
anchors and fixture scope in [Civilization score](CIVILIZATION_SCORE.md).

## Hall of Fame (0.50)

Root `02C4B..02C72` supplies the zero-score palace fallback and dispatches
the historical comparison before reading, inserting and writing the table.
Overlay 03 gives the sixth place to an otherwise nonqualifying campaign.
It shows only five rows, substituting sixth for fifth on that insertion.
The stock ordering and rank boundaries are compared with the DOS code.
[Hall of Fame](HALL_OF_FAME.md)

## Campaign replay (0.51)

The original records turn numbers in the root writer at `0AACF`. Overlay 09
converts those turns using its own calendar. Its map repaints a clipped area
around each changed city, selects the first nearest replay slot, then tests the
continent. Root `02C1D` skips the replay on voluntary retirement. The separate
PowerGraph call at `02C18` precedes that test. [Historical replay](HISTORICAL_REPLAY.md)

Root `031AA..03204` writes the slot's clamped strength byte on each census
into the current four-turn interval. Overlay 0C reads completed intervals.
The score renderer in overlay 14 walks each owned city's mood groups, the
catalog wonder slots and the applicable modifiers before drawing the total.
Five matched layouts include the dense population redraw. [Campaign reports](CAMPAIGN_REPORTS.md)
