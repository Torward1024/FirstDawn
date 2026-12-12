# Playing original DOS campaigns

Choose **Load Game** at the title screen, then select a numbered slot. FirstDawn reads the matching `CIVILn.SVE` and `CIVILn.MAP` from the mounted Civilization installation. The chooser shows the leader, tribe and year. If that slot also has a FirstDawn save, choose which campaign to open. Escape from the source choice returns to the same numbered slot. Subsequent saves use FirstDawn JSON in the configured save directory. Loading an autosave selects the fourth slot for the next manual save. The write confirmation stays open until dismissed.

A slot can also be opened directly from the project root.

```powershell
.\firstdawn.exe --resources D:\Games\Dos\Civ --dos-slot 3
.\firstdawn.exe --resources D:\Games\Dos\Civ --verify
```

The reader supports the English DOS reference with a 37,856-byte state file and a compressed 320 by 200 map page containing an 80 by 50 world. The page stores terrain, tile improvements and remembered improvements in separate planes. The SVE holds exploration bits. City and military records include specialists, stored food and shields, production, trade destinations, veteran status, reserves, transport and work orders. The import also reads the active and historical tribe identities, treasuries, trade rates, knowledge and original discovery counters, diplomatic relationships, wonders, palace sections, spacecraft and replay. The DOS slot-to-ID tables are in [dos_saves.json](../assets/data/dos_saves.json).

The original writes the map seed to disk. It does not serialize the runtime random generator. FirstDawn starts its own deterministic continuation from that seed and preserves the stream in subsequent JSON saves. The DOS format has no campaign UUID. FirstDawn derives one from the setup, leader and original geography so that checkpoints of one campaign share its Hall of Fame entry. The reader validates a candidate game before replacing the active campaign. A truncated SVE, an undecodable MAP or a city absent from its companion page produces a load error.

FirstDawn saves from before the separate DOS routing option load with the
installed route policy. The loader still checks a routing option explicitly
recorded in a save against the installed rules.

## Original comparisons

The licensed check executes the transfer dispatcher in overlay 11 and the replay dispatcher and calendar in overlay 9 of the fingerprinted executable. It supplies private save bytes at the native file I/O boundary and skips the replay drawing services. The DOS program itself decides how many bytes to consume and how to advance the replay cursor for each record.

- Ten checkpoints across two campaigns cover turns 1 through 432, 6 to 45 cities and up to 172 units. Counts include packed city reserves.
- All 81 transfers consume exactly 37,856 bytes in each slot. The native dispatcher and FirstDawn agree on the dates, order and content of all 1,234 historical events. The comparison covers owners and changes of tribe, city names and coordinates, grants, first units, wonders, government changes, war, peace, eliminations, population and the order of the standings.
- The original log can append an event with an earlier date than its predecessor. FirstDawn preserves its recorded order. A subsequent FirstDawn event follows the native prefix.
- The original per-owner planning reset restores 330 distinct settlement targets across the ten checkpoints. The importer keeps their physical order, including holes. Four native tables supply 5,120 posture, defense, attack and city-count values. Owners refresh their census in turn order.
- Each imported campaign is advanced through two rounds. Across the ten checkpoints, restoring the serialized state before each of 24 commands gives the same reply and game state as uninterrupted play. In the two recorded Earth games, saving to disk and reopening before each of seven player commands reproduces retirement and defeat, including the campaign's Hall of Fame identity.
- From each checkpoint the same Retire order reaches the ending on the same turn in the DOS menu/owner dispatcher and the FirstDawn executable. The native owner dispatcher also supplies the peace counter when control returns to the player.
- The original Load and Save choosers supply ten and four rows respectively. The comparison checks their coordinates, metadata, all five ruler titles and empty slots. The first two difficulties display Chief and Lord in the file menu.
- Twelve 320×200 DOSBox frames cover the drive and slot menus, both save borders, missing media and the complete success and failure receipts. The 1882 checkpoint returns to the map with its historical construction orders intact. Its local JSON copy still shows the leader, tribe and AD date when the slot list opens again.
- The portable test suite constructs its own state files and compressed MAP pages, including a missing city on the companion page. SDL input covers opening either source when both use the same slot.

