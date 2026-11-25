# Original resource research

Original game files are supplied locally by the user. `Source_Resources/` is
read-only and ignored; reports, checksums and derived images belong in `local/`.
The repository contains project code/data and synthetic fixtures only.

## Local inventory

The inspected set contains 199 files, including 106 PIC, 38 PAL, 10 MAP, 10 SVE,
five CVL files and FONTS.CV with nine font sets. The DOS version/localization is
not yet identified. The observed SVE files are 37856 bytes; their state format is
not implemented. Local inspection tools record names, sizes and hashes without
publishing original bytes.

## Implemented codecs

PIC v3 supports X0/X1 image chunks, LZW data, RLE runs and M0 palette chunks. PAL
files decode original color entries. MAP files currently decode as indexed images;
this is not world-map or save import.

The gallery resolves embedded/external palettes with configured overrides and
fallbacks. Ten local MAP images currently use inherited palettes; those palette
associations remain unverified. The map scene instead explicitly applies its JSON
external scene palette after decoding, preserving native indexed colors.

FONTS.CV contains a little-endian font count/offset table. Each selected set has
character widths, an eight-byte header and row-major glyph data with the original
bit order. Decoding builds an indexed glyph atlas with advances. One declared
width in the local font exceeds its physical row width; decoding clamps it to the
available row bits. Population digits and the map interface now use original fonts. Header spacing
is preserved; roles and optional Unicode-to-slot mappings are JSON bindings.

## Map composition

SP257 provides common ground, river variants, unit icons and city components.
TER257 provides terrain overlays and coast/river-mouth variants. SP299 supplies
special coast corners. Coordinates, palettes, remaps and neighbor masks are
configured in `assets/data/visuals.json`, not hidden in engine code.

City garrison and wall frames are independent of the background/icon/population
layers. `--tile-catalog` displays isolated/joined terrain and four city states for
local comparison. Exported resources and native frame captures stay ignored.

The twelve DOS terrain records select consecutive 15×15 regions on row 113 of SP257. Ten have visible resource artwork. Grassland has a separate 7×7 shield mark at (153, 41). The world and city views share these bindings. [Placement, draw order and yields](TERRAIN_RESOURCES.md)

## Local engineering table

The local `CIV.EXE` is 304512 bytes, with SHA-256
`68c4ef132963b066fbeb42314047856ff8f9792a5fde2bdbc05bb23a0ec54970`.
At offset `0x24FEB`, twelve 12-byte records contain six little-endian signed
16-bit values: irrigation effect/duration, mining effect/duration and two AI flags.
Record order is desert, plains, grassland, forest, hills, mountains, tundra,
arctic, swamp, jungle, ocean and river. Negative effects encode disabled work (-1)
or a yield bonus (-2 means +1, -4 means +3). Positive conversion IDs are map codes:
2 is forest, 6 is plains and 10 is grassland, rather than indices in that record order.

These effects/durations were checked locally before supplying the JSON work rules.
The road duration policy is twice terrain movement cost; road phase timing still
requires a DOS comparison. The table matches published executable research, but
its location alone does not identify the exact build. Original binaries stay local.

## Remaining research

Identify the exact executable build; establish MAP/SVE state structures, CVL and
text formats, all original UI font layouts, audio and original game logic. Successful
resource decoding alone does not imply reproduced rules or screens.

## References

- [PIC format research](https://canadianavenger.io/2024/09/17/pic-as-we-know-it/)
- [Civ1 extractor LZW implementation](https://github.com/civ-clone/civ1-asset-extractor/blob/master/LZW.ts)
- [CivOne map tile composition](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/Sprites/MapTile.cs)
- [CivOne font layout](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/FontSet.cs)
- [Civ1 executable table research](https://forums.civfanatics.com/threads/modding-civilization-i-data-tables.331078/)

Executable inspection found no reliable plain-text version marker. Two local
executables differ; their names, sizes and fingerprints remain in local research
files. Their exact version must not be inferred from filenames alone.

## Executable catalogs (0.7.0)

`tools/read_civ1_tables.py` reads the supplied executable without changing it.
It validates the recognized SHA-256 before using revision-specific offsets and
unpacks the EXEPACK main image in memory. Unknown executables are rejected.
Offsets below refer to the unpacked 199776-byte main load image:

| Table | Offset | Records | Record bytes |
| --- | --- | --- | --- |
| Technologies | 0x2A68A | 72 | 22 |
| Production | 0x2AD4A | 46 | 30 |
| Wonder expiry | 0x2B2AE | 22 | 2 |
| Units | 0x2B2DA | 28 | 34 |
| Civilization city names | 0x26180 | 14 x 16 | 13 |
| Leader/civilization records | 0x2B6CC | 15, including the barbarian slot | 58 |

The 67 ordinary technology rows are followed by four unused slots and Future Tech.
Production excludes NONE: 21 ordinary buildings, three spacecraft types and 21
wonders. Unit costs and production costs are stored in tens of shields. Signed
technology references and 127 sentinels are interpreted explicitly. Terrain yields,
movement and defense factors were also inspected in the native terrain table.

Run the local catalog audit with:

```powershell
python tools/read_civ1_tables.py Source_Resources/CIV.EXE --check-rules assets/data/rules.json
```

CI tests use synthetic packed streams and table rows, independent of proprietary
files. Private exports and disassembly remain ignored local research. The executable
also contains 23 overlay modules; recognizing their layout does not establish the
exact retail patch/version or implement their game behavior.
