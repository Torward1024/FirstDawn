# Retirement and continued play

To try the final year, run this from the repository root with the stock rules.

```powershell
.\firstdawn.exe --script tests/scenarios/retirement.json
```

Rome opens in 2099 AD on Chieftain. Press Enter to finish the turn. At the
prompt, the first answer ends your reign. The second answer returns you to
the map in 2100 with the same cities, units and treasury. Use the arrow keys
and Enter, or click an answer. The left bracket key saves the pending decision. The right bracket key restores it.
To retire immediately during ordinary play, open Game with the mouse or Alt+G
and choose Retire, then confirm. This also works on the first turn.

| Difficulty | Warning year | Final year |
| --- | ---: | ---: |
| Chieftain | 2080 | 2100 |
| Warlord | 2060 | 2080 |
| Prince | 2040 | 2060 |
| King | 2020 | 2040 |
| Emperor | 2000 | 2020 |

The deadline and advance notice compare the completed calendar year for
equality. A modded calendar that jumps over the date skips that event.
Voluntary retirement closes the current turn immediately. The final-year
prompt waits for pending rival actions and meetings. The continue answer
leaves the closing turn intact and resumes outstanding human decisions.
Conquest on the final date still ends the game. In extended play, victory
can end the world campaign, and later results award no further score.

## Rules and saves

The `retirement` block in `assets/data/rules.json` controls voluntary
retirement and the calendar deadline independently. The base final year,
deduction per difficulty and warning lead are configurable. A zero warning
lead disables the notice. The separate turn ceiling in `limits.json` still
applies to normal and extended games.

Schema-3 saves record `year_limit.turn` and `year_limit.continued` once the
deadline is reached. Finishing adds the terminal outcome `year_limit`.
Voluntary retirement records `retired` at the current turn. Continuing keeps
the marker through later turns, meetings and saves. Older saves adopt the new
rules from their next completed round. Loading a save from the final year or
later does not retroactively retire its player.

## DOS comparison

| DOS code | Compared behavior |
| --- | --- |
| Root `1CAE2..1CAF5`, `1CB81..1CB8F`, `025BA..025D9` | Game menu row seven (zero-based) selects immediate retirement. The dispatcher exits before another calendar increment. |
| Root `02A1A..02A8A`, `02A8A..02AAD` | The warning is 20 years before the final date. The final year equals 2100 minus 20 times the zero-based difficulty. |
| Root `02B39..02C0C` | A coincident conquest still reaches the date message. Only the second answer returns to play after the deadline. |
| Root `02BAD..02BC9`, `02C12..02C7C` | The history bit closes scoring. Later retirement and conquest skip the original scoring sequence. |

`tests/fixtures/retirement.json` contains 60 deadline cases on synthetic state
and two direct menu retirements. Deadline inputs are difficulty, completed
year, conquest flag, previous history bit and answer index. Outputs are the
warning, date message, choice, first scoring call, cleanup, final history bit
and native end flag. Display, scoring and external services are adapted.
Model and SDL tests also exercise save/load, delayed meetings, government
choices, repeated input, disabled rules and extended turn counters.

Since 0.49 the retirement and final-year screens show a saved score and rating.
The first scored result enters the Hall of Fame before the player chooses
whether to continue. The final year offers a [historical replay](HISTORICAL_REPLAY.md)
between the PowerGraph and the dedicated score. Voluntary retirement goes straight from the graph to the score. [Campaign reports](CAMPAIGN_REPORTS.md) [Original ending scenes](SPACEFLIGHT.md)
[Civilization score](CIVILIZATION_SCORE.md) · [Hall of Fame](HALL_OF_FAME.md)
