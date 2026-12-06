# DOS graphics, controls and sound

FirstDawn compares the English VGA release of Civilization with the SDL game. The reference executable has SHA-256 `68c4ef132963b066fbeb42314047856ff8f9792a5fde2bdbc05bb23a0ec54970`. The comparison fixtures contain numeric observations. Images, original programs, audio recordings and captures stay in the local installation. [Reference fingerprints](../tests/fixtures/dos_reference.json)

## Map, cities and text

| Subject | Original comparison |
| --- | --- |
| Terrain | The DOS tile routine and eight-neighbor coastline builder supplied 4,048 RGB tile samples. They cover all twelve terrains, both river bends, coastal quadrants and river mouths, specials, improvements, huts and 256 directional road masks with three rail overlays. The map and city radius use the same renderer. New saves retain the alternative river geometry. |
| Units and cities | The DOS renderer supplied 1,384 unit samples for all 28 types across eight color slots, including barbarians. The comparison covers sentry shading, fortification and order letters. Another 384 samples cover six city sizes, thin garrison frames, city walls and disorder in each color. |
| Fonts | The VGA driver's glyphs and advances match all 864 printable slots across nine font sets. A string clipped at five widths also matches in each font. The Civilopedia uses measured line widths. The licensed catalog test exercises 173 entries, 161 narratives and eighteen help topics. |
| Resource palettes | An independent reader compares the dimensions, index plane and RGB pixels of all 106 PIC files and ten CIVIL*.MAP files. The MAP files hold saved terrain and state planes. The resource check also reads 38 palettes. |
| Animation | Comparisons cover the selected-unit blink, seventeen movement positions, battle and blast frames, animated audiences, construction reveals, the flashing CHANGE control, colony and archaeology captions. The ship display starts twenty stars from the campaign RNG. The DOS star coordinates and RNG state match through 512 updates, including wraparound. The VGA dissolve visits the original 64,000 pixel addresses. Its wall time depends on the DOS display's retrace and CPU calibration. |

Ten complete title frames match the DOS scroll, credit text, active palette cycles and logo reveal. Overlay 2 selects the palette from LOGO.PIC for both panorama pages. The VGA interrupt rotates its entries every fourteen ticks. The same driver limits each cycle to sixteen colors and stores its delay in a byte. These details also affect the creation sequence and the colony display.

Twenty-five complete conquest frames cover the calm portrait, the shocked portrait and three stages of the dissolve for each of five defeated rivals. Overlay 9 combines eighty colors from the current ruler with the SLAM1 palette and keeps previously defeated rulers on the screen. The comparison uses the campaign history from the conquest scenario and the original font driver's two-line caption.

Five complete palace layouts match overlay 17 from the initial building through the third garden upgrades on both sides. The comparisons also cover nineteen architectural previews, five reward announcements and four section selection screens. The native window routine uses the palace palette for the patterned paper. The award opens on the original background. Numbered wings and lettered gardens accept the DOS keys and mouse regions. The three architectural previews use the original castle sheets. A finished extension appears through the VGA dissolve. Saving during the style prompt resumes that choice, and loading the finished award preserves the selected style.

The complete Roman dock frame matches all 64,000 pixels with its DOCKER.PIC palette, mounted hardware, warning, launch control and stars. Other full-frame comparisons include Moscow INFO, MAP, VIEW and its completed Granary, the three Civilopedia indexes, the Rome score, PowerGraph and the opening archaeology caption. The archive check covers the source pictures used to compose scenes. The court comparisons include 196 composed backgrounds and eighteen complete German and Babylonian speech or selection screens. Two Babylonian audiences follow a rival turn through a request for military aid or a joint war. Overlay 6 and the resident exchange routine provide the greeting text, target list, outgoing advance and descending list of discoveries. Accepting an exchange shows what the ruler takes. Acknowledging that notice grants the outgoing advance. The payment and the remaining choice survive a save. The DOS animation routine supplies 44 successive greeting frames and the ten-interrupt wait between them. Receiving the emissary in SDL also reproduces each of the four full opening speeches. The input replay holds the animation clock steady for comparisons, and the animation test advances it independently across every frame boundary. FirstDawn uses the campaign random stream for the opening speech. A save inside the audience preserves the chosen wording and selected response. SDL replays follow the treaty through signature, the request to attack a third party, and the exchange through the compulsory choice of a discovery. The VGA text driver paints into a glyph's spacing column only at the end of a string. Highlighting an answer preserves descenders from the line above it. The Alphabet exchange now matches both discovery pages and the return to the peace proposal in the court palette. All six primary advisor frames, military losses and the score match DOSBox at 1170 AD on Emperor. The comparison covers the modern monarchy's cabinet palette, the signed field census and the spacing of the citizen groups. A separate 1882 AD score frame on Chieftain matches all twenty wonder icons and the total at the bottom of the screen. A local 23-city variant of the 1882 checkpoint matches both pages of F1, F4 and F5, all three F7 pages, the F3 overview, the Babylonian and German dossiers and the return to F3. The overview reference combines two unoccluded regions of the same DOS frame with the mouse at different positions. [City screens](CITY_SCREEN.md) · [Information reports](INFORMATION_REPORTS.md) · [Spaceflight](SPACEFLIGHT.md)

