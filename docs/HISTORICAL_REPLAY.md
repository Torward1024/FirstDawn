# Historical replay

Open **Game → View Replay** to watch the current campaign. Conquest and the
first final-year decision also offer a replay before the historical comparison
and Hall of Fame. Voluntary retirement goes directly to the scoring sequence.

| Choice | In the game |
| --- | --- |
| No replay | Return to the campaign or continue the ending. |
| Quick Replay | Follow the changing territory, pausing on city events. |
| Complete Replay | Read each dated event as it happens on the map. |
| Write Replay to Disk | Write `replay.txt` in the active save directory and continue. |

Use the arrow keys and Enter, or click a row. Escape returns from playback to
the chooser. After the last event the chooser opens again. The report begins
with a map of the current world. An asterisk marks a surviving city and a plus
marks a former city site. Dots mark land and spaces mark ocean. The chronology
below the map includes the periodic power standings.

### Campaign records

FirstDawn records founding, occupation and destruction for both the player and
rivals. It retains the name, civilization and colour slot at the time of each
event. A capital split updates territory. The journal also records first
discoveries, the first city production of each unit type, wonders, adopted
governments, signed treaties and civilization losses. Every 50 completed turns
it records the player's census and available standings. Previously saved games
and supplied positions begin with the cities present at their starting date.
The replay labels that baseline. The dates of earlier events are unknown.

Save/load preserves the journal and the set of unit types already produced.
Replay dates use the original replay calendar, which differs from the campaign
calendar. For example, turn 250 displays as 1000 AD and turn 400 as 1850 AD.
FirstDawn stores exact turn counters and supports the configured world size.
The DOS writer stops before its buffer reaches 4,096 bytes.

### Comparison with the DOS executable

The root writer at `0AACF..0AB76` packs the turn and event type. Root
`02C18..02C29` calls the PowerGraph and skips the replay when the termination
flag is 2. Root `1CAAE..1CAC5` conditionally appends View Replay after Quit.
FirstDawn enables this menu entry by default. Its visibility, timing, calendar
and palette are configurable in `assets/data/game.json`.

Overlay 09 dispatches records at `0247..025C`, converts dates at
`097C..09DB`, maintains and colours city territory at `09DC..0C2F` and
writes the text map at `0C30..0D5C`. The nearest city wins a distance tie by
its replay slot. Its continent must match the tile. Removing a city frees its
slot for a later founding.

The synthetic fixture compares 19 dates and 105 territory samples from the
owned executable, including a coastline, equidistant cities, capture,
destruction and slot reuse. Terrain, continent lookup and pixel writes were
adapted for the comparison. Separate game and SDL checks cover recording,
save migration, both playback speeds, export and ending navigation.
[Fixture](../tests/fixtures/historical_replay.json)

The [PowerGraph and score](CAMPAIGN_REPORTS.md) surround replay at scored endings.
Exact DOS playback timing, artwork and a whole-campaign screen comparison
remain open. Events from unfinished gameplay systems
include formal declarations of war and spaceflight. [Roadmap](ROADMAP.md)
