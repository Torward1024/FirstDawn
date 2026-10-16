# Architecture

## Engine and game

SCRP is the only source of reusable runtime implementations. `SCRP::Core` is
independent of SDL and game rules; SDL presentation is a separate target.
FirstDawn provides Civ resource codecs, typed JSON adapters, game state and UI.

| Component | Responsibility |
| --- | --- |
| `src/core/civ1` | PIC/PAL and font decoding; original resource lookup |
| `src/data/Rules` | World, terrain, unit and city parameters |
| `src/data/Limits` | Optional gameplay caps and exact unsigned values |
| `src/data/Visuals` | JSON atlas, palette and layered map bindings |
| `src/game/Game` | Commands, exploration, city economy/production, state and save validation |
| `src/game/MapView` | Logical input regions, camera and map/minimap coordinates |
| `src/game/MapArt` | Indexed textures, atlas regions and original city digits |
| `src/game/Play` | SDL events, viewport, selection and dialogs |

Game commands and JSON scenarios run without SDL or original artwork. Rendering
reads state; it does not advance turns. The current world generator is a development
placeholder. The calendar and city calculations use inspected CIV.EXE routines;
the catalogs are complete while diplomacy and victory systems are pending.
GameCombat applies ordinary attacks transactionally using the saved native random
stream. GameScenario validates JSON setup through the save loader and commits a
script only after its commands and expectations succeed. Both are game rules;
they use SCRP's existing JSON/save facilities without changing the shared engine.
City output assigns disjoint worked tiles deterministically. Ending a turn applies
food, population and production to a candidate state before publishing the result.
Gameplay limits block growth or production without losing a completed resource box.
Unit home cities, activity, city stores and production IDs persist in saves.

SDL logical rendering already scales mouse events. Play uses those coordinates
directly; MapView classifies interface, minimap and world regions before issuing
commands. Minimap navigation changes the camera independently of unit selection.
An idle event timeout redraws the waiting unit's configured blink animation.
UnitMotion uses SCRP vector interpolation for movement between adjacent tiles.
Rendering clips sprites to the map and finishes the slide before consuming queued
orders or following another unit. Animation state stays out of snapshots.

## Content layers

Original files and project assets are mounted separately; later mods have higher
priority. Game configuration merges objects recursively, while arrays and explicit
null replace earlier values. The gallery resolves its settings as a whole file.
Original files remain read-only. Save slots are handled by SCRP's atomic SaveStore.

## Indexed scene composition

Decode each atlas, then apply the scene's external palette and simultaneous index
remapping from JSON. Transparency is an index rather than an RGB color; a separate
black palette entry remains visible. Source rectangles are validated before upload.

Tiles start with land/ocean background. Terrain uses 16 cardinal-neighbor variants,
followed by coast quadrants, diagonal corners and river mouths where configured.
Unknown neighbors are excluded from the mask to avoid revealing hidden terrain.

City background, icon and population digit are separate layers. A sleeping or
fortified unit at the city position enables its thin garrison frame. City walls
are independent. A city without either state has neither frame. The map can show
`+` when a modded population no longer fits its badge; the full value remains in
state and the city panel.

Gameplay commands return stable notice keys and interpolation arguments. Play
formats them with SCRP Localization; language never changes saved game state.
Catalogues and plural rules are game JSON, while UTF-8 and bitmap text are shared
engine facilities. Technical errors go to diagnostics; player notices use translations.

The hidden memorial belongs to FirstDawn presentation. Its dedication and trigger
are built into the game; it does not affect game state or engine APIs.

## Saved state

The versioned JSON snapshot contains the complete map, explored cells, stable
terrain/unit IDs, entities, activity, wall state, seed and counters. Rules are
embedded and must match on restore, except the explicitly supported 0.4.x/0.5.0
missing-field migrations. Unrelated changes require starting a new game.

Unsigned 64-bit counters are stored as decimal strings to avoid JSON double
rounding. Parsing accepts exact integer numbers within the JSON numeric precision
range, or decimal strings for larger values. Restore validates a candidate state
before replacing the active game. Corrupt state, duplicate IDs, invalid positions
and configured cap violations fail without partial mutation.

Removing gameplay caps does not remove memory, address-space or numeric storage
constraints. Map coordinates use native integers; entity/counter values use
unsigned 64-bit storage.
