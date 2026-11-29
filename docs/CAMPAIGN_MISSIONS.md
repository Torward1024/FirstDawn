# Field orders, foreign missions and the DOS reference

The 0.76 diplomatic campaign covers all fifteen diplomacy, espionage and trade contracts. The current mission rules, original screen behavior and comparison procedures are in [Diplomacy](DIPLOMACY.md).

## Reproduce the reference

I use an English DOS Civilization installation whose startup screen displays version 475.01. The supported CIV.EXE has SHA-256 `68c4ef132963b066fbeb42314047856ff8f9792a5fde2bdbc05bb23a0ec54970`. The canonical 474.01 executable has a different digest. ASOUND.CVL, MGRAPHIC.EXE and MISC.EXE match the 474.01 build manifest byte for byte. The executable fingerprint identifies the precise local variant. [474.01 manifest](https://github.com/sjmelia/civd/blob/edb32b495af4acc47c8a9ac4e93b74871f8ab70f/civ.sha256)

In DOSBox, load slot 1 from the reference installation. Open Tenochtitlan at (66,20), choose HAPPY at logical coordinates (145,110), move the pointer outside the panel and capture the native 320×200 image. Use the VGA display and 20,000 emulated cycles. The saved city occupies slot 5 and has size 13 on turn 267 in 1170 AD at Emperor difficulty. The comparison covers two fixed regions to exclude the cursor and palette animation. The repository stores coordinates, facts and SHA-256 digests. Original files and screen captures stay in the local installation.

```powershell
python tools/check_dos_reference.py Source_Resources
python tools/check_dos_reference.py Source_Resources --slot-files local/research/city-reference/game --capture local/research/city-reference/captures/civ_002.png
```

The first command checks the executable, three companion fingerprints and the five sound-driver headers. The second also checks the paired SVE/MAP, decodes the city record and compares the RGB pixels. The slot and screen checks require this specific saved game. Only the image comparison requires Pillow. CI exercises the record and driver readers with synthetic data.

## Play

- Press **H** in a friendly city to change the selected unit's home. The unit keeps its remaining movement. **Shift+D** or **Orders → Disband** removes the unit. The map order gives the city zero shields.
- An ordinary land unit cannot move directly between two controlled, empty land squares. The foreign stacks controlling the two squares can differ. Cities and occupied destinations have their own entry rules. The first stack encountered during a human control check becomes known. Diplomats and caravans can cross. The map wraps at the longitudinal seam.
- Exploring a village can grant gold, knowledge, a mercenary or a new settlement, or reveal raiders. The outcome depends on the turn, nearby cities and the site's fertility. Nearby raiders take their own turn. A captured barbarian leader pays ransom.
- Move a caravan into a foreign city to deliver it. For an eligible domestic city the action menu offers delivery. A friendly city building a wonder also accepts the caravan's shield cost. Repeat deliveries pay gold and research. The home city can keep three recurring trade routes and shows its partners and income on INFO.
- Move a diplomat towards a foreign city to establish an embassy, see the city, take an advance, sabotage production, incite a revolt or request an audience. Move towards an isolated foreign unit to see its price. An embassy opens a dossier under **Advisors**. Investigation gives read-only access to the foreign city. The mission menu shows the price before a paid operation.
- A nuclear unit can attack a hostile stack or city. The blast affects the central tile and its eight neighbors, including friendly units. SDI protects units on its city square. Cities retain their buildings and lose half their population, rounded down. Fallout can pollute surrounding land.
- Sustained pollution can produce a climate warning and a warming event. Coastal terrain can become swamp or jungle. Drought changes selected inland squares. Climate pressure, previous warming events, trade partners, embassies and technology theft survive a save and reload.
- **Civilopedia** opens the subject index. Text and illustrations come from the player's DOS files. **?** opens help for the current map, city or map-configuration screen. **Game → Options** controls automatic saves, end-turn confirmation, movement presentation, Civilopedia text and map scale. AutoSave uses slots 4 through 9 in rotation every 50 turns. **Load** offers the manual save and available automatic saves.

## Original comparisons

The original's movement loop in CONTROL and its neighbor scan in UNITS distinguish a refused move from a probe that reveals a stack. The same control gate runs before caravan and diplomat interactions. The order tests cover crossing the seam, joining friendly occupants, movement after changing home and city shields after disband.

The original caravan calculation in CAPTURE credits the delivering owner and records a partner in the home city's list. The route income affects the city's ordinary trade allocation. The mission tests exercise delivery through movement, repeated delivery, wonder funding, a refused second embassy or theft, individual bribery, a size-one city revolt and save restoration.

The climate and fallout routines are in TURN, WORLDGEN, BATTLE and CITYMGT. The model tests exercise the warming threshold, a coastal forest, inland drought and an SDI city struck across the map seam. The native sound-driver header uses a DOS load image, a 20-byte label and an indexed function table. Two drivers share their label. Music decoding, device output and original event-to-sound comparisons require additional evidence.

The generated [parity inventory](PARITY_STATUS.md) tracks the remaining acceptance criteria for each rule and screen.

## November 26 backlog checkpoint

This historical table records the 0.68 checkpoint. Use the [current inventory](PARITY_STATUS.md) for present-day status. The [0.71 comparison index](CLASSIC_RULES.md) covers the later verification of control, climate and individual missions.

Of the 31 missing and three unresearched requirements in 0.67.0, two now
meet their acceptance criteria, 26 have implementations or research with open
comparisons, and six still lack their playable or validation path.

| Status | Requirements from that group | Evidence or remaining work |
| --- | --- | --- |
| Verified | `reference-build`, `orders-home-disband` | Pinned DOS files and save/screen trace. Field orders compared with the DOS command handler. |
| Partial | `screen-creation`, `screen-discovery` | Skippable creation narrative and discovery articles. Compare transitions and the full screens. |
| Partial | `huts`, `barbarians`, `screen-events`, `zone-of-control`, `nuclear` | Five village outcomes, land raiders, movement control and nuclear damage. Compare DOS encounters, uprisings, blast order and presentation. |
| Partial | `embassy`, `investigate`, `sabotage`, `steal-tech`, `bribe`, `incite`, `caravan-trade`, `caravan-wonder`, `screen-diplomat`, `screen-caravan`, `screen-intelligence` | Playable missions, city routes and dossiers. Compare original eligibility, random draws, political consequences and modal screens. |
| Partial | `global-warming`, `world-events`, `screen-wonder`, `screen-global-events` | Warming, fallout and announcements. Remaining disasters, event timing, artwork and transitions need comparisons. |
| Partial | `screen-civilopedia`, `screen-help`, `screen-options`, `audio-formats` | Native articles, context help, saved preferences and driver headers. Compare individual pages and options, and decode the audio streams. |
| Missing | `spaceship-assembly`, `spaceship-launch`, `screen-spaceship`, `audio-playback`, `original-saves`, `full-games` | Playable space campaign, sound output, importing a playable DOS save and full-length reference runs. |