To repeat the licensed comparison, install Unicorn and Pillow for the Python interpreter running the check and build the C++ tests first.

```powershell
python tools/check_dos_campaigns.py D:\Games\Dos\Civ build/cmake/firstdawn_dos_save_tests.exe --game .\firstdawn.exe --file-ui build/cmake/firstdawn_startup_ui_tests.exe
```

Run `python tools/check_campaign_saves.py build/cmake --resources D:/Games/Dos/Civ --full-game` for the registered scenarios and two long games. The 72 scenarios cover 326 orders and 72 final saves. Two fresh Roman campaigns reach defeat on turn 305 and calendar retirement on turn 650. All 1,001 orders produce identical state after a disk save and reload. The resident DOS code agrees on all 955 year changes and 957 retirement checks. In the longer game I turn on automatic production after founding Rome. These checks run the original calendar and retirement branches on every recorded year. They do not compare every rival move in those two games.

To replay orders from an original save, combine `--dos-slot` with `--simulate` and a command-only scenario. Fixtures may also assert the resulting game outcome. `tests/scenarios/dos_retirement.json` exercises this path.

The comparison uses temporary saves. The original checkpoints record significant events, with no per-turn input or runtime random state. I also recorded two fresh games from the title screen with the same settings and player commands in both versions.

## Recorded games from the title to an ending

The English installation identifies itself as version 475.01 at startup. In DOSBox 0.74-3 I selected VGA, mouse and keyboard, Earth, Prince, seven civilizations, the Romans and Caesar. I founded Rome on the settlers' starting square, accepted the name, left the city screen and retired after the first turn. The PowerGraph, score and Hall of Fame appeared in sequence. The DOS save records map seed 25616.

The [command replay](../tests/scenarios/earth_rome_retirement.json) starts a fresh game with these settings. It checks all seven capitals and their original owners and coordinates, zero surviving field units, one coin in the Roman treasury, retirement on turn one, one point and a rating of zero. DOS reported 10,000 Romans in 3980 BC. Its settler branch at `0x17238..0x1728E` gives the current square quality 15 on the first Earth turn before the usual founding checks. Two rivals would otherwise move on this map. In a second DOS session I selected Earth, Emperor, three civilizations and the Russians. I skipped the settlers' first turn, saved on turn one and disbanded the only unit with Shift+D. DOS showed the archaeology ending. The save records map seed 26258, one settler, no Russian cities, zero gold and the Zulu and French capitals. The [Russian command replay](../tests/scenarios/earth_russian_defeat.json) repeats the skip, disband and automatic turn transition. The two surviving cities and their owners match the original checkpoint. Complete conquest, retirement by date and spaceflight playthroughs still need paired inputs.

## Rival councils after loading

The DOS importer preserves separate national strength and troop counts, the direction of diplomatic contacts and the regional assessments used by rival councils. All 220 decisions in the ten installation slots and 80 in four industrial checkpoints agree with the resident council routine. The 1882 position occurs in both sets. Each vote runs the DOS military comparison, wonder test and government check at `0x157B3`. The save holds the last assessment for each physical slot. The owner updates it during planning. Packed city defenders contribute to strength and regional defense while the troop count excludes them. A rival can still remember contact when the human side has forgotten it. That difference survives a JSON round trip.

Pass `--recorded-turns` and `--recorded-flight` with the local directory holding the four original SVE/MAP pairs for 1882, 1883, 1884 and 1892. The extended comparison checks another 1,216 historical entries across these four checkpoints, including the shared earlier history. After replaying each of the six ending scenarios, the test reopens its final save and compares the imported portion of the history with the original dispatcher again.

## Two turns after loading 3980 BC

I loaded the Emperor Russian save in DOSBox and recorded the current turn and both following turns. In 3960 BC the Mongol settler at (47, 23) founded Samarkand. In 3940 BC the town held two food and two shields. Athens produced a militia, ordered it to fortify and started another militia. The original ordered settlement list distinguishes an unused slot from a cleared entry with a previous weight. The insertion check covers both cases and an existing destination.

