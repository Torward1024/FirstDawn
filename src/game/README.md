# Game modules

`Game` holds pure C++ state and applies movement, exploration, turns, city founding,
production, settler projects, sleep, fortify and activation. JSON scenarios and save/restore work without SDL or original
resources. Entity IDs, turns, money, research and city population use exact unsigned 64-bit
storage. Caps are supplied by the separate JSON Limits adapter.

`MapArt` uploads decoded original indexed atlases, applies scene palettes/remaps,
and draws JSON-selected layers and original population digits. `Play` connects
SDL events to commands, selection, the viewport, city production, dialogs and local capture.
`MapView` defines logical mouse regions and world/minimap coordinate conversion.
Window resize events reconfigure the SCRP renderer without reloading atlases;
the canvas and UI/input layout adapt while preserving the JSON pixel scale.
`CityMapView` scrolls JSON city radii; `CitizenRoster` pages population figures
without per-citizen allocation. Worker positions and sparse specialist roles are
game state; their sprites and rules are JSON. `Game::population` aggregates cities
and does not need representable food/luxury output to count their people.
`UnitMotion` uses SCRP interpolation for transient sprite offsets; commands and
saves still use tile positions. Map unit lists and city icons activate waiting units.
`TurnFlow` schedules automatic completion after successful unit exhaustion, waits
for animation/dialogs, and reads the confirmation option from `game.json`. It stays
outside the pure command model, so simulations and saves have explicit turn boundaries.

Cities assign worked tiles, store food/shields, grow or starve and produce units.
Manual workers are reserved before automatic cities and cannot share tiles.
Growth/loss repairs allocations; specialist clicks change roles according to JSON
order and minimum size. Taxmen/scientists feed treasury and research counters;
entertainer luxury points await the happiness model. Saves retain labor and roles,
and matching older rules migrate to automatic allocation with no research.
Production and end-turn updates use exact counters; a failed turn is not published.
Settler work consumes the issuing turn and subsequent worker turns. Roads,
irrigation/mines, conversions and pending progress are saved. Pollution cleanup
uses the same scheduler. P cleanup restores rounded tile
yields; generation/global warming and original pollution artwork are pending.
Completed workers regain movement next turn. Tile yields apply improvement bonuses before government
penalties. Numerical parameters, water sources and city-center improvements are JSON.
The world generator and UI are development scaffolds. Buildings, railroads,
combat, technologies, trade allocation, happiness, diplomacy and AI remain future work. Sleep/fortify activity and
city wall state control independent city frames; wall construction is still absent.
The memorial screen is presentation only.

Commands return notice keys/arguments for SCRP Localization. Native UI font roles
and Unicode slot mappings are visuals.json data. City-name input/save validation
uses shared UTF-8 helpers; game state and identifiers do not depend on language.
