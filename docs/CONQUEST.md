# World conquest

From the repository root, run the following command with the stock rules.

```powershell
.\firstdawn.exe --script tests/scenarios/conquest.json
```

The scenario opens with five defeated rivals. Move the selected militia east
into Delhi and choose Writing. The left and right bracket keys save and load at the advance prompt
and on the result screen. The last order is on turn 401 in 1800 AD. The result
appears on turn 402 in 1802 AD with **1,296 points**. New Game, Load and Exit
are available. Further orders and automatic turns are disabled.

## Eligibility and total

The loss callback tests the surviving civilizations after resolving the occupied
city, its technology, civil war and replacement. A replacement settler keeps the
campaign running. A successor in a reused slot has its own elimination history.
Starvation of the last rival city can also end the campaign. Starting alone
does not generate a victory.

The stock total is `max(0, 1500 + 100 × starting opponents − 2 × completed turns)`.
The starting competition setting includes the human. With seven civilizations the
score uses six opponents even if some failed placement. Conquest replaces the
normal score. A mod can change the three coefficients or disable this ending in
`rules.json` under `conquest_victory`. Arithmetic supports extended campaigns.
At a configured turn ceiling the displayed clock stays at its limit and the
score still uses the closing round.

## Persistence

A schema-3 result stores `{"kind":"conquest","turn":"402"}` in `outcome`.
Restore validates the recorded permanent losses against the current generations,
the turn and the absence of a pending meeting or occupation choice. The total
uses the turn of the last permanent loss and the saved rules. A completed legacy
game that continued beyond victory retains its saved clock and earns the score
for its original conquest. A legacy save from the winning order completes the
clock transition once. A new game clears the result.

## DOS comparison

| Routine | Observed behavior |
| --- | --- |
| Overlay `05:0190..01BE` | The new-game selection sets the opponent count at `E214` and initializes active slots. |
| Overlay `05:0CB5..0D0D` | Refused replacement removes the lost slot. When only the human and barbarian bits remain, both ending flags are set. |
| Root `025BA..02612`, `026DF..0275B` | Conquest continues through the owner dispatcher and increments the turn and calendar. |
| Root `02A8A..02C0C` | The conquest branch selects the planetary victory message and skips the continue-playing choice. |
| Overlay `14:1215..1243`, `14:12B0`, `14:1358` | The conquest formula replaces the accumulated total, clamps it at zero and returns it as the score. |

The public fixture contains sixteen active-mask results and 27 clock, ending and
score cases from the DOS routines on synthetic inputs. Gate rows record human
slot, lost slot, masks before and after, game-over flag and conquest flag. Score
rows record order turn and year, selected opponent count, closing turn and year,
and total. The model tests exercise occupation, battle razing, starvation and a
civil-war successor that outlives its parent. Save/reload and post-victory input
run through SDL. The conquest newspaper leads to the ruler gallery, the score and the replay. [Campaign endings](SPACEFLIGHT.md)
Since 0.49 the conquest total also has a difficulty rating. A victory in
extended play displays the previously recorded final-year result.
[Civilization score](CIVILIZATION_SCORE.md) · [Hall of Fame](HALL_OF_FAME.md)

## Capture of Babylon in 1900

I replayed two copies of the same Russian position on Emperor in Civilization
475.01. Russia and Babylon were the only surviving civilizations. In both runs
the militia captured Babylon, took Alphabet and left one citizen. The original
removed Babylon from the roster and advanced the calendar to 1901.

The positions differ by one bit in the SVE active-player mask. With bit zero
set, the newspaper announced world conquest and the score was 1,198 with a
119% rating. With the bit clear, the militia received its next order and the
game could be saved with six Russian cities. The original compares the entire
remaining mask with the human bit plus bit zero. The number of barbarian units
on the map does not enter that comparison. Both Earth campaigns recorded from
the title have bit zero set on turn one. The seven-civilization Roman save has
mask 255 and the three-civilization Russian save has mask 15. DOS imports
preserve the bit through FirstDawn saves. Earlier FirstDawn saves use the
original new-game default.
Both commands and their results run in the [licensed campaign comparison](DOS_CAMPAIGNS.md).
