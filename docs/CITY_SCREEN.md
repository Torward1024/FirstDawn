# City management presentation

Version 0.29.0 introduced the original 320x200 city layout. From 0.29.2 the panel
bounds adapt to the current window, including when resized or maximized. Fonts,
icons and tiles retain the configured game scale (2x by default); larger panels
show more building rows and units. The worked-tile preview stays centered in its
panel and controls follow their panel edges. At 320x200 the original coordinates
are preserved. `--city` opens the first player city directly;
combine it with `--script` for a repeatable local comparison.

The screen uses the owned resource files through JSON bindings in `visuals.json`:
the SP299 blue pattern and improvement thumbnails, SP257 yield and population
figures, native small font, and original palette indices. Building coin markers use
a separate atlas remapping yellow to red. No extracted artwork is distributed.

The population row shows happy, content and unhappy workers and specialists.
Resource rows show food, shields, trade and luxury/tax/science allocations. The
worked-area preview includes terrain, improvements, the city and resource layers.
Unexplored cells retain the panel background. The food box changes its icon pitch
with population; Granary draws a divider beneath stored food. Production storage
compresses horizontally for expensive projects. Drawing remains bounded when
JSON settings permit counters larger than the original display could represent.

Owned wonders precede ordinary improvements in the staggered list. Clicking a
thumbnail or name opens the existing sale confirmation. The list and units can
be paged; the INFO page shows present units, home abbreviations and pollution
indicators. Change and Buy use the existing production and purchase dialogs.
Click a worker tile or specialist to change assignments; A restores automatic
workers. These actions do not advance the turn.

From 0.31.0, HAPPY renders successive citizen moods, using the city's actual
intermediate calculations. Base and military rows are always shown. Luxury
appears when its normalized happy count is nonzero; the building row appears
for Temple, Cathedral or Colosseum. The final wonder row appears only when the
happy-minus-unhappy balance changes. Earlier stages can include wonder bonuses,
such as Michelangelo's Cathedral bonus. Buildings, garrison units, luxury and
military-unhappiness icons explain the stages; the last row is labelled WONDERS.
At 320x200, rows start at (100,116), advance by 16 pixels and use native citizen
spacing. Larger windows preserve artwork sizes. The population arrows page
large rosters; draw work is bounded by the panel width.

Native mood normalization clamps counts to population and cancels pairs until
they fit the non-specialists. The implementation solves that loop arithmetically
without the original population cap or a per-citizen loop. Rival cities use
`policies.rival_initial_content` (3); the human baseline remains
`initial_content - difficulty`. The new policy migrates compatible older saves.

From 0.31.1, Temple and Cathedral content effects use the current city's owner's
knowledge. Cathedral requires Religion for both its base effect and the bonus
from Michelangelo's Chapel. Without Religion its HAPPY cause icon is omitted;
the building row remains. Temple gives one content with Ceremonial Burial or
two with Mysticism. Oracle adds one more, or two with Mysticism, including one
when neither prerequisite is known. Colosseum's effect does not require its
construction knowledge. Discovering a technology updates these effects immediately.

The optional building flag `content_requires_knowledge` gates base content using
the building's JSON `requires` list. It defaults to false for custom data; the
native Temple and Cathedral enable it. This flag affects content, while the
building remains owned and its other effects and upkeep continue normally.
Compatible native saves predating the flag migrate to these defaults; explicit
custom values and definitions omitting the flag retain their configured behaviour.

From 0.30.0, Rename or R opens the current city's name with the default selected.
Typing replaces it; Backspace removes one UTF-8 character, Enter commits and
Escape cancels. Empty names are rejected and trailing ASCII spaces are trimmed.
The dialog blocks city/map orders. Renaming changes only the owned city's name,
which already persists in saves; it consumes no turn, movement or resources.
The JSON `city_name_bytes` limit still applies, with no default length cap. Long
names scroll within the input field rather than changing the stored name.

From 0.29.1, completing an improvement or wonder retains that project and opens
its city after any pending research selection. CHANGE alternates between original
palette indices 9 and 14. Click Change or press C to select the next project;
cancelling the chooser or exiting the city leaves the order unchanged. Several
cities needing a decision are presented in sequence. Pending cities are presented
again after loading or advancing another turn. Shields accumulate without creating
the completed building twice, and selecting the next project preserves them.
Unit production continues repeating. A wonder completed elsewhere also leaves the
losing city's order and shields available for an explicit change.

