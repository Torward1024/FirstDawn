# FirstDawn (work in progress)

I am recreating **Sid Meier's Civilization (DOS, 1991)** in C++17 and SDL2.
I am making this project in memory of my father, **George Rudnitskij**, who loved
playing Civilization on his old PC.

My first goal is to reproduce the original rules, interface and behaviour. After
that, I want to add new features and improve replayability. Like OpenTTD, FirstDawn
reads original resources from the user's own game installation. A separate set of
original open source assets is planned for later.

The shared engine, **SCRP**, lives in its own
[repository](https://github.com/Torward1024/SCRP). FirstDawn and Scrapheart use an
exact engine commit recorded in `scrp.lock.json`.

## Current state

Version **0.3.0: localized first-city slice** is a playable development slice: one settler,
eight-direction movement, exploration, ending turns, founding and naming a city,
and saving/loading. Full Civ1 reproduction is still ahead.

- SCRP provides JSON, layered resources/configuration, saves and SDL2 presentation.
- Original PIC v3/PAL decoding supports X0/X1, LZW, RLE and M0 palettes.
- The resource gallery, verification and local BMP export remain available.
- Map graphics combine ground, terrain variants, coast quadrants and river mouths.
- Settlers use the original wagon sprite and the map scene uses its original palette.
- Cities combine their background, icon and original FONTS.CV population digits.
  A thin frame indicates a sleeping or fortified garrison; walls are an independent layer.
- World, terrain, unit parameters and visual bindings are JSON data. Gameplay caps
  are in `limits.json`; `null` removes a cap.
- Synthetic tests and JSON scenarios run without proprietary files. VS Code has
  launch profiles, build tasks and JSON schemas.

The local resource set has 106 PIC images, 10 MAP images, 38 palettes and nine font
sets. MAP files currently decode as indexed images; original world/save import is
not implemented.

The generator is a development placeholder. City economy/production, settler
improvements, combat, research, diplomacy, AI, victory and audio remain to be
implemented. Top menus and the city panel are an interface scaffold. The map
interface uses original FONTS.CV fonts; diagnostic mode retains a separate fallback
font. Garrison and wall states are stored and rendered,
but sleep, fortify and wall-building commands are not available yet.
See the [roadmap](docs/ROADMAP.md) and [behaviour notes](docs/ORIGINAL_LOGIC.md).

## Project layout

The layout follows Scrapheart. The engine implementation stays outside the game.

```text
scrp.lock.json      Exact shared engine revision
src/core/civ1/      Civ1 resource and format adapters
src/data/           Typed rules, limits and visual bindings
src/game/           Game state, commands, layered graphics and SDL screen
assets/data/        Project JSON content and schemas
assets/gfx/         Future original project artwork
assets/audio/       Future original project audio
assets/maps/        Future original project maps
docs/               Architecture, content, research and roadmap
tests/              Synthetic fixtures and command scenarios
tools/              Development and resource inspection tools
modtemplate/        Example resource overlay
engine/SCRP/        Managed engine cache, ignored
libs/               Local dependencies, ignored
Source_Resources/   User's original game files, ignored and read-only
local/              Research reports and exports, ignored
save/               User saves, ignored
build/ dist/        Build output and future packages, ignored
```

## Windows build

Use MSYS2 **UCRT64**, GCC, SDL2, Git and Python 3. SDL2 can come from MSYS2,
`libs/SDL2`, or a directory selected through `SDL2_DIR`. SDL2_mixer is not required.

```powershell
.\build.ps1
.\build.ps1 -Test
.\build.ps1 -Release
.\firstdawn.exe
```

The executable and runtime DLLs are placed in the project root, as in Scrapheart.
Normal builds fetch the pinned engine into `engine/SCRP`. An already cached commit
can be used offline with `-Offline`.

For local engine development, explicitly select the shared checkout:

```powershell
.\build.ps1 -EngineDir E:\Dev\SCRP
```

Publish and test an engine change before adopting it in the game:

```powershell
python tools/sync_engine.py --update
.\build.ps1 -Test
.\build.ps1
```

Commit the updated lock with the consumer change. Builds never silently follow a
moving branch. See [SCRP integration](docs/SCRP.md).

## CMake build

With SDL2 development libraries, CMake, a C++17 compiler, Git and Python installed:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

`-DSCRP_ENGINE_DIR=/path/to/SCRP` selects an explicit development override.
On Windows the executable is also placed in the project root.

## Original resources and controls

Put files from your own DOS game installation in `Source_Resources/`, or select
another directory with `--resources DIR` / `FIRSTDAWN_RESOURCES`. Original files
are read-only and never belong in this repository.

| Action | Default input |
| --- | --- |
| Move | Arrow keys or numeric keypad (eight directions) |
| Found and name a city | B, then Enter to confirm |
| End turn | Enter |
| Skip unit | Space |
| Next active unit | W or Tab |
| Center selected unit | C |
| Save / load | F5 / F9 |
| New development game | F2 |
| Quit / close dialog | Escape |

Click the minimap to move the view. Left-click selects a unit or opens a city;
right-click orders a move to an adjacent tile. Bindings are in `data/game.json`.
A small hidden memorial honors my father.

## Resource and development tools

```powershell
.\firstdawn.exe --gallery
.\firstdawn.exe --image SP257.PIC
.\firstdawn.exe --list
.\firstdawn.exe --verify
.\firstdawn.exe --image SP257.PIC --export local/exports/SP257.bmp
.\firstdawn.exe --tile-catalog
.\firstdawn.exe --reveal-map --seed 1
.\firstdawn.exe --simulate tests/scenarios/first_city.json
.\firstdawn.exe --diagnostic --smoke-test
.\firstdawn.exe --mod modtemplate --gallery
python tools/check_repository.py
```

`--capture local/exports/frame.bmp --smoke-test` saves a rendered frame locally.
Create the export directory first. `--diagnostic` uses placeholder graphics for
independent testing; `--simulate` runs commands without SDL or original resources.
Use `--help` for all options. The gallery uses arrows to switch images and Escape
to exit.

Game JSON objects merge across mounts, with later fields taking priority; arrays
and explicit `null` replace the earlier value. Gallery settings use whole-file
resource replacement. See [content and modding](docs/CONTENT.md).

## Development

Documentation, comments and service text are in English, stored as UTF-8.
Game UI text is a JSON localization catalogue, currently supplied in English.
Use `--language TAG` or `data/localization.json` to select a configured language.
See [localization](docs/LOCALIZATION.md) for fallback, plural forms and font mappings.
[CONTRIBUTING](CONTRIBUTING.md) describes checks and shared engine changes.
[Original data notes](docs/ORIGINAL_DATA.md) record format support and limitations.
Builds, original assets, derived images, saves and local instructions stay ignored.
