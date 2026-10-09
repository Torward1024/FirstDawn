# Example mod

This overlay changes the resource gallery's window scale and first image using
JSON. Launch it with:

```powershell
.\firstdawn.exe --gallery --mod modtemplate
```

Later mounts override earlier mounts. Gallery `data/viewer.json` is replaced as a
whole file; repeat `--mod` to apply overlays in command-line order.

Game configuration objects merge recursively through SCRP, while arrays and null
replace the earlier value. See `docs/CONTENT.md` for partial rules/limits/visual
mods. No record merging by `id` is implied.

Do not put original resources or extracted images in this template. The gallery
schema is `assets/data/schema/viewer.schema.json`.