The comparison reads the DOS saves and checks every physical city and field unit, worked tile, production choice, stored food and shields, all seven treasuries and research balances, population, ranks and graph samples. Imported games retain signed military counts, including negative residuals. At the end of an owner's economy phase the original limits its treasury to 30,000. Set `dos_turn_treasury` to `null` in `assets/data/limits.json` to remove that ceiling from imported games. New FirstDawn campaigns use the independent `money` limit, which defaults to unlimited.

## Russian industrial turns

I loaded the 1882 AD Russian Republic and recorded the next two turns in DOSBox. Sevastopol completed a spaceship component in 1883. Its nine science produced 22 points with the Chieftain and SETI bonuses. The city report deferred the discovery test at 921 accumulated points. The following city, Tacubaya, awarded Future Technology 9. Research toward Future Technology 10 ended the turn at 18. The treasury held 1,907 gold. In 1884 the balances were 305 science and 1,900 gold. A new citizen in Mitxcoac worked (59, 15), leaving 66 food in storage.

Starting from 1882 the licensed test checks both years, all seven ranks, the treasury, repeatable research and the population, food and local trade of all 17 Russian cities. From each original checkpoint the following year's population and food stocks also match in all 45 cities. A rival city in disorder keeps its previous specialist quota and can reserve an additional entertainer after assigning its food workers. To check the second harvest independently, pass `--recorded-turns` and a private directory containing the 1882 and 1883 SVE/MAP pairs. Repeating 1883 in DOS recorded eleven different unit records while all 45 city records stayed identical. The 1883 comparison also covers all seven treasury balances and local trade in every city. Rivals pay no building maintenance. A city that began the round in disorder can spend two gold per missing shield, buying at most one eighth of its treasury in shields. Six native cases exercise that purchase. The original overseas planning check requires Map Making.

In both DOS recordings the same Aztec armor moved from (51, 16) to (54, 16). The classic route reproduces that move and leaves Tacubaya with 38 shields. Improved routing takes the tank through (54, 17) and leaves 37. Imported games select classic rival routes by default. The JSON setting `movement.dos_improved_rival_routes` opts into the improved routes for those games. All 45 shield stocks match when each industrial year is replayed from its DOS checkpoint. Some FirstDawn rival movements and build choices still differ from the recorded orders.

## The 1884 Russian spaceflight

I launched the Russian ship in DOSBox in 1884. The dock reported 10,000 colonists, 100% life support, zero energy, 7,600 tons, 100% fuel, a 9.2-year flight and a 0% success estimate. I stationed the Odessa settlers, left the city orders in place, declined audiences and chose the next Future Technology when prompted. The Moscow newspaper announced the arrival on January 1, 1893. The score screen showed 278 citizen points, 400 wonder points and a total of 733, with a 14% rating.

FirstDawn reaches the same space victory on turn 443. The DOS replay records the Aztecs taking Tacubaya in 1888. The 1884 save has fortified Russian riflemen in the walled river city. In 1892 a veteran Aztec tank from Iztapam holds it. The save format does not record the individual battle rolls.

The 1884 Russian launch reaches Alpha Centauri in 1893. All four events in 1886 match the DOS log in order, including both peace agreements, the Aztec Republic and the founding of Mecca. The Chinese government and the Aztec capture still diverge. The default continuation finishes at 737 points and 14%. Starting at the 1892 checkpoint reproduces the recorded 733 points and 14%. DOS records a Chinese switch to the Republic on turn 435 and the capture of Tacubaya on turn 438. With the stored map seed the Chinese retain the monarchy, the riflemen hold Tacubaya and the Aztecs take Mitxcoac on turn 441. Run the licensed comparison with `--strict-flight` to require an exact event list and score breakdown. The default check prints each difference and requires the same 1886 decisions, winner and arrival turn.

I compared three combat inputs from those FirstDawn runs with the resident combat code in CIV.EXE. It gave the veteran tank 60 attack and the riflemen 180 defense. All three outcomes agreed, including a successful assault. The licensed check runs the original combat code and its own random generator against the units and city improvements from the two saves. Starting from the original 1892 save reproduces the 733 points and 14% rating. Pass `--recorded-flight` with the private directory holding the 1884 and 1892 save pairs and `--game` with the built executable to repeat both checks. The runner identifies the checkpoints by the SVE and MAP digests.

