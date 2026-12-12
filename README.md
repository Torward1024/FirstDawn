# FirstDawn

[![SCRP 0.2.0](https://img.shields.io/badge/SCRP-0.2.0-blue)](https://github.com/Torward1024/SCRP/tree/3b5f8044bc87a9da7840082f4b184112cda82bbc)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C)](CMakeLists.txt)
[![SDL2](https://img.shields.io/badge/SDL-2-194B6A)](https://www.libsdl.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-green)](LICENSE)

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

## Download and play

Download the archive for your system from [Releases](https://github.com/Torward1024/FirstDawn/releases).
I build Windows x64, Linux x64 and a universal macOS binary for Apple Silicon
and Intel. Extract the archive and point the executable at your own DOS
Civilization installation. I use revision 475.01 for comparisons.
Each package includes FirstDawn, its JSON files and SDL2.

```powershell
.\firstdawn.exe --resources "D:\Games\Dos\Civ"
```

```sh
./firstdawn --resources "$HOME/Games/Civ"
```

[Installation and file checks](docs/INSTALL.md) · [Build from source](#windows-build)
· [Compatibility](docs/DOS_CAMPAIGNS.md)

## Current state

FirstDawn **1.0.0** supports new campaigns, original DOS saves and all six
endings. I can also save a pending decision and return to it later. I tested two
full Roman campaigns with a save and reload at each of 1,001 orders.

**Known difference in imported games.** The DOS save records the map seed
without the running random state. The Russian launch in 1884 reaches the
same space victory in 1893 with the same 14% rating. The default continuation
scores 737 points. I recorded 733 in DOS. The government in China and the
Aztec capture differ. Resuming in 1892 matches the recorded score.
[Comparison details](docs/DOS_CAMPAIGNS.md#the-1884-russian-spaceflight)

## Earlier milestones

In **0.81.1**, I can open the original DOS saves from the title menu and continue them in FirstDawn. The original installation supplies the graphics, fonts, music drivers and campaign files. [Playing DOS campaigns](docs/DOS_CAMPAIGNS.md)

In **0.79.0**, I can open the six original advisors with F1–F6, compare civilizations in Demographics and look up any of the 169 distinct Civilopedia index names. [Report controls and original comparisons](docs/INFORMATION_REPORTS.md)

In **0.78.0**, I can build a ship in my cities, launch it from the World menu and race rivals to Alpha Centauri. I can finish at the landing or keep playing with the recorded score. [Play the two space scenarios](docs/SPACEFLIGHT.md)

In **0.77.0**, I can call a revolution, appoint a cabinet, change the tax and luxury rates and switch a city's production after a rival wins a wonder race. The cabinet portraits, wonder panoramas and newspaper artwork come from my own DOS installation. [Governments, wonders and global events](docs/GOVERNMENTS.md)

In **0.76.0**, I can receive an emissary, check an embassy dossier, negotiate in the animated throne room, bribe a unit, incite a revolt or send a caravan. The game reads the portraits, speeches and IBM speaker music from my local DOS installation. [Diplomacy, espionage and trade](docs/DIPLOMACY.md)

In **0.75.0**, I can direct the original unit orders, fight and hear the DOS battles, and occupy cities. The comparisons cover all 28 unit types, transport and air missions, nuclear fallout and what happens when a capital or the last city falls. [Orders and combat](docs/UNIT_ORDERS.md)

In **0.74.0**, I can manage a city through INFO, HAPPY, MAP and VIEW, direct its workers and production, and see the city change when construction finishes. Four complete Moscow frames match the DOS display pixel for pixel. [City controls and DOS comparisons](docs/CITY_SCREEN.md)

In **0.73.0**, rivals negotiate, exchange discoveries, plan secret attacks, send bombers and missiles, and build their own spacecraft. Barbarians can sack or occupy cities, and captured leaders pay a ransom. A saved turn resumes at the same decision, including while choosing a palace upgrade. All eleven independent-turn requirements have DOS comparisons. [Independent turns and DOS comparisons](docs/INDEPENDENT_TURNS.md)

The campaign opening lets you start a generated world, customize its geography or choose EARTH for historical starting positions. At the first research decision you can inspect an advance or save and return to the same point in the city turn. [Campaign opening and DOS comparisons](docs/STARTUP_CAMPAIGN.md)

End the turn in Rome to face a barbarian uprising, or defend Ostia against a pirate landing. Fleets carry their fighters and leader across the sea, and you can save during the voyage. [Both scenarios and their DOS rules](docs/BARBARIAN_RAIDS.md)

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/pirate_landing.json --save-dir save/pirates
```

Five Roman patrols can encounter all five village outcomes on one turn. Move each patrol one tile east. At the first village, name the new city or press Escape to decline. [Five villages and their DOS rules](docs/TRIBAL_VILLAGES.md)

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/five_villages.json --save-dir save/five-villages
```

Take a Roman diplomat and caravan to Babylon. Establish an embassy, inspect the dossier in Advisors and make a delivery. The home city lists the resulting trade route on INFO. [Foreign missions and controls](docs/CAMPAIGN_MISSIONS.md)

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/foreign_missions.json --save-dir save/foreign-missions
```

In the city of Ostia, move a citizen from Fish to Gold. The city trades three food for one shield and four trade. All ten terrain resource sprites appear in the world and city views. [Terrain resources and yields](docs/TERRAIN_RESOURCES.md)

```powershell
.\firstdawn.exe --seed 1 --civilization romans --scenario-start tests/scenarios/resource_coast.json --city --save-dir save/resource-coast
```

Off Thebes, a Babylonian submarine spots your transport. Press
**Up** to enter its lookout. End the turn there and the settlers go down with
the ship. Sail three squares east and the cruiser searches the water where
you were last seen. [Play the coastal sighting](docs/COASTAL_SIGHT.md)

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/coastal_lookout.json --save-dir save/coastal-lookout
```

At Antium, sail past a frontier patrol and press **U** to land your settlers.
[Play the frontier patrol](docs/NAVAL_PATROL.md)

You can also fly a bomber from a Roman carrier, strike the garrison at
Ur and move the ship before the bomber returns. Press **G** and select the
garrison to launch. **H** recalls a selected aircraft to a friendly city or deck.

```powershell
.\firstdawn.exe --civilization romans --civilizations 3 --scenario-start tests/scenarios/carrier_strike.json
```

You can also intercept a Babylonian bomber over Antium or divert after losing
the carrier. [Air campaign and controls](docs/AIR_CAMPAIGN.md)

In the naval campaign, you can intercept an overseas expedition. You command a Roman
ironclad east of Ur. Babylon gathers three passengers, sails with a cruiser
and tries to settle the eastern island. Leave the ironclad in position to see
the escort in action, or sail west and attack the loaded ship before help arrives.

```powershell
.\firstdawn.exe --civilization romans --civilizations 3 --scenario-start tests/scenarios/naval_convoy.json
```

In a second scenario a battleship opens fire on Ostia and cavalry takes the port
in the same turn. [Naval campaigns and controls](docs/NAVAL_CAMPAIGN.md)

You take your turn in your civilization's original slot. As
Babylon in a three-civilization game, you can meet one rival before the year
changes and another in the new year. Your city then finishes production and its
new unit can move immediately. You can save and resume at either meeting.
[Playable example](tests/scenarios/human_round.json)

Rival armies can follow the original DOS land routes. On the
same map a chariot takes 12 turns to go around a lake and capture a city.
The default improved route takes 11 turns. Both armies find another crossing
approach if the next tile floods, and both can resume from a mid-march save.
[Distant assault comparison](docs/TRAVEL_ORDERS.md#distant-land-assault)

A rival moves its settlers and land armies in their shared unit
slot order. An army can take its step before a settler meets you. A sentry or
fortified guard can also trigger a meeting. Saving at the emissary and loading
resumes that unit with the same movement and random state.
[Unit turns and DOS comparison](docs/ORIGINAL_LOGIC.md#unit-slots-within-a-rival-turn)

Rival defenders march to vacant cities. A city with too few
guards can call for reinforcements on the next turn. A field sentry can wake
for the order, while a needed city guard stays to defend its post.
[Rival city missions](docs/RIVAL_MISSIONS.md)

Press **G** or choose **Orders → GoTo**, then click a map square.
The unit uses its remaining movement and continues in later turns. Rival land
armies also plan complete routes to their city targets. On a matched six-tile
journey, the new route gets a chariot there one turn earlier.
[Travel orders and DOS comparison](docs/TRAVEL_ORDERS.md)

Open **World → PowerGraph** to follow each civilization's
strength, or **World → Civilization Score** to see citizens, wonders and the
current total. F11 opens World. Both reports also appear at scored endings.
[Campaign reports](docs/CAMPAIGN_REPORTS.md)

You can watch your civilization grow on the replay map. Open
**Game → View Replay** for quick or complete playback, or write a dated
chronicle to `replay.txt` in your save directory. Conquest and the final year
also offer the replay. [Historical replay](docs/HISTORICAL_REPLAY.md)

You can open the Hall of Fame from the main menu and see your
leader compared with a historical figure when you finish a scored campaign.
The game reads your DOS standings and records new results in the save directory.
Try `firstdawn.exe --script tests/scenarios/civilization_score.json --save-dir build/rome-demo`
to retire with Rome's 147 points and meet Emperor Nero. [Hall of Fame](docs/HALL_OF_FAME.md)

You can also win a campaign by conquest. The last rival can still return
with a settler or split after losing its capital. When the last surviving rival falls,
you collect any captured advance and see your conquest score. To try the last move,
run `firstdawn.exe --script tests/scenarios/conquest.json`, move one tile east and
choose Writing. [World conquest](docs/CONQUEST.md)

The campaign includes settlers, eight-direction movement,
exploration, founding cities, worked tiles, food and growth, unit production
and saving/loading. [Diplomatic meetings](docs/DIPLOMACY.md)
interrupt human land encounters before combat and support ordinary peace proposals,
tribute, Senate intervention and animated audiences with the original leaders. Pending decisions
survive saving/loading. Ordinary land sightings now interrupt human movement or
rival settler/military processing; saved continuation resumes without repeating
city finances, movement or random decisions. The independent-turn comparisons cover public treaties, secret attacks and the year change.
[Rival occupation](docs/RIVAL_OCCUPATION.md) now takes adjacent empty cities,
credits the actual captor's treasury/knowledge and replays the change of control.
[City missions](docs/RIVAL_MISSIONS.md) now send ordinary land attackers toward
foreign towns and preserve their destinations across saved meetings. Improved routes can take a different legal course around an obstruction.
[Late rival elimination](docs/RIVAL_ELIMINATION.md) clears an opponent after its
last military city loss when the original replacement window is closed, with
saved history and deferred captured-technology selection. Ordinary early losses
now support [paired rival replacement](docs/RIVAL_REPLACEMENT.md). [Starvation loss and human defeat](docs/CIVILIZATION_LIFECYCLE.md) now use the
native cities/settlers condition, save the result and stop further orders.
Capital capture can cause a civil war. A colony arriving at Alpha Centauri triggers
the space victory, final score and Hall of Fame. [Campaign endings](docs/SPACEFLIGHT.md)
[Revolutions and government choice](docs/GOVERNMENTS.md) are playable through
GAME, including Anarchy and Pyramids.

See the [implementation audit](docs/IMPLEMENTATION_STATUS.md) for tested
behaviour and the [roadmap](docs/ROADMAP.md) for the remaining full-game comparisons.

Rival land settlers now continue founding cities beyond the opening. Their
heading and independent exploration survive saves; see
[rival expansion](docs/RIVAL_EXPANSION.md) for the native comparisons and remaining AI work.
Military land units now retain city garrisons and send surplus defenders/offensive
units on local patrols; see [rival land units](docs/RIVAL_LAND.md) for the bounded
initial patrol path. [Tactical attacks and replay](docs/RIVAL_ATTACKS.md) now add
favorable adjacent battles, persisted peace pairs and visible opponent actions.
The later rival, occupation and diplomatic comparisons are in the [implementation audit](docs/IMPLEMENTATION_STATUS.md).

- SCRP provides JSON, layered resources/configuration, saves and SDL2 presentation.
- Original PIC v3/PAL decoding supports X0/X1, LZW, RLE and M0 palettes.
- The resource gallery, verification and local BMP export remain available.
- Map graphics combine ground, terrain variants, coast quadrants and river mouths.
  Revealing neighboring cells does not reshape already visible terrain.
- Settlers use the original wagon sprite and the map scene uses its original palette.
- Cities combine their background, icon and original FONTS.CV population digits.
  A thin frame indicates a sleeping or fortified garrison; walls are an independent layer.
- World, terrain, unit parameters and visual bindings are JSON data. Gameplay caps
  are in `limits.json`; `null` removes a cap.
- Cities accumulate food and shields, grow or lose population, and produce settlers
  researched units or buildings. Production choices enforce prerequisites,
  obsolescence, coast/location requirements and world wonder uniqueness.
- City population is divided into workers and specialists. Click a worked tile to
  release an entertainer, then a free tile to assign a worker. Click a specialist
  to cycle entertainer, taxman and scientist; their availability and yields are JSON.
- Startup provides new/load/resume, difficulty, competition, civilization and editable leader name.
  Settings are saved per game; chosen difficulty affects the implemented rules.
  Native LOGO/DIFFS/CUSTOM artwork uses JSON bindings and its original palettes.
  World customization controls native land, temperature, climate and erosion/river
  stages. JSON map presets include 80x50, 120x75 and 160x100; sizes and settings
  persist in saves. Competition defaults to seven civilizations; the menu offers
  three through seven, with native paired slots, availability and start spacing.
  Participant identities and palette bindings persist across sessions. Geographic
  compensation grants extra settlers and weighted starting advances; scoring and
  weights are JSON. EARTH reads the licensed MAP.PIC and places civilizations on their historical squares.
  [Opening sequence and comparisons](docs/STARTUP_CAMPAIGN.md)
- Civilization totals sum all cities. The semicolon key shows inhabitants, population points,
  workers, specialists, treasury and collected research. Specialist taxes/science
  accumulate each turn and persist in saves. F6 displays the science report. The backslash key allocates
  luxury, tax and science rates. Seven-player starts offer all fourteen civilizations;
  lower competition counts restrict the available color slots as in the original.
  The research chooser shows eligible advances only, hiding locked and already
  known nonrepeatable technologies, with the native offer cycle above Chieftain.
- The combined budget previews tax income, building upkeep, balance and city science/luxury output
  while editing rates in ten-percent steps, totaling 100%. Enter or Apply commits;
  Escape cancels. Every owner collects taxes and pays upkeep from its own treasury.
  Anarchy skips income/upkeep; insolvent buildings are sold in catalog order.
  `limits.json` defaults money, cities and units to `null` (no gameplay cap).
  An advanced-settings interface for these limits is still planned.
- New games start with 50 gold on Chieftain and zero on higher difficulties;
  the human begins at 50% tax / 50% science. Rivals start with civilization-specific
  rates, then adjust luxury/tax/science after their city economy phase using unrest,
  treasury and personality. Starting money, rates and decision parameters are JSON.
  Existing saves retain their money and current rates.
- Rivals collect science per city and choose an eligible advance when a discovery
  is funded, using native weights, personality and Chieftain suppression. Research
  persists separately for each owner; costs, weights and exclusions are JSON.
  Discoveries unlock products, remove obsolete barracks and propagate through the
  Great Library. Native rivals cannot select Future Tech; mods may enable it.
  Discoveries show the era artwork and the Civilopedia entry. Research resumes between city slots after a choice or a reload.
- Open Buildings (S) in a city, select a building and confirm its sale. The list
  supports mouse, arrows and paging; the confirmation defaults to Cancel. Stock
  rules allow one sale per city per turn for the building's shield cost, including
  palaces and walls. Wonders and assembled spacecraft parts are excluded.
  Benefits/upkeep change immediately, and the sale marker survives saving/loading.
  Refunds, eligibility categories and the per-turn restriction are JSON settings.
  Selecting an improvement in the city list opens the original sale confirmation.
- Buy production with B or the city button. The confirmation shows price and
  treasury; Enter/Y or Buy pays, Escape/N or Cancel leaves the order unchanged.
  Purchased shields persist and complete in the next production phase. Unit,
  building, wonder/spacecraft and empty-stock prices are JSON rules verified against
  657 owned-code inputs. Disorder blocks unit purchases, but permits buildings.
  The city screen comparisons cover the purchase quote, the sale offer and the production chooser.
- Change production with C or Change in the city. The chooser lists only currently
  available products on the original gray pattern, with cyan selection, estimated
  turns and unit A/D/M. Arrows and paging browse; Enter or clicking a row commits;
  Escape cancels. H/F1 or Help Available opens catalog facts, including costs and
  prerequisites, without changing the order. Unit previews use original sprites.
  The city uses the native blue layout, building thumbnails, population/resource
  rows and storage boxes. INFO shows the garrison, MAP opens the city map and VIEW
  opens the city panorama. [City screen comparisons](docs/CITY_SCREEN.md)
- Settlers build roads, irrigate, mine and convert terrain. Bridge Building unlocks
  river roads, RailRoad unlocks railroads and Construction unlocks fortresses.
  Improvements affect travel, yields and defense; construction progress is saved.
- Settler progress is independent per unit; Explosives does not double work speed.
  A worker whose project finished before its turn slot retains its movement.
  With RailRoad known, unfinished R work continues into rails when another settler
  completes the road, preserving that worker's accrued progress.
  Irrigation/mining also retain progress when another worker changes the terrain,
  provided the same order remains possible there.
- R/I/M/P/F letters identify ongoing settler work. P cleans an existing polluted tile;
  city names are centered below their map tile and clipped to the world panel.
- Shift+P pillages one improvement layer and spends the remaining movement:
  irrigation/mining, then railroad, then road. Eligibility and priority are JSON.
- The default window is 1280x720 at 2x pixel scale. Resizing reveals more map tiles
  while retaining that scale. Game → Options offers integer scales from 1× through 8×.
- Active selected units blink and slide between tiles. Sleep/fortify orders persist;
  sentries use faded icons and fortified units have thick borders. Map unit lists
  and city garrison icons wake units. Minimap navigation respects UI boundaries.
- Synthetic tests and JSON scenarios run without proprietary files. VS Code has
  launch profiles, build tasks and JSON schemas.
- Ordinary combat includes terrain, fortification, walls, veterans, stack losses
  and city population damage. Try the [prepared encounter](docs/SCENARIOS.md) with
  `firstdawn.exe --script tests/scenarios/combat.json`. Its opponents are stationary;
  ordinary new games now move rival settlers toward local settlement sites and found
  their first cities. Rival cities gather food/shields, grow and face starvation.
  Production uses local output, garrisons, personality, difficulty, continental
  strength and current treaties. Rivals complete units, improvements and wonders,
  assign diplomat and caravan missions, evaluate missile targets and fit spacecraft
  parts. Their budgets, research and strategic orders survive saving.
- City output and production eligibility use their owner's government, trade rates
  and knowledge. Rival workers no longer depend on human exploration. Foreign
  policies can be saved and configured in JSON scenarios. Rivals review their own rates and reserves. Food phases resolve the preceding turn's stores before new income,
  including granary retention, settler starvation and city abandonment.
- Entering an empty enemy city captures it, loses one citizen, resets shields and
  applies the original building-loss mask. Gold and one chosen enemy technology
  can be acquired. Try `firstdawn.exe --script tests/scenarios/capture.json`;
  [behaviour notes](docs/ORIGINAL_LOGIC.md#city-occupation-090) describe remaining limits.

The reference installation has 106 PIC images, ten saved MAP pages, 38 palettes and
nine font sets. Load Game reads the world and campaign state from each original
MAP/SVE pair. [Playing an original campaign](docs/DOS_CAMPAIGNS.md)

The catalogs are checked against the local CIV.EXE: 67 ordinary advances plus
repeatable Future Tech, 28 units and 45 buildings/wonders/spacecraft products.
City calculations include corruption, rounded trade allocation, specialist/building
bonuses, happiness/disorder, industrial pollution and nuclear meltdowns. The
calendar begins in 4000 BC. These implemented calculations do not establish full
turn-by-turn DOS parity.

Terrain stages, polar belts, site scores and isolated first-civilization placement
match local original-code traces. Starts use existing land without a forced clearing.
Rival allocation and geographic compensation also match isolated native traces.
Open areas include whole-screen transitions, complete DOS AI-state import and recorded start-to-ending comparisons. Starting advances
depend on geography and rival positions. They unlock prerequisites without raising
the discovery counter; schema-3 saves retain this distinction and load older games.
The city uses a native-size canvas for its four views. The Game and World menus and six advisors have original-game comparisons.
The map interface uses original FONTS.CV fonts; diagnostic mode retains a separate
fallback font. City walls can be researched, built, saved and rendered, and protect city defenders.
See the [ranked parity backlog](docs/PARITY_STATUS.md), [extraction strategy](docs/PARITY.md),
[roadmap](docs/ROADMAP.md) and [behaviour notes](docs/ORIGINAL_LOGIC.md).

In AD years on Prince and above, rival cities need less food to grow and
fewer shields for units and ordinary buildings when the human leads the power
standings. When a capital falls, an eligible civil war creates a successor,
transfers the rebel cities and units and splits the treasury.
[Power standings and capital capture](docs/POWER_AND_CIVIL_WAR.md)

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
Tests also need CMake and Ninja, available as MSYS2 UCRT64 packages or portable
tools in `libs/cmake/<version>/bin/` and `libs/ninja/`.

```powershell
.\build.ps1
.\build.ps1 -Test
.\build.ps1 -Release
.\firstdawn.exe
```

The executable and runtime DLLs are placed in the project root, as in Scrapheart.
Normal builds fetch the pinned engine into `engine/SCRP`. An already cached commit
can be used offline with `-Offline`.

`-Test` configures the CMake/Ninja graph in `build/cmake`, builds shared libraries
once and runs the full CTest suite. Unchanged sources are reused on later runs;
headers, compiler flags and the selected engine remain dependency inputs.
Compilation defaults to two jobs; use `-Jobs 4` to change it. Tests run sequentially.
`-Release`, `-Offline` and explicit `-EngineDir` also apply to test builds.
Windows CI uses the same graph with separate configure/build/test steps and keeps
an independent PowerShell release build and game smoke check.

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

### Release builds

The [release workflow](.github/workflows/release.yml) builds all three systems
from the same commit with the SCRP revision in `scrp.lock.json`. Run it on a
branch to preview the archives. A numeric version tag publishes a GitHub
release when every package passes. The tag must match `src/Version.h` and
have notes in `docs/releases/<version>.md`. If a commit skips push workflows,
run the release workflow manually on the tag.

Windows and macOS use SDL 2.32.10 with pinned download checksums. Windows
uses the official MinGW SDK and macOS builds both architectures from source.
Linux packages the SDL2 library from Ubuntu 22.04. The macOS job also tests
SCRP's JSON number conversions on Apple libc++.

The jobs test the extracted game using a synthetic city and a headless SDL
frame. The publishing job verifies all three SHA-256 files and checks the
list of archive members before uploading the six attachments.

After a local Windows Release build I create a portable ZIP and its SHA-256 file under
`dist`. By default the packaging script checks both DLLs against the selected
MSYS2 installation. For a build using the official SDL2 SDK, pass
`--sdl-mingw` with the extracted SDK root containing `LICENSE.txt` and
`x86_64-w64-mingw32`. The script extracts the ZIP and runs the packaged
version check, resource verification and a headless render using the system DLL
search path.

```powershell
python tools/package_release.py --prefix C:/msys64/ucrt64 --resources D:/Games/Dos/Civ
```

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
| End turn | Enter; Space when no active unit has movement left |
| Skip selected unit | Space while active units still have movement |
| Next active unit | W or Tab |
| Sleep / fortify (non-workers) | S / F |
| Settler road or railroad / agriculture / mining or forest | R / I / M |
| Settler fortress | F |
| Settler cleanup of existing pollution | P |
| Pillage an improvement | Shift+P |
| Startup / new game menu | N |
| Civilization population summary | Semicolon |
| Center selected unit | C |
| Quick save / load | Left bracket / right bracket |
| City, military, intelligence, attitude, trade, science | F1–F6 |
| Wonders, Top 5 Cities, score, world map | F7–F10 |
| Game / World / Civilopedia | Alt+G / Alt+W / Alt+C |
| Luxury-tax-science rates | Backslash |
| Quit / close dialog | Escape |

Enlarge or maximize the window to see more of the map at 2x scale. The initial
logical canvas is 640x360; `window.width`, `height`, `scale` and `resize_canvas`
are in `game.json`. The original resource gallery retains its separate layout.

Click the minimap or an empty map tile to move the view. Left-click a unit tile to
open its unit list, then click an icon to activate that unit. Left-click a city to
open its panel. Right-click orders a move to an adjacent tile. Bindings are in `data/game.json`.
Inside a city, C/Change opens the production chooser. Up/Down and PageUp/PageDown
browse available units, buildings and wonders; Enter or a row click chooses one.
H/F1 opens product information; closing it returns to the same selection.
R/Rename edits the city's name; Enter confirms and Escape cancels. Typing replaces
the selected default, Backspace removes a character, and names persist in saves.
HAPPY shows successive citizen moods after luxury, building, military and wonder
effects, with the original conditional rows and cause icons. The population
arrows also page these rows when modded populations exceed their visible area.
Click a garrison icon to wake and select that unit; Enter/Escape closes the panel.
The population row uses the original citizen/specialist figures. Its arrows page
through large populations. Click a worked city tile to turn its worker into an
entertainer; click an available tile to employ a specialist. The city center always
works. Taxmen/scientists require city size 5 by default. A restores
automatic assignment. Wheel/Shift+wheel pans previews for modded city radii.
Movement duration is `animation.unit_move_ms` in `game.json`; zero disables sliding.
By default the turn advances after the last active unit uses its movement or receives
a skip/sleep/fortify order, once animations and dialogs finish. Turns without active
units wait for Space/Enter. Set `turn_flow.confirm_end_of_turn` to `true` in `game.json`
to always wait for confirmation. The waiting sidebar shows a blinking End of Turn.
Settlers build roads, irrigate or mine, and clear/plant forest where the terrain
permits. Work spans turns and survives saves; activate a working unit through its
map icon to cancel. R builds a road or upgrades an existing road to railroad;
F builds a fortress with settlers and fortifies other units. These upgrades require
their corresponding technologies and cannot be built inside cities. Roads connect
in eight directions. Moving between paved cells costs one third of a movement
point, or zero when entering railroad. Improvements affect the city's worked tiles.
Try `firstdawn.exe --script tests/scenarios/engineering.json` for a prepared map.
Pollution cleanup takes four worker turns by default, persists in saves and shows P.
Pollution halves tile yields, rounding upward. Industry and population can generate
pollution; an unsafe nuclear plant in disorder can melt down. Global warming is pending.
Shift+P removes one improvement layer, leaving fortresses and pollution intact.
Fighters, diplomats and caravans cannot pillage; cities cannot be pillaged.
Attacking or pillaging under a peace treaty requires confirmation and can draw a Senate veto. Try
`firstdawn.exe --script tests/scenarios/pillage.json` for a prepared map.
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
python tools/read_civ1_tables.py Source_Resources/CIV.EXE --check-rules assets/data/rules.json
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

## License

My code and project documentation are distributed under the [MIT license](LICENSE).
Original Civilization artwork, fonts, sound and other game resources retain their
owners' licenses and are supplied separately by the user. Dependencies retain their
own licenses; SDL2 uses the [zlib license](https://www.libsdl.org/license.php).

Map sizes are configured in `assets/data/rules.json` under `generator.sizes`.
Choose **Customize World** and press **Tab** at land mass to select a size, or pass
`--map-size huge`. Add more presets in JSON; `limits.json` controls optional caps.
The 120x75 and 160x100 presets contain 2.25 and 4 times the original tile count.
