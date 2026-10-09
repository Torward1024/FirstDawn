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

## Remaining research

Identify the exact executable build; establish MAP/SVE state structures, CVL and
text formats, all original UI font layouts, audio and original game logic. Successful
resource decoding alone does not imply reproduced rules or screens.

## References

- [PIC format research](https://canadianavenger.io/2024/09/17/pic-as-we-know-it/)
- [Civ1 extractor LZW implementation](https://github.com/civ-clone/civ1-asset-extractor/blob/master/LZW.ts)
- [CivOne map tile composition](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/Sprites/MapTile.cs)
- [CivOne font layout](https://github.com/Solen1985/CivOne/blob/master/src/Graphics/FontSet.cs)

Executable inspection found no reliable plain-text version marker. Two local
executables differ; their names, sizes and fingerprints remain in local research
files. Their exact version must not be inferred from filenames alone.
