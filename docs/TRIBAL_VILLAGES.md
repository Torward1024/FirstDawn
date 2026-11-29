# Tribal villages

## Play the five encounters

Five Roman militia begin one tile west of a village. Press Right with each in turn. Dismiss the village message with Escape. At the first village, enter a city name and press Enter, or press Escape again to decline. The patrol stays on the map either way. The left bracket key saves the pending offer and The right bracket key restores it from the map.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/five_villages.json --save-dir save/five-villages
```

Accept the city to follow the recorded expedition. The patrols find a settlement, 50 gold, a Legion, an advance and a barbarian band, in that order. The Legion must wait for its next turn. The fifth patrol can see the raiders. This scenario starts on turn 10 with a fixed random state. [Scenario](../tests/scenarios/five_villages.json)

## Village rules

| Encounter | Stock DOS rules |
| --- | --- |
| Advanced tribe | The site must have fertility of at least five in the low three bits and be at least four distance units from the nearest city. A nearby city redirects this draw to mercenaries. Poor soil redirects it to gold. The first city of a civilization receives a palace. Its initial defender is Militia, Musketeers or Riflemen depending on technology. |
| Scrolls | On turn zero or after AD 1000 the village gives gold. Otherwise the search starts at a random position in the 72-slot advance table and wraps until it finds an unknown eligible advance. Future Tech is ineligible. With no eligible advance, only the scroll announcement appears. |
| Valuable metal | The visiting civilization receives 50 gold. |
| Barbarian band | Without a home city, or when any city is closer than four distance units, the patrol gets mercenaries. Else the band checks neighboring tiles clockwise from north. One, two and three or more home cities give strides of three, two and one, respectively. Occupied tiles, cities and water are skipped. High movement-cost terrain gets a Legion and the other land gets Cavalry. |
| Mercenaries | The visitor recruits Cavalry or a Legion. A fresh unit has zero movement. Its nearest city supplies support only if it belongs to the recruiting civilization. Ties follow original city-slot order. |

Aircraft and barbarian visitors consume an unvisited village without receiving a reward. Founding a city changes fertility in the surrounding seven-by-seven area with its four corners excluded. This affects later villages even at the same distance from a city. Saves preserve the affected sites and settlement offers.

## Original comparisons

The placement routine from the supported CIV.EXE was run on every cell of seven 80×50 maps. The encounter routine ran on 53 boards with a controlled random state. The fixture records the outcome, final generator state, city or recruit records, treasury change and awarded advance. The comparisons include the year boundary, tied and foreign cities, an empty city table, settlement refusal, occupied raider sites and the end of the research tree. [Fixture](../tests/fixtures/tribal_villages.json) · [Model tests](../tests/tribal_villages.cpp)

One case uses the unvisited coastal village at (39,16) in the original 1170 AD Tenochtitlan save. With the raider draw, cavalry appear east, southeast and south. Five water tiles exclude the other candidates. The original routine used all 33 cities in the save. The public case needs only the surrounding nine tiles and three distant home cities to reproduce the same result.

The stock generator clears the outer coast before assigning terrains. The Earth map, ten installed campaign saves and five original generator traces all have ocean on both outer columns in all 46 rows eligible for villages. A band at a stock village therefore has no spawn candidate beyond the map edge. FirstDawn wraps horizontal neighbors on custom maps with land at the edge.

The original map renderer draws the village after the terrain resource and before the fortress. The village uses a 15×15 rectangle at (241,113) in the player's SP257.PIC. Pixel comparisons cover both layers over Gold on the world map and in the city radius. The SDL test follows the five encounters with normal key input and saves, including a reload while naming the city. [SDL test](../tests/map_orders_ui.cpp)

The reference runs isolate the original 16-bit routines and supply map queries and input. Full DOS encounter dialog captures belong to the events screen comparison. Periodic land uprisings and pirate expeditions have separate formation and movement rules. [Barbarian raids](BARBARIAN_RAIDS.md)
