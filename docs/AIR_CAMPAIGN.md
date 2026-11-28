# Air campaign

Select a fighter or bomber and press **G**, then click a visible enemy or move
the cursor with the arrow keys and press **Enter**. **Orders → Air strike**
opens the same map picker for attacks. Press **H** or choose **Return to base**
to recall an aircraft you have moved by hand. The sidebar shows fuel in turns.

Any friendly city can receive aircraft. A carrier is a mobile base. A fighter
has ten movement points and one turn of fuel. An ordinary attack costs it one
movement point. A bomber has eight movement points and two turns of fuel. Its
attack ends its movement, leaving it exposed until its owner's next turn.
Both attack from an adjacent square. Aircraft can destroy the garrison while
ground troops are needed to occupy a surviving city.

The planner checks the outward route, the attack and a route home before
accepting a strike. A plane with no movement left spends one turn of fuel in
the air. Ending the owner's turn also settles aircraft that still had movement.
Landing ends movement and refills the tank. Returning aircraft look for a
reachable base at its current location. A fighter that spends its last movement
point away from a base crashes immediately. The save records a pending return
and any fuel already spent on the current turn.

## Play the encounters

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/carrier_strike.json
```

| Scenario | Play from the opening position |
| --- | --- |
| [Carrier strike](../tests/scenarios/carrier_strike.json) | Send the Roman bomber east against Ur at (25, 20). Move the carrier west to (17, 20) and end the turn. The bomber finds the ship at its new position. |
| [Air interception](../tests/scenarios/air_interception.json) | End the turn with the Roman bomber exposed. A Babylonian observer spots it. The fighter from Ur takes off, engages it ahead of a closer surface target and returns to Ur. |
| [Raid on Antium](../tests/scenarios/air_raid.json) | End the turn. A Babylonian bomber strikes the militia west of Antium. Send the Roman fighter against the exposed bomber before it can return to Ur. |
| [Loss of the flight deck](../tests/scenarios/lost_flight_deck.json) | Strike Ur and end the turn. A battleship sinks the Roman carrier and the fighter on deck. The airborne bomber can still reach Antium. |
| [Fall of Ostia](../tests/scenarios/captured_airfield.json) | Launch from Ostia while Babylonian cavalry approaches. After Ostia falls, the bomber returns to Antium, the city that supports it. |

Use `--simulate` in place of `--scenario-start` to replay the recorded orders
and check the outcome. The scenarios use synthetic map positions and rosters.
The interactive map uses graphics from the player's installation.

## DOS comparisons

| Original executable offsets | Observations used by the regression |
| --- | --- |
| `0x720D–0x72A7` | Six fighter and bomber arrivals on open tiles, cities and carriers. City and carrier entries stop movement. |
| `0x7C73–0x7D46` | Eighteen exhausted-aircraft slots vary owner, remaining fuel and landing site. The original stores extra turns as a signed byte. FirstDawn displays usable turns, including the current one. |
| `0x16A54–0x16CEC` | Seven recall decisions and four bomber sightings cover the fighter's half-movement threshold, the bomber's last fuel turn, observation, direct pursuit and forward basing. |
| `0xA836–0xA9E4` | Five selections compare owned cities and carriers, ties, a foreign deck and return across the map seam. |

FirstDawn uses current friendly sight to choose hostile targets and SCRP's
weighted path search to find a safe return. The DOS fighter scan specifically
looks through the human bomber roster. FirstDawn also lets rival civilizations
intercept each other. Sixteen further DOS mission scans compare bomber selection between land and sea targets, including range and assignment capacity. The rival keeps its destination across a save. Original battle presentation and mixed port stack display have separate comparisons. [Strategic assignments](INDEPENDENT_TURNS.md)
The `air_campaign` JSON policy controls rival dispatch and recall thresholds.
Unit records supply movement, fuel, attack cost behaviour and interception
eligibility. [Synthetic observations](../tests/fixtures/air_campaign.json) · [Model tests](../tests/air_campaign.cpp)
