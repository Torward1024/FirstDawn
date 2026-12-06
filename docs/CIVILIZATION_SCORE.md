# Civilization score and rating

From the repository root, open a scored final year with the stock rules.

```powershell
.\firstdawn.exe --script tests/scenarios/civilization_score.json
```

Rome finishes with **147 points and a 2% rating on Chieftain**. Its citizens
contribute 7, its two wonders 40, world peace 100 and two future advances 10.
One polluted square deducts 10. Babylon owns a third wonder. Its citizens and
wonder belong to its own civilization.

The final-year panel shows the breakdown before asking whether to continue.
Game → Retire shows it immediately during ordinary play. Use the left and right bracket keys to
save and restore either result. Continuing keeps the original result, even
if a later conquest ends the campaign.

## Stock calculation

| Component | Points |
| --- | --- |
| Citizens | Recalculate each owned city's mood at 40% luxuries. Each happy citizen counts twice, each content citizen or specialist once, and each unhappy citizen zero. The actual budget is preserved. |
| Wonders | 20 per wonder currently in an owned city, including obsolete wonders. Razed wonders and wonders in rival cities earn no points. |
| Peace | In AD, 3 per peaceful turn, capped at 100. An ordinary battle between civilizations resets the world counter, including a battle between two rivals. A diplomatic encounter or an undefended occupation alone does not reset it. |
| Pollution | Deduct 10 per currently polluted square on the whole map. |
| Future technology | 5 per completed human Future Tech advance. |
| Spaceship | In the landing year only, multiply the connected habitation count (10,000 colonists each) by the success percentage and divide by two, rounding down. The dock and year-end phase supply the landing record in a played campaign. [Spaceflight](SPACEFLIGHT.md) |

Clamp the total at zero. Conquest before the scoring deadline supplies its own
total. In both cases the displayed percentage is the total times the one-based
difficulty divided by 50, rounded down. The rating can exceed 100%.
The `civilization_score` block in `assets/data/rules.json` sets the coefficients.
FirstDawn uses checked 64-bit counters for extended games.

## Original comparison and saves

The score routine in DOS overlay 14 (hex) temporarily changes the tax rate to
six minus the science rate at `0D20..0D37`. The city routine rounds the luxury
yield from the resulting four tenths. Overlay 14 restores the tax rate after
counting the owner's cities at `0DDB..0E45` and counts wonders with live owners
at `0ECA..0F89`. The remaining components and the zero floor occupy
`0FFC..1243`. Root `0258C..02597` and `1A8D1..1A8E3` advance and reset the
peace counter. Overlay 03 calculates the percentage at `0464..0479` and
`0663..067C`. Hall of Fame insertion uses a different weighting.

The public fixture has 70 score/rating cases and 20 peace transitions. It
contains numeric results from the owned routines on synthetic cities, wonder
slots and ship records. City mood and display services were supplied to the
native score routine. Campaign tests separately exercise actual city happiness,
combat, deadline ordering, saved results, pollution, ship dates and ownership.

An 1882 Russian retirement with twenty wonders, eight future advances and two peaceful turns reproduces the complete DOS score report, including its hidden bonus line and 731-point total. [Recorded campaign](DOS_CAMPAIGNS.md#a-late-game-retirement)

Schema-3 saves store the live peace duration and the first result's components.
Older saves start counting peace when loaded. An older save paused at the
deadline or voluntarily retired can use its surviving world state. An older
campaign that already continued past the deadline has no recoverable score.
The dedicated report shows scored citizen portraits and owned wonders. Historical comparison and the standings follow it at an eligible ending. [Campaign reports](CAMPAIGN_REPORTS.md)
[Hall of Fame](HALL_OF_FAME.md)