## Controls, display and translation

The eight DOS switches are Instant Advice, AutoSave, End of Turn, Animations, Sound, Enemy Moves, Civilopedia Text and Palace. Each checked row uses the original caret glyph. Instant Advice follows the difficulty until explicitly changed. A saved scale or volume takes effect at the next launch. The Map Scale control offers 1× through 8×. At a fixed scale, a larger window shows more map squares. The city and report canvases keep their original proportions.

On the campaign map, T temporarily shows bare terrain. A Num Lock keypad direction pans four squares. Alt+V toggles sound, Alt+H opens both command sheets, Alt+M restores the pointer and Alt+R randomizes leadership traits across the two original tribe banks. With `--keyboard-only`, Tab enters map inspection, the direction keys move the cursor, Enter inspects its tile and Escape or Tab leaves it. Held movement ends when the active unit or turn changes. Resize checks exercise real SDL pointer coordinates for the minimap, map, sidebar and city at all eight scales.

Catalogues can override the Civilopedia narrative, facts, command notes and campaign story text. If a translation omits a passage, the game uses the configured language fallback and then the locally installed DOS text. [Catalogue keys and font mappings](LOCALIZATION.md)

## Original audio

| DOS choice | What runs locally |
| --- | --- |
| IBM PC speaker | The game reads ISOUND.CVL directly. All 48 command/variation traces match the native PIT divisors and durations, including silence during world creation. |
| AdLib | The original ASOUND.CVL sends register writes to the YM3812. The importer saves the commands and waits in VGM and can build a local WAV bank. |
| Tandy | The original TSOUND.CVL drives the NCR PSG. The importer includes the separate fifth sequencer voice used by interludes and percussion. |
| Roland MT-32 | All 49 sequences from RSOUND.CVL are compared at the MIDI output, including timing, instrument SysEx and repeat points. A compatible synthesizer or an optional local renderer supplies the external instrument timbre. |
| No sound | NSOUND.CVL produces no device events. Clearing the Sound option stops the active game voice. |

The optional importer exports 49 sequences per board, including the seven positions in the audience phrase cycle and the alternating celebration-ending tunes. Roland repeats one phrase in the seven-position cycle. It records the source clock, finite endings and repeat points for sustained music. Long recordings use consecutive PCM files small enough for the resource loader. Playback and loop points span those file boundaries. The SDL adapter plays a single voice, resumes the background score after a board interlude and applies the saved volume. Licensed output checks capture actual PCM from the SDL mixer for the IBM speaker, AdLib and Tandy and check the transition to silence.

Mounting a private sound bank only requires the game and the bank. To build one, use Python 3.9 or later with Unicorn and the appropriate command-line renderer. The importer accepts the supported driver hashes and writes outside the installed game. The following PowerShell commands build an AdLib bank and start the game with it.

```powershell
python tools/import_dos_audio.py --resources D:\Games\Dos\Civ --device adlib --out local/dos-audio/adlib --renderer vgm2wav
.\firstdawn.exe --resources D:\Games\Dos\Civ --mod local/dos-audio/adlib
```

Use device `tandy` with the same VGM renderer. For device `roland`, omit the renderer to export MIDI or supply `--renderer mt32emu-smf2wav --rom-dir <your-ROM-directory>` to render a private bank. [libvgm](https://github.com/ValleyBell/libvgm) · [Munt](https://github.com/munt/munt)

## Reproduce the comparisons

Run these from the repository root after the Windows test build. The ordinary suite uses redistributable fixtures. The additional commands below use the installed DOS data and the private banks built above. Supply a DOS timer tick to capture a specific title or conquest frame.

```powershell
.\build.ps1 -Test -Offline
.\build.ps1 -Release -Offline
.\firstdawn.exe --resources D:\Games\Dos\Civ --verify
.\firstdawn.exe --smoke-test --setup-screen intro --frame-tick 3511 --capture build\intro.bmp
.\firstdawn.exe --smoke-test --seed 1 --script tests/scenarios/conquest.json --report conquerors --frame-tick 363 --capture build\tribute.bmp
.\build\cmake\firstdawn_presentation_tests.exe D:\Games\Dos\Civ
.\build\cmake\firstdawn_presentation_tests.exe --audio D:\Games\Dos\Civ build\adlib.raw local\dos-audio\adlib
.\build\cmake\firstdawn_information_tests.exe --licensed-ui
.\build\cmake\firstdawn_turn_news_ui_tests.exe D:\Games\Dos\Civ
python tests/dos_audio.py D:\Games\Dos\Civ local/dos-audio/adlib local/dos-audio/tandy local/dos-audio/roland
```

The presentation test compares the software SDL renderer against the numeric fingerprints. The audio test parses the emitted messages, timing and file structure and verifies each complete bank digest. [Rendering observations](../tests/fixtures/presentation.json) · [SDL comparisons](../tests/presentation.cpp) · [Audio comparisons](../tests/dos_audio.py)
