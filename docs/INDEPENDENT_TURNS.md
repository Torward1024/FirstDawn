# Independent civilizations and rival turns

All eleven requirements in roadmap section 2 have comparison records. Each civilization runs its own budget, research, government, cities and units. Two rivals can exchange discoveries, go to war or conclude a treaty without meeting the player. An embassy can report their agreement while their capitals remain outside the explored map.

## During a campaign

When the player ends a turn, the later owners finish the outgoing year. Raids, climate, wonder attempts, city disasters and power standings run before the calendar advances. Periodic reports and the earlier owners of the new year precede the next human city decision. An encounter suspends the moving unit. A request for wartime support suspends the rival before it starts its unit roster.

A rival can offer a technology exchange, demand an advance, request that the player break a third-party pact or offer concessions for peace. In the original financial aid branch, acceptance credits both treasuries. The other civilization remembers the broken pact. An unread report retains its map position after saving.

A secret order to attack can survive a public treaty. Players learn of the breach when the first hostile action takes place. A city completing a spacecraft part fits or refunds it for its own civilization. A launch records that owner's projected arrival and prevents further construction.

Foreign cities can deliver caravans, assign envoys to a reachable enemy city and retain their investment if the mission is unavailable. A rival missile attack needs a warning, a vulnerable enemy city within reach, an adjacent launch square and another missile in reserve. SDI and peace treaties protect potential targets.

## Comparisons

| Behavior | DOS evidence | Playable regression |
| --- | --- | --- |
| Rival councils | 18 paired encounters at root 0x1569F with different governments, contacts, forces and knowledge. Each started with distinct exploration masks. | Treaty, donor, recipient and knowledge after both garrisons act. |
| Requests for support | 10 outcomes from the political cycle at root 0x14F6C. | Treasury changes on both sides, the targeted treaty, hostility and save/load during the reply. |
| City disasters | 20 cases in overlay 20 covering every outcome slot and its protection. | Population, food, shields, improvements and notification at the next human city decision. |
| Sight and exploration | Seven complete reveal masks and 61 stack sightings, including coast, ocean, polar rows and wrapping. | Check every tile for the acting owner. Remember the size of an unseen foreign city and improvements built beyond sight. |
| Barbarian attacks | 20 formations, 12 orders, 12 occupations at root 0x14534 and six leader cases at root 0x1AA92. | Attack priority at a defended beach, destruction or occupation, surviving population, treasury and the victor's ransom. |
| Patrols | Nine six-step patrols, including three headlands, compared by heading, position and final random state. | A saved pirate ship sails around an obstructed approach, lands and disperses. |
| Calendar and world services | Nine DOS end-of-year traces across three campaign periods, including the turn of the era and 1950. | The resulting dates and random states match. Six treasury cases separate an actual loss from an already low balance. |
| Rival city production | 36 spacecraft completions in the original fitter and city production routine. | Check the fitted part and coordinates, shield refund, hull persistence and projected arrival. |
| Mixed strategic orders | 16 bomber land/sea scans and 17 missile target selections. | Check candidate order, ties, treaty and defense exclusions, reserve, range and saved target orders. |
| Political memory | Native council and intervention outcomes plus five mercenary prices. | Check public and secret hostility, rejected and accepted demands, treaty-breaking and subsequent orders after reload. |
| World map | A DOSBox frame supplies 2,816 menu and minimap-border pixels at native scale. | Match the sampled pixels, navigate via map and minimap, and show the skyline built from the player's chosen palace sections and styles. |
| Turn reports and palace | Local VGA art and event text, including the original domestic advisor, travelers and palace parts. | Queue multiple focused reports, save while choosing an architectural style and spend the award once after loading. |
| Owner persistence | Existing owner and city scans cover physical slots, unit selection and the two sides of a saved human turn. | Seven starting civilizations, three different human slots and five saved rounds per slot reproduce uninterrupted snapshots. |

The [campaign regression](../tests/independent_turns.cpp), [raid tests](../tests/barbarian_raids.cpp) and [patrol tests](../tests/naval_patrol.cpp) use synthetic positions and numerical results. Original resources, executable traces and screenshots stay in my local installation.

## Reproducing the comparisons

The reference fixtures contain inputs and expected outputs. The owner-turn test runs them without a DOS installation. With my original resources installed, I can also compare the sampled native map frame:

```powershell
.\firstdawn.exe --game --resources Source_Resources --scenario-start tests/fixtures/independent_turns.json --seed 1 --civilization romans --civilizations 3 --difficulty 2 --smoke-test --capture build/rival-campaign-map.bmp
python tools/check_dos_reference.py Source_Resources --map-frame build/rival-campaign-map.bmp --map-scale 2
```

Player-directed spacecraft assembly, arrival and victory are covered by the ending comparisons. [Spaceflight](SPACEFLIGHT.md) It tracks full matched DOS campaigns and whole-screen presentation separately. Improved GoTo can choose a different legal course around an obstruction.
