# Spaceships and campaign endings

In 0.78.0 I can finish a game by landing a colony on Alpha Centauri, lose the race to a rival, conquer the world, retire, reach the final year or see my last settlement disappear. The game records the result before offering continued play. [Playable arrival](../tests/scenarios/alpha_centauri.json)

Version 0.80.0 compares the entire Roman dock and twenty-five frames from five conquest tributes with the original VGA renderer. [Frames and sound](PRESENTATION.md)

## Build and launch

After Apollo, use a city's production chooser to build a structural section, component or module. A structural section fits automatically. A component offers propulsion or fuel. A module offers habitation, life support or solar power. Space Flight, Plastics and Robotics gate the three products. A city delivers one item at a time. An unfitted delivery survives closing the dock or saving the game. New saves record the exact layout. For older saves that contain only totals, the loader reconstructs a layout in fitting order.

Choose **World → SpaceShips** (F11 opens World) and select your civilization to inspect or finish the design. Unconnected equipment has a red outline. The panel reports colonists, life support, energy, mass, fuel, flight time and the chance of success. Connected habitation enables **Launch** even when the displayed chance is zero. Click Launch or press L, then confirm. Escape cancels the confirmation. Launch locks the design and shows an estimated year of arrival.

The DOS design has 67 entries in its mounting table, including repeated coordinates. The order of construction determines which side receives the next structural section. A connected habitation module represents 10,000 passengers. Propulsion and fuel jointly determine flight time. The arrival year uses whole years from the displayed time in tenths. The original uses the success percentage when scoring the colony. Its annual arrival check compares the calendar with the stored arrival year with no second probability draw. Taking the palace city ends the former owner's space program or recalls its ship. A palace under construction has no such effect.

## Finish a campaign

| Campaign result | What the player sees |
| --- | --- |
| Human or rival landing | The approach to Alpha Centauri, the colony or the player's palace, and the arrival newspaper. The score, historical ranking and standings lead to the choice to finish or keep playing. |
| World conquest | The conquest newspaper, defeated rulers and the conqueror banner, followed by the scored ending. A capture reward resolves before victory. |
| Last human settlement and founder lost | The archaeology scene uses the ruler's name and the last known advance. The defeated civilization receives its elimination result. |
| Voluntary retirement | The PowerGraph and final score use the position at retirement. |
| Difficulty deadline | The dynasty newspaper precedes the scored ending. Continuing preserves the score. A player who continued after an earlier landing still reaches the final-year decision. |

An arrival interrupts the new year before another owner's city phase. If several ships are due that year, the highest DOS civilization slot wins. A completed conquest takes precedence over the space race. Arrival on the difficulty deadline also shows the dynasty news. Scoring adds half the product of connected habitation modules and success percentage, rounded down, in the human landing year. The recorded result survives loading, finishing and extended play. [Civilization score](CIVILIZATION_SCORE.md) · [Hall of Fame](HALL_OF_FAME.md) · [Historical replay](HISTORICAL_REPLAY.md)

## DOS comparisons

The reference is the supported DOS executable identified by SHA-256 in the inventory. The tests use synthetic cities and spacecraft and store numeric observations. The images, fonts, executable and VGA driver come from the local game installation. [Inventory](parity.json)

| Reference path | Comparison |
| --- | --- |
| Overlay 18, 100D–11A1 and 0249–0BFB | Three build orders give 148 observations of the selected mount, nine connected counts, mass, flight time, success and availability of Launch. The game replays each fitting through the order used by the dock. |
| Root 29E4–2A1A | 121 launch-mask and due-date combinations, including seven-way ties. The game also reloads the pending decision and exercises both choices. |
| Spacecraft display | All 64,000 pixels of the fitted Roman ship, launch control, statistics and first star frame match the DOS drawing routines using the DOCKER.PIC palette. The RGB SHA-256 is `9f0d47a787118caca0d5e72d28c84d628cec43276d660b999cc073c4743309a3`. Twenty stars also match through 512 updates. [Presentation](PRESENTATION.md) |
| Score and historical displays | The complete 320×200, 147-point Rome score frame matches 64,000 pixels, including citizens and both wonders. Its RGB SHA-256 is `ed85ceafe7a0e0098ed98603e1626f0889c9f827ed61ed48bd9ae64213845dd7`. The 120-turn PowerGraph has a separate full-frame match. |
| Defeat illustration and caption | The opening archaeology frame matches all 64,000 DOS pixels, including all three caption passes in the illustration's own palette. Its RGB SHA-256 is `f314157bc57beead0d8272b4adf0c1752ed17ce13a8490daf97006f8817336bc`. |
| Ending order | The campaign tests cover an actual construction, launch, arrival, simultaneous arrivals, capital loss, calendar deadline, continued turns and a frozen score. They complement the conquest, defeat, retirement, historical replay and Hall of Fame comparisons. |

The ship art uses the ten regions of DOCKER.PIC. The landing panorama and rotating planet use PLANET1.PIC and PLANET2.PIC. The human colony uses SPACEST.PIC and the rival landing uses SAD.PIC with the player's palace. KING.TXT supplies the arrival and archaeology captions. The conquest scenes combine the ruler portraits and both SLAM images. ADSCREEN.PIC supplies the closing poster. Display timing and other audio drivers are part of the separate presentation audit. [Numeric observations](../tests/fixtures/spaceflight.json) · [World and score reports](CAMPAIGN_REPORTS.md)

## Play the comparisons

From the repository root, start the first scenario to build or inspect Rome's ship. In the second, ending the turn lands a colony of 20,000 with a 50% success rating in AD 2000. The colony contributes 50 of the final 76 points.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --scenario-start tests/scenarios/spaceflight.json
.\firstdawn.exe --seed 1 --civilization romans --scenario-start tests/scenarios/alpha_centauri.json
.\firstdawn.exe --seed 1 --civilization romans --simulate tests/scenarios/alpha_centauri.json
```
