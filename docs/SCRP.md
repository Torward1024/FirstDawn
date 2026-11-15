# SCRP integration

The complete reusable runtime lives in the standalone
[SCRP repository](https://github.com/Torward1024/SCRP). My local development
checkout is `E:\Dev\SCRP`. Games contain rules, content, format decoders and thin
typed adapters; shared implementations are maintained only in SCRP.

Core contains JSON/XML/VFS, layered configuration, math/RNG, animation, events,
signals/stats, grid/collision/navigation, saves, localization, UTF-8 and fixed-step timing.
`SCRP::SDL2` contains windows, pixel output, sprite registries, rendering/cameras,
input, diagnostic/Unicode bitmap fonts, lighting, particles and decals. `SCRP::Audio` is separate.

## Pinned builds

`scrp.lock.json` records a full commit SHA. Normal builds automatically resolve it
into the ignored `engine/SCRP/` cache. The bootstrap in each game is identical to
the canonical SCRP script. Git and Python are needed; an existing cached revision
works offline. An unexpected origin or local cache modifications cause an error
without overwriting the checkout.

```powershell
.\build.ps1
.\build.ps1 -Test
.\build.ps1 -Offline
```

Explicitly select a development checkout to test unpublished changes:

```powershell
.\build.ps1 -EngineDir E:\Dev\SCRP
```

After testing and publishing SCRP, adopt its current remote revision deliberately:

```powershell
python tools/sync_engine.py --update
.\build.ps1 -Test
.\build.ps1
```

Commit the tested lock update. Games may adopt revisions independently; builds
never silently fetch a moving main branch or modify a sibling working checkout.

`build.ps1 -Test` uses the same CMake dependency graph, with CMake/Ninja required
for tests. `-Offline` is forwarded as `SCRP_OFFLINE`; explicit `-EngineDir` is
forwarded as `SCRP_ENGINE_DIR`. Direct CMake builds can select these cache options
too. Common engine/game/UI sources compile once and are reused across test
executables. The engine lock and source/header dependencies still control rebuilds.

## JSON boundary

Scrapheart uses `scrapheart.json` for mount order and `assets/data/engine.json` for
window/timing, input, sprite/sound roles and effects. Game enums remain in the game.

FirstDawn keeps Civ decoders, gameplay and its own JSON documents: `game.json`,
`rules.json`, `limits.json`, `visuals.json`, `sprites.json`, `viewer.json` and
`localization.json` with language catalogues.
SCRP accepts decoded indexed textures and atlas regions without knowing Civ file
formats or coordinates. Shared JSON serialization and exact unsigned counters
support FirstDawn saves without putting game rules into the engine.
SCRP Core also finds weighted paths on caller-supplied edges. FirstDawn supplies
the map wrap, legal moves, terrain costs and destinations for GoTo and rival city missions.

Original resources are read-only in ignored `Source_Resources/`. Analysis and
exports go into ignored `local/`. Neither originals, derived assets nor bundled
runtime libraries belong in SCRP.
