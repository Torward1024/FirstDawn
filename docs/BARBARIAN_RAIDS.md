# Barbarian uprisings and pirate landings

## Play the encounters

In the first scenario, end the turn in Rome. Travellers report an uprising southwest of the city. Two Cavalry units and a leader appear at (36,29) and take their first turn. In the second, Ostia has a garrison and a pirate Sail approaches from the west. Use the left and right bracket keys during the crossing to save and load the fleet. The ship resumes with the same passengers, destination and random state.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/land_uprising.json --save-dir save/uprising
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/pirate_landing.json --save-dir save/pirates
```

## When attacks appear

The first eligible outgoing turn is 150 on Chieftain, 120 on Warlord, 90 on Prince, 60 on King and 30 on Emperor. The game checks for a fleet, then for a land uprising. New units receive movement in the next barbarian phase. The stock values, unit types and advances are in the [game rules](../assets/data/rules.json).

| Event | DOS rule |
| --- | --- |
| Land uprising | Draw one of 128 physical city slots. An empty or foreign slot ends the check. A human city's chance depends on its population, its owner's treasury and its share of the national census. |
| Uprising site | Sample up to six tiles from the current city on each axis. The nearest city to that sample becomes the center of the next search. A valid square is unoccupied land on that city's landmass, at least six distance units away and clear of adjacent foreign land units. The 99th sample ends the search. |
| Land force | Roll below half the nearest city's population and clamp the result to 2–99 fighters. Add a Diplomat as leader. Fighters alternate in groups of four Cavalry and Chariots. Industrialization changes them to Musketeers and Cannon. Gunpowder changes the wording of the report. |
| Pirate fleet | On outgoing turns 7, 15, 23 and so on, after the difficulty gate, sample unoccupied ocean at least three rows from the map edge in a sea of at least 16 squares. The first recorded discovery of Automobile ends new fleets. |
| Crew | Before turn 150 a Sail carries one Legion and a leader. From 150 it carries two fighters and a leader. From 300 a Frigate carries three fighters and a leader. Explosives changes the fighters to Knights. |
| Voyage | A ship chooses the city with the highest integer ratio of its treasury share plus 50 to distance. City slot order resolves ties. FirstDawn uses SCRP pathfinding to approach over connected water. |
| Landing | Within eight distance units of a city the ship scans clockwise from north. A free coastal land square can trigger an unload order. The crew chooses its actual steps ashore. An adjacent enemy encountered earlier in that scan takes precedence. A ship left without passengers disperses on its next activation. |

An uprising report requires an explored site and a nearby human city. A landing report requires an explored beach on the same landmass as the human city nearest the ship. The message names the city nearest the beach. The map centers on the city for the uprising and on the beach for the landing.

On custom maps, empty seas and small lakes cannot hold up the turn. A configured unit limit applies to the entire new group. Maps with more than 128 city slots extend the stock slot draw.

## Comparisons

The formation and order routines from the supported English DOS executable ran with controlled cities, terrain, visibility and random seeds. The 20 formation cases cover difficulty gates, empty and foreign slots, a search that changes its nearest city, era changes, sea sampling retries and a fleet and an uprising in the same round. The twelve order cases cover a target at sea, visible and hidden landings, an empty ship, two different cavalry moves and entry into an enemy city. CI replays the resulting data without requiring the executable. [Reference cases](../tests/fixtures/barbarian_raids.json) · [Model checks](../tests/barbarian_raids.cpp)

In the SDL game with the installed DOS artwork, the Ostia voyage was saved and loaded at sea on turn 153. On turn 157 the landing report appeared. By turn 158 two Legions were ashore and the empty ship was gone. Model checks also cover a save from 0.69, a small isolated lake, an atomic unit limit and a city above slot 100,000.

Five contested beaches compare attack priority against unloading. Twelve occupations compare size-one, size-three and size-fifteen cities taken by four unit types. Six battles compare the ransom for a barbarian leader with ordinary soldiers and foreign diplomats, under two victors. Only the human victor receives the ransom dialog. A second voyage follows the improved water route around an obstacle and checks the landing after reload. [City and leader outcomes](../tests/fixtures/barbarian_outcomes.json)
