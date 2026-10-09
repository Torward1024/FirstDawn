# Content and modding

## JSON documents

| Document in `assets/data/` | Purpose |
| --- | --- |
| `game.json` | Window, layout, input and saves |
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
`city_population`, `money`, `turns` and `city_name_bytes`. Set a value to `null`
for no gameplay cap. Use an exact nonnegative integer, or a decimal string for
values above 9007199254740991. Map dimensions in `rules.json` choose the generated
world size; the separate caps decide what is permitted.

The default caps are null. Memory and storage types still impose physical limits;
there are no inherited 256-unit or 256-city gameplay ceilings.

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
