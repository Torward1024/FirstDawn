# Hall of Fame and historical rankings

Choose **Hall of Fame** from the main menu to see earlier campaigns. A scored
retirement, conquest or first calendar deadline adds the current result. A
key or left click advances from the historical comparison to the leaderboard
and then to the ending. At the deadline the choice to continue follows these
screens. The left and right bracket keys remain available during the ending.

To play the Rome example with a separate scoreboard, run
`firstdawn.exe --script tests/scenarios/civilization_score.json --save-dir build/rome-demo`.
Rome's 147 points on Chieftain give a 2% rating and the comparison with Emperor
Nero. To revisit that table after restarting, run
`firstdawn.exe --setup-screen hall_of_fame --save-dir build/rome-demo`.

## The six places

The DOS writer compares points multiplied by difficulty weights of 2, 3, 4,
5 and 6. A new entry follows all equal entries it encounters in the first five
places. If it cannot beat any of those five, it replaces place six regardless
of the score there. The normal view shows places one through five. When the
current result takes sixth, the postgame view shows one through four and six,
with the new result outlined. A zero-point entry appears as a dash.

**Clear** (C or the on-screen control) is available only on the postgame
leaderboard. It clears the standings and inserts the current result in first
place. Opening the table from the main menu only reads the standings.

The displayed percentage uses the [civilization rating](CIVILIZATION_SCORE.md).
For a positive score, historical figure number `i` (1 through 20) qualifies
when the rating exceeds `floor(i*i/3)`. The game shows the highest qualifying
figure and those below it. A positive score with a rating of 0% skips the comparison. At exactly
zero points the caller uses half the palace award count, rounded down, to
select a figure. Saves and scenarios accept `palace_awards`. Palace awards from the campaign supply this count. Difficulty weights
and the twenty rating thresholds are in `assets/data/game.json`.

## Records and comparisons

FirstDawn reads the six 46-byte records in an available DOS `FAME.DTA`,
including DOS-encoded names, the ending year and population. The first new
result captures those standings in the configured save directory. Each new
result there records the leader, people, difficulty, year, population, score,
rating and placement. FirstDawn leaves the original resource read-only.
An installation without DOS standings starts with an empty table.

Disk saves identify the campaign independently of its simulation seed.
Reloading a scored game, including after eviction or clearing the table,
preserves its single entry. Separate campaigns with the same seed can both
qualify. Independent game instances publish whole records in order, and
an interrupted write leaves the previous standings readable. Loading a
pre-0.50 save uses its saved state as its identity. A previously continued
campaign cannot reconstruct an entry from a later world state.

Root `2C4B..2C72` calls the historical comparison, reader, insertion and
writer before the final-year choice. Overlay 03 reads and writes 276 bytes
at `002B..00D6`, selects visible rows at `0145..01D1`, inserts and clears at
`0513..065C`, and selects the historical figure at `065D..06BA`. The public
numeric fixture contains 16 insertion/clear cases, seven visible-row cases
and 48 historical comparisons from the owned executable. File, copy and
display services use synthetic data. The [historical replay](HISTORICAL_REPLAY.md)
precedes eligible rankings at conquest and the final year. The dedicated score
report follows replay. The historical comparison draws the domestic and foreign advisers from the current government. [Ending displays](SPACEFLIGHT.md)
[Campaign reports](CAMPAIGN_REPORTS.md)
