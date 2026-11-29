# The frontier off Antium

You command a Roman sailing ship carrying settlers. A Babylonian cruiser is
searching the eastern island. A third civilization has a transport off its
west coast. Each fleet has its own orders and view of the map.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/frontier_patrol.json
```

**Hold position.** End each turn with Enter. The cruiser starts at (18, 20)
and reaches (24, 20) on turn 11. It sinks the Roman ship and its settlers on
turn 12, then encounters the other transport on turn 13.

**Land the settlers.** On the opening turn select the Roman ship and press G.
Move the destination cursor three squares northeast and one north, then press
Enter. The ship reaches (31, 16) by turn 11. Press U or choose **Orders → Unload**.
Press Right to put the selected settlers ashore at (32, 16). End the turn,
press Tab to select them again, then B and Enter to found the city with its
suggested name. The left bracket key saves the game and the right bracket key restores it.
[Scenario](../tests/scenarios/frontier_patrol.json)

In the second encounter a rival sailing ship already has a settler and a
militia aboard. It passes up the nearby western beach, reaches the eastern
shore, and founds a city at (29, 20) on turn 14. With the scenario's random
state changed from 42 to 1, the expedition founds its city at (17, 20).
[Expedition scenario](../tests/scenarios/frontier_expedition.json)

## How the fleet chooses a course

With the stock rules each frontier search draws one of nine offsets at every
radius from 2 through 23. Eight point along the compass and one samples the
ship's square. A candidate must be land, outside the three polar rows at each
end, in a region where the ship's owner has no city. Another civilization's
city on that island does not disqualify it. The first qualifying draw ends the
search. The horizontal seam wraps on cylindrical maps. The `naval_patrol`
section sets the radius range and polar margin. Landing size and beach
latitude are separate transport rules. [Rules](../assets/data/rules.json)

A city mission or convoy order can give a ship a destination before the
frontier search. A warship sails to a reachable water square off the chosen
coast. A transport keeps the landing beach in its voyage order. Improved
routing can redirect a warship toward a current friendly sighting and find
another reachable beach if a transport's sample fails. Classic routing leaves
that transport to try again on a later turn. A warship without a reachable
objective scores its legal neighboring water squares. Its last heading,
unexplored squares, nearby stacks and the random draw influence each step.

## DOS comparisons

| Decision | Executed DOS offsets | Evidence |
| --- | --- | --- |
| Frontier destination | `0x17E52–0x17F32` | 23 cases compare selected coordinates and draw counts, including wrap, settled regions, polar boundaries and all 22 attempts failing. |
| Nearby fleet contact | `0x09CF5–0x09E90` | 12 cases compare adjacent owners, the seam, land and water neighbors, and the city exception. |
| Local patrol | `0x18720–0x191EB` | 64 candidate scores and nine six-step courses in open water and along headlands compare headings, every position and the final random state. The traces supply the same map and exploration masks to both planners. |

The DOS comparisons cover those decisions under controlled inputs. The
multi-owner campaigns exercise FirstDawn's routing, combat, landing and
save/load together. The SDL input test lands passengers through both Unload
controls and founds the coastal city from the map. A separate crossing compares
coastal observer flags, loss of contact and fleet reports. The watch off Ostia
compares mixed-stack ordering and sentry alerts. Three headland comparisons follow the local patrol scorer. A remote mission using the improved water pathfinder can take a different route. [Coastal sightings](COASTAL_SIGHT.md)
[Reference cases](../tests/fixtures/naval_patrol.json) · [Model tests](../tests/naval_patrol.cpp) · [Map input test](../tests/map_orders_ui.cpp)
