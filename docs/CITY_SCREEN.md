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

Twenty-seven asset-independent SDL input replays cover classic/large-window hit
coordinates, production changes, cancelled purchases, building sales and paging,
workers, specialists, tabs and garrison activation. Storage geometry and extreme
counter cases are checked without loading original resources.
Layout checks include wide/tall windows, panel bounds and fixed sprite/button
sizes. SDL resize tests verify clicks and wheel positions at the moved controls
without changing the configured game scale.
Production completion tests cover retention, duplicate prevention, saved
continuation, discovery refresh, competing cities and repeated unit production.
Four additional SDL replays exercise automatic city opening, cancellation and
sequential city decisions.

## Remaining original behaviour

Full city-screen parity is still open. HAPPY currently shows a summary rather
than the original staged happiness diagram; MAP is a development overview, and
VIEW is not yet implemented. Renaming, advisor popups, precise trade-route yield
presentation and further support/corruption/disorder rendering need restoration.
The original economic phase order is a separate incomplete requirement. Full
pixel comparison requires matching city, terrain, workers, units and economics
in both games; a comparison of different cities cannot establish that result.
