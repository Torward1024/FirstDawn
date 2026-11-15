# PowerGraph and civilization score

Open **World → Civilization Score** or **World → PowerGraph** during a campaign.
Click World or press F11 to open the menu. The arrow keys select a report.
Enter, Space, Escape or a left click returns to play. F5 saves and F9 loads
while either report is open. Reading a report preserves the budget and turn.

At voluntary retirement the graph leads straight to the score. At conquest
and the final year, dismiss the graph to reach the replay choices. Skipping or
exporting the replay leads to the score, followed by historical comparison
and the Hall of Fame when the result qualifies. After continuing past the
deadline the live score report displays **Scoring Completed**.

## Reading the graph

Each colour follows a physical civilization slot, including a successor that
inherits the slot. Starting slots remain in the legend after elimination.
Additional active slots can also appear. On each ordinary power census, DOS
divides the slot's strength by eight and clamps the result to one byte.
Turns 0–3 update the same point. Turn 4 starts the next point and makes the
previous one visible. Empty and inactive slots contribute zero to a census.
[Power calculation](POWER_AND_CIVIL_WAR.md)

The stock graph retains 150 four-turn intervals and shows all of them at turn
600. Later turns leave these observations intact. The high point among the
visible curves sets the vertical scale, with a minimum of 50. Grid lines mark
50 turns and dates mark 100. Mods can change the interval, sample count and
strength divisor in the `power_standings.graph` section of `assets/data/rules.json`.
Those settings affect the chart's recording span. The campaign clock is independent.

Saves retain the current interval as well as completed ones. An older save or
a scenario starting in mid-campaign begins collecting at its next census.
The unused part of the timeline remains blank. A gap also separates two
observations if an extended census exceeded the supported numeric range.

## Reading the score

The native-size report shows the government, people, leader and date. It
groups citizen portraits by city and scored mood, then displays owned wonders
in catalog order. Applicable ship, pollution, peace and future-tech amounts
precede the total. In conquest the total and its bar use the conquest award.
An extended population can exceed the drawable area. An ellipsis marks
undisplayed figures and the total includes every scored citizen.
[Scoring rules](CIVILIZATION_SCORE.md)

To inspect the 147-point Rome position with your installed artwork, run

```powershell
.\firstdawn.exe --script tests/scenarios/civilization_score.json --report score
```

## DOS comparisons

Root `031AA..03204` overwrites the active interval below turn 600.
Overlay 0C (hex) at `0567..07F6` reads the same segment. It draws the grid,
legend, title and slot-ordered line segments from a 320 by 200 canvas. The
first known interval starts from the baseline when interval zero is present.
Dates use the second DOS font set. The legend, title and score report use the
first set. The VGA line routine in `MGRAPHIC.EXE` starts at the upper endpoint.
On a half-pixel tie it advances along the shorter axis. The fixture includes
22 raster comparisons across slopes and directions.
Root `02C18..02C6E` orders the reports, replay, comparison and standings.
The World menu dispatches the score at root `1D159..1D16A`. DOS labels it
F9. FirstDawn retains its existing F9 quickload binding.

Overlay 0E builds the report header. Overlay 14 at `0C98..13A3` counts and
draws the scored population, lays out wonders in two columns, tightens row
spacing for large empires and fills the bottom bar up to 250 pixels at one
pixel per four points. The numeric fixture covers 12 writes, 11 complete
curve/axis comparisons and five score layouts, including 510 citizens and
all 21 wonders. The DOS runs use synthetic state with supplied city moods.
The playable Rome scenario exercises the city's own calculation and matches
the DOS total of 147. Its headings, labels, modifiers, background and score
bar match the VGA reference at every pixel outside the citizen and wonder
artwork rectangles. The remaining score artwork, ending illustrations, palace
awards and playable spaceflight are still open. A separate 120-turn,
three-civilization graph comparison used the
same observations and labels in both renderers. The FirstDawn frame matched
all 64,000 pixels drawn with the original VGA font and line routines.
[Reference cases](../tests/fixtures/campaign_reports.json)