The flash period is configurable as `animation.production_blink_half_period_ms`
in `game.json` (550 ms); its highlight is `city_screen.colors.attention` in
`visuals.json`. No additional save field is needed: attention is derived from the
current order and existing buildings/wonder history.

## Reference and validation

The reference is a native 320x200 DOSBox framebuffer from the owned DOS executable
identified in `parity.json`. Captures and analysis remain ignored local data.
Pixel comparisons cover unchanged blue INFO/building areas, the resource and
food headings, the four tabs, Exit and an unobstructed population background
(10,455 pixels). A separate fixture with the reference city's name, population
and 14 buildings also matches its entire building pane and title (11,935 pixels).
These checks concern the specified regions, not the entire screen. The classic
canvas was also compared with its centered copy in the larger window before
responsive panels were introduced in 0.29.2. Those pixel counts concern the
320x200 layout; larger windows intentionally allocate more space to panels.

Fifty-one asset-independent SDL input replays cover classic/large-window hit
coordinates, production changes, cancelled purchases, building sales and paging,
workers, specialists, tabs and garrison activation. Storage geometry and extreme
counter cases are checked without loading original resources.
Layout checks include wide/tall windows, panel bounds and fixed sprite/button
sizes. SDL resize tests verify clicks and wheel positions at the moved controls
without changing the configured game scale.
Rename replays cover mouse/keyboard opening, confirmation, cancellation, empty
input, Unicode Backspace, long names, blocked underlying controls and saved names
at all three tested sizes. Model checks cover foreign/missing cities, invalid
UTF-8/control characters, the JSON byte cap and unchanged non-name state.
Scenario commands also accept `rename_city` with `city` and `name` fields.

HAPPY's row order and conditions come from owned root offsets 0xFB89..0x10237;
its painter is 0D07:6D7A. Numeric normalization fixtures cover 80 executions of
owned 0D07:6CE6 and run in CI without the original assets. Model checks include
specialists, large counters, conditional rows, wonder bonuses and old saves.
Six SDL replays render the page with wonders/specialists across three sizes.
Three more render a Cathedral without its owner's Religion. Numeric fixtures
also compare 192 combinations of Temple/Cathedral/Colosseum, knowledge, Oracle
and Chapel against owned root 0xFC76..0xFE2E, including the native cause-icon mask.
Additional checks cover owner-specific and later discoveries, old-save migration,
optional/disabled JSON gates and malformed flag values.
Moscow and Tenochtitlan DOSBox captures remain ignored local references.
A synthetic city configured with Tenochtitlan's intermediate moods and visible
causes matches the entire lower HAPPY pane, (95,115)..(227,195): 10,773 pixels,
zero differences. This compares presentation for those states, not the full city
screen or a complete import of the DOS save. The reference includes a Cathedral
bonus from Michelangelo's Chapel in another city of the same civilization.

The owned executable's overlay 23 at 0x0010..0x0055 draws the rename dialog at
(80,80), 160x32, using palette indices 15/11/0 and the title at (88,82).
The title string is at unpacked root offset 0x2F4F0. Overlay 23 at
0x006D..0x007A opens the editor at (88,96); 0x0096 bypasses the name copy on
cancellation, and 0x009C..0x00BD commits it. Editor 0x040D handles Enter/Escape
and trims trailing spaces at 0x0693..0x06AB. These offsets refer to the owned
executable identified in `parity.json`. The original 12-byte storage cap is
intentionally replaced by the existing configurable JSON limit.
Production completion tests cover retention, duplicate prevention, saved
continuation, discovery refresh, competing cities and repeated unit production.
Four additional SDL replays exercise automatic city opening, cancellation and
sequential city decisions.

## Remaining original behaviour

Full city-screen parity is still open. HAPPY presentation now has the native
stages; complete happiness rules still need comparisons for native cached garrisons, away-unit
classification and all government/wonder interactions. MAP is a development overview, and
VIEW is not yet implemented. Full native name editing (cursor movement, Delete
and overwrite), founding-dialog presentation/default-name sequencing, advisor
popups, precise trade-route yield
presentation and further support/corruption/disorder rendering need restoration.
The original economic phase order is a separate incomplete requirement. Full
pixel comparison requires matching city, terrain, workers, units and economics
in both games; a comparison of different cities cannot establish that result.
