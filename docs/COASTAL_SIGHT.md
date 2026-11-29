# Escape off Thebes

A Roman transport carrying settlers is sailing east of Ur. The sea is charted. A Babylonian submarine can see the transport before the Romans can see the submarine.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/coastal_lookout.json --save-dir save/coastal-lookout
```

Press **Up** once. The transport enters the submarine's lookout at (32, 22). The left bracket key saves here and the right bracket key returns to this decision.

| From the sighting | Result with the stock rules and seed 1 |
| --- | --- |
| Press **Enter** | The submarine sinks the transport and its settlers. The Babylonian cruiser drops the resolved report. |
| Press **Right** three times, then **Enter** twice | The settlers remain aboard at (35, 22). The garrison of Thebes sees the ship there. Babylon's cruiser reaches (32, 22), where the submarine last reported the transport. |

If Antium's first science point opens the research list after loading, choose an advance and then end the turn. Use `--simulate` in place of `--scenario-start` to run the escape and check the final positions without opening a window. [Scenario](../tests/scenarios/coastal_lookout.json)

## What a lookout sees

Ordinary ships can detect a submarine on an adjacent open-water square, including diagonals. In the stock rules, fighters, bombers, cruisers, battleships, submarines and carriers also look two squares out. At that distance a submarine can spot a surface ship and stay hidden from it. A sea lookout's outer ring covers water. An aircraft can also spot an exposed unit on land.

Each unit keeps the civilizations that have seen it at its current position. A moving target clears its marks and is scanned again. A stationary ship can remain marked when the observer leaves. Cargo stays hidden aboard its transport. Coastal cities can observe nearby units and shelter their garrisons. A land emissary can meet the owner of a ship in port. An aircraft alone does not trigger that meeting.

A fleet report records a water square and enters the same assignment queue as convoy requests. The cruiser can keep that assignment across turns and saves. With improved rival routes, the victor withdraws its outstanding reports at a square after the last enemy there is sunk. The classic policy retains the reported coordinates. The `coastal_sight` section of the rules sets the extended lookout types, the outer-ring scan order and the report priority. [Stock rules](../assets/data/rules.json)

## DOS comparisons

| Original routine | Compared results |
| --- | --- |
| Relocation at `0x6CF8–0x6D0B` and the sighting scan at `0x88A6–0x901E` | 61 controlled encounters compare both observation directions and fleet signals. Four consecutive transport moves compare the three unit masks and each rival's queued reports. |
| Report insertion at `0x19268–0x193E9` and assignment at `0x167A5–0x169C6` | 15 controlled assignment decisions include competing coordinates, convoy priority, distance across the seam and sleeping ships in port and at sea. |

The extracted decisions use controlled terrain, city and stack inputs. The playable scenario combines them with FirstDawn movement, combat and save/load. [DOS observations](../tests/fixtures/coastal_sight.json) · [Model comparisons](../tests/coastal_sight.cpp) · [SDL map controls](../tests/map_orders_ui.cpp)

In a local 1280 × 720 capture with original art, an enemy submarine two squares east of a Roman cruiser produced the same frame as empty water. Substituting a sail at that position changed only the ship's sprite. The SDL input test also plays both outcomes and reloads the cruiser's pursuit from the map.

## The watch off Ostia

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/sentry_watch.json --save-dir save/sentry-watch
```

1. Press **Right** once. The Babylonian cruiser wakes two squares away. Its battleship and transport remain on sentry. The left and right bracket keys save and reload this position.
2. Press **Right** again. The battleship and transport wake. The settlers stay asleep aboard the transport. Rome and Babylon are at peace throughout the encounter.
3. End the turn with **Enter**. The Babylonian watch alerts your transport. If the research list opens, choose an advance. Press **Tab** to select the transport, then **Up** to sail into Ostia with the settlers. The city's fortified militia keeps its orders.

The lowest occupied slot in the owner's roster heads each square. An arrival links immediately after the former head. The adjacent watch follows that ring, including units that cannot wake. The stock DOS limit is ten visits. Set `coastal_sight.stack_visit_limit` to `null` to visit every member. At two squares only the head can sound the alarm. A moving submarine avoids this outer watch. A port can hide the observed unit while its lookout still wakes. An alert preserves movement and veteran status. Loading a game preserves the orders of sleeping units. Saves made before 0.67 reconstruct the ring from roster slots.

The head's observation mark determines whether a fleet appears. Once visible, a sea-led stack displays its strongest eligible ship, with ties decided in ring order. The defender search uses the same visit limit as the adjacent watch. If a land or air unit leads on water, the first ship in the ring supplies the sprite. Embarked settlers remain aboard. A city displays its own tile. Clicking a foreign unit identifies the same piece the map draws.

Forty-two comparisons execute the DOS roster lookup at `0x1C49A`, link insertion at `0x1ACF6`, sighting scan at `0x88A6`, sentry callbacks at `0x9A1B–0x9AC5` and map selection at `0x1C29D`. They record individual status bits, sight marks and sprite slots on controlled land, water and port squares, including a twelve-ship formation and the map seam. FirstDawn also checks departure, re-entry and reload of the formation. Special observer flags and original long-distance coastal routing still need comparisons. [DOS cases](../tests/fixtures/sentry_watch.json) · [Model tests](../tests/sentry_watch.cpp) · [Ostia scenario](../tests/scenarios/sentry_watch.json)

In a second test, a mountain headland cuts the direct sea route to the submarine's report. With improved routing, the cruiser passes south of the cape and reaches the last reported square. Saving during the pursuit reproduces the same route. [Headland test](../tests/coastal_sight.cpp)

With the installed DOS art, the visible mixed fleet produced the same 1280 × 720 FirstDawn frame as its battleship alone. Clearing the head's observation mark gave the empty-water frame even with marks on the other ships. Showing the fleet changed 540 pixels within its map tile.
