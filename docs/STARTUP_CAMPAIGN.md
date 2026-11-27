# From the title screen to the first research decision

Start a New Game generates an 80 × 50 world with the four middle settings. EARTH reads the terrain raster in the mounted DOS MAP.PIC and uses historical starting squares. Customize World asks for land mass, temperature, climate and age. Press Tab on the land-mass screen to select a different map size. An explicit seed reproduces the world, opponents and starting gifts. Normal launches use the low fifteen bits of the current time.

The creation sequence reads STORY.TXT and the eight BIRTH pictures. The difficulty screen accepts either a portrait or a list entry. Escape chooses Chieftain. Competition offers seven through three civilizations. Each eligible color slot has two possible identities. Escape at the tribe list draws a slot and opens the tribe-name editor. The following field accepts the leader's name. The welcome names starting advances and shows the chosen difficulty portrait. Both names and the complete generated world travel with the save.

## Science during a turn

The first city with science can interrupt the human city phase. The chooser lists advances in native slot order after checking prerequisites and applying the difficulty and discovery-count filter. On Chieftain the advisor can recommend an advance and list its unlocks. F1 or a right click on a choice opens its Civilopedia entry. Returning preserves the selected row. Escape accepts the first option at a required decision. F6 opens the Science Report with the current target, accumulated beakers and known advances. Closing the report preserves the research target.

A save at that decision records the next city slot, the pending choice, the recommendation and any growth already processed. Loading it reproduces the offers. Choosing an advance finishes the remaining cities that turn. A later discovery uses the scholars, artwork and palette for the era before the grant, then opens the advance's entry. Acquisition from another civilization or the Great Library records the source separately from the world's first developer.

## Comparison record

| Path | Reference and regression check |
| --- | --- |
| Generated worlds and historical Earth | Five DOS terrain and site traces, all 81 terrain-setting combinations, fourteen roster cases and sparse islands. Three additional Earth runs compare all 4,000 terrain cells, the physical slots, historical locations and remaining random state. The decoder test also supplies a wider scanline with invalid padding outside the map. |
| Screens and controls | DOSBox VGA captures cover the title menu, cumulative world settings, difficulty portraits, competition, tribe selection, leader entry and the welcome. The 320 × 200 logical canvas centers on larger displays. Seven aligned VGA comparisons match between 63,908 and 63,968 of 64,000 RGB pixels, including the full terrain-settings page, portrait list and leader editor. The captures include a live mouse pointer or text caret. Model and SDL tests cover the size extension, custom identity, mandatory Escape, help, restored selection and F6. In DOSBox, moving down from Alphabet to Masonry and pressing Escape produced a Science Report naming Alphabet. An equivalent Roman position in FirstDawn matches all 64,000 RGB pixels of that report, including its ancient advisor portrait and first beaker. The research chooser matches 19,747 of 19,796 pixels of the dialog, with the difference confined to the mouse pointer. |
| Creation and discovery | Story paragraphs, eight pictures, caption cues and palette rotations come from the DOS data and dispatcher. Discovery backgrounds use the original 85-color palette splice and the advance's icon crop. The mounted text supplies the Civilopedia entry. |
| First research and subsequent grants | Ten saved DOS positions compare the ordered offers. A two-city checkpoint on each of the five levels compares the recommendation, selection, city production and science after reload. The licensed-resource run starts five games on Earth, founds Rome and plays through the first decision. Separate grant cases cover gifts, independent development, conquest, borrowing, the Great Library and repeatable Future Tech. |
| Difficulty beyond the opening | Existing suites cover income, happiness, city costs, science, combat, replacement, diplomacy, barbarian dates, pollution, scores and retirement. Twenty-five DOS wonder draws compare level, size, unrest, competition and fission gates. A five-level campaign compares the palace award, historian visibility, rival government review and save continuation. |

The comparison fixtures contain numbers and commands. Original pictures, fonts, passages, saves, executable traces and captured frames stay in the local installation. Audio playback, importing a complete DOS campaign save, full Civilopedia presentation and late-game report artwork have their own roadmap contracts.

## Reproducing the checks

Run the normal Windows test build first. Its startup and science suites use synthetic assets. To repeat the historical-map comparison with a licensed installation, run the model test again with the resource directory. Preview individual screens using the same game renderer.

```powershell
.\build.ps1 -Test -Offline
.\build\cmake\firstdawn_startup_campaign_tests.exe Source_Resources
.\firstdawn.exe --earth --civilization romans --difficulty 0 --seed 93
.\firstdawn.exe --civilization romans --difficulty 0 --seed 93 --script tests/scenarios/opening_science_report.json --report science --smoke-test --capture local/science-report.bmp
python tools/check_dos_reference.py Source_Resources --science-report local/science-report.bmp
.\firstdawn.exe --setup-screen age --smoke-test --capture local/creation-settings.bmp
.\firstdawn.exe --setup-screen discovery:pottery --smoke-test --capture local/pottery.bmp
```

The [campaign fixture](../tests/scenarios/first_research.json), [DOS comparison data](../tests/fixtures/startup_campaign.json), [model checks](../tests/startup_campaign.cpp) and [SDL replay](../tests/startup_ui.cpp) cover the playable path.
