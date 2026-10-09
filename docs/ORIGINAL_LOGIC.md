# Original behaviour notes

These notes separate reference-backed behaviour from prototype assumptions. The
local DOS executable version/localization has not yet been identified conclusively.

## First-city commands

The original manual describes eight-direction movement, founding with B, naming
the new city and consuming the settler. A new city starts at population one.
Space skips a unit, W selects another and C centers the selected unit.

Terrain movement costs are configured in JSON and represented in thirds of a
movement point. Land settlers cannot enter ocean without transport. The prototype's
permission for an expensive first step is a configurable hypothesis awaiting a
controlled DOS comparison. Sight radii and exact fog edge behaviour also need
that comparison. The current deterministic continent/biome generator is a
placeholder; it does not reproduce the original generator. Dates are shown as
turn numbers until the original calendar is implemented.

## Native graphics

Local resource inspection and reference screenshots confirm that map cells are
composed from ground plus terrain overlays, rather than single opaque terrain
sprites. Connected relief/rivers use neighbor variants. Ocean edges include
quadrants, diagonal corners and river mouths. The scene uses its original palette.

Settlers use the SP257 wagon region, not the citizen figures. Cities combine a
background, icon and population digit. A thin frame marks sleeping/fortified units
in the city; an unoccupied city has no garrison frame. Walls add a separate thicker
layer. Sleeping/fortified states and walls persist in FirstDawn saves; their
commands/construction are not implemented yet.

Public reconstruction sources help cross-check atlas coordinates and font layout.
These are references, not a substitute for comparisons against the exact DOS build.
FirstDawn implements its own decoders and composition using user-supplied resources.

## Validation status

Synthetic tests cover commands, caps, saved state, font boundaries and layer
selection. `tests/scenarios/first_city.json` is an independent prototype scenario,
not a captured DOS golden result. Native catalogues and local frame captures aid
visual review. Full game parity, economic formulas and combat are not established.

## References

- [Original MicroProse manual PDF](https://www.retrogames.cz/manualy/DOS/Civilization_-_Manual_-_PC.pdf)
- [Manual transcription](https://www.civfanatics.com/content/civ1/manual/civ1_man.htm)
- [CivOne map tile composition](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/Sprites/MapTile.cs)
- [CivOne unit graphics](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/Sprites/Unit.cs)
- [CivOne city icons](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/Icons.cs)
- [CivOne font layout](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/FontSet.cs)
