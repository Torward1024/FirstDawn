# Escape off Thebes

A Roman transport carrying settlers is sailing east of Ur. The sea is charted. A Babylonian submarine can see the transport before the Romans can see the submarine.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/coastal_lookout.json --save-dir save/coastal-lookout
```

Press **Up** once. The transport enters the submarine's lookout at (32, 22). **F5** saves here and **F9** returns to this decision.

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

The extracted decisions use controlled terrain, city and stack inputs. The playable scenario combines them with FirstDawn movement, combat and save/load. Original mixed-stack head selection, special observer flags, sentry wakeups and long routes around blocked coasts still need comparisons. [DOS observations](../tests/fixtures/coastal_sight.json) · [Model comparisons](../tests/coastal_sight.cpp) · [SDL map controls](../tests/map_orders_ui.cpp)

In a local 1280 × 720 capture with original art, an enemy submarine two squares east of a Roman cruiser produced the same frame as empty water. Substituting a sail at that position changed only the ship's sprite. The SDL input test also plays both outcomes and reloads the cruiser's pursuit from the map.