The first differing cabinet decision precedes the assault. The DOS history
records a Chinese Republic on turn 435. China retains Monarchy in the
FirstDawn continuation. Both games record an Aztec Republic on turn 436.
China makes peace with Germany and Mongolia on turn 436 in DOS and on turn
440 in FirstDawn.

## Ending checks with controlled starting positions

I changed the human player and player mask in a copy of the 1892 save and cleared the previous ruler's research selection. I loaded the result as Montezuma in DOSBox, declined the Russian audience and ended the turn. The Tenochtitlan newspaper reported the Russian landing on January 1, 1893. The Aztecs finished with 71 citizen points, 20 for the Colossus and 55 for Future Technology. The Hall of Fame recorded 146 points and a 2% rating.

I also changed the turn and year of the first Russian Emperor checkpoint to turn 569 in 2019. The original ended the dynasty in 2020. One citizen and one peace turn earned four points and a 0% rating. After I chose to keep playing, a save from that same year contained two peace turns and the flag for a score already entered in the Hall of Fame. The SVE file does not store the earlier score breakdown. The licensed checks rebuild the controlled inputs from temporary copies and verify their hashes.

The licensed runner also reconstructs the two last-capital positions from the
3980 BC Russian save pair. It checks the SHA-256 of each input before issuing
the same move into Babylon and choosing Alphabet. In 1901 the original either
handed the militia back to the player or announced victory at 1,198 points and
119%, according to bit zero of the living-player mask. [Conquest comparison](CONQUEST.md#capture-of-babylon-in-1900)

The licensed runner also writes a FirstDawn save before each order, opens it
in a fresh game, and compares the complete state after the order with the
uninterrupted run. All 27 orders in these six scenarios match, including the
research and audience interruptions during the flight, the choice of Alphabet
after occupying Babylon and the choice at the calendar limit. The final save
of each scenario reopens with the same outcome and Hall of Fame identity.

## A late-game retirement

In a separate DOSBox session I loaded the Russian Republic in 1882 AD, opened F9, saved it again without advancing the turn and then retired. The original save held one peaceful turn. The new save held two, both on turn 432. The score report showed 285 citizen points, 400 wonder points and a total of 731. The final historical ranking showed 14%. The reference includes the complete 320 by 200 score screen. Only the checksums and observed values are stored in Git.

In 1170 AD the Russian monarchy on Emperor retired with 366 points and a 36% rating. The six advisors, the military losses sheet and F9 each match the complete DOSBox frame. The military report uses the saved signed field tallies. On resuming this position, a veteran Musketeer finishes fortifying and a second defender enters the city reserve. The original field tally falls from six to five with both defenders still present in the city. The loader also restores the nine defenders already packed at this checkpoint. Activating a reserve returns it to the field tally.

## Installation coverage

The reference installation has 157 resources named by the active bindings, including the device drivers and scene palettes. The gallery also decodes four more images. `SPRITES.PIC` is the packed sprite sheet. `KINK00.PIC`, `KINK03.PIC` and `SLAG2.PIC` are additional pictures supplied with this installation. `INTRO.TXT` and `INTRO3.TXT` contain DOS text-mode setup banners. The verifier checks the twelve keyed notices in `ERROR.TXT`, all 106 pictures, ten saved map pages, 38 palettes and nine font sets. Roland comparisons stop at the timed MIDI/SysEx output of `RSOUND.CVL`.


## Paginated advisors

The optional `--advisors build/cmake/firstdawn_information_tests.exe` check uses a private variant of slot 3. Six cities change hands, incompatible foreign garrisons are removed and five embassies are opened before loading. The 23-city position exercises two city lists, two attitude surveys, two trade reports, all three wonder pages, the intelligence overview, two dossiers and the return to the overview. All 13 RGB digests come from Civilization 475.01 in DOSBox. The advisor uses the troop census of each civilization's last planning phase. On turn 432 the loaded human diplomacy phase also drops stale contacts while preserving embassies. In crowded cities the original counts the output of the first eight specialists. Later citizens display as tax collectors. The JSON economy setting `productive_specialist_slots` selects this threshold, with zero enabling unlimited production.
