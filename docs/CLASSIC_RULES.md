# Classic campaign rules

The later [diplomatic campaign comparisons](DIPLOMACY.md) complete the remaining mission, caravan and intelligence requirements from this checkpoint.

I compared these sixteen roadmap requirements against my English DOS installation. The executable fingerprint and DOSBox settings are recorded in the [reference procedure](CAMPAIGN_MISSIONS.md). The repository contains numeric outcomes, map digests and synthetic positions. The ordinary test suite runs without a DOS installation.

| Roadmap requirement | Behavior in FirstDawn | Comparison |
| --- | --- | --- |
| `civilization-selection` | Choose any of the fourteen leaders. Opponents use distinct competition slots and the palette of their selected identity. | Fourteen native rosters cover all seven pairs and games with three through seven participants. |
| `starting-sites` | Civilizations start on eligible sites with native spacing and settler counts. On the stock map, land regions after the largest fourteen share the final site counter. | Five stock maps, fourteen rosters, a tied 24-island map and a one-site map compare placement, failed searches and the remaining random state. |
| `starting-bonuses` | Geography and the selected leader determine extra settlers and advances. Starting gifts retain their origin across a save. | Native grant lists, starting units and post-grant random states are compared with the live new-game path and sparse-island cases. |
| `research-offers` | The chooser applies prerequisites, protects its first two eligible slots and applies the native rotation. Free grants advance the cycle and Future Tech can recur. | Ten saved DOS positions supply ordered chooser results, including subsequent free choices and the late fallback. |
| `calendar` | The turn advances through the original date bands, changes the research tally at the era boundary and accounts for a landed spaceship in the late calendar. | Twenty direct DOS transitions exercise step boundaries, the first AD turn, landing-dependent dates and late years. |
| `defeat-retirement` | Elimination ends the human campaign. Voluntary retirement and the difficulty deadline record their outcomes and allow the appropriate continuation choice. | Ninety human loss cases, sixty deadline cases and two retirement dispatches accompany SDL and campaign tests for defeat, retirement, continuation and same-date conquest. |
| `city-yields` | Workers collect food, shields and trade from the center and assigned tiles. Improvements, government, festivals, wonders and pollution apply in DOS integer order. | 4,664 native worked-square results and a two-tile city in all six governments cover rounding and the center, alongside the coastal resource campaign. |
| `city-buy` | The city quotes the selected product, checks disorder and funds, debits its owner and credits shields. Completion takes place in the city's production phase. | 657 native quotes and responses cover 28 units and 45 products. An exact-funds purchase carries through saving, completion and upkeep. |
| `city-maintenance` | Each city receives its income and pays eligible upkeep in physical city-slot order. Insolvency sells improvements in native order and the next city sees the resulting treasury. | 648 DOS finance cases cover exemptions, forced sales and barracks upkeep. Two cities stored in reverse slot order check a purchased improvement on its completion turn. |
| `zone-of-control` | Adjacent control is probed at departure and arrival. The first qualifying stacks are revealed even on civilian exemptions. Occupancy, cities and embarkation affect the gate. | Seven native ordered probe traces and the movement scenarios cover refusals, sightings, civilian missions, water, friendly occupants and the map seam. |
| `trireme-loss` | Exhausting a human trireme's moves rolls once before the coastal check, including with the Lighthouse. Passengers sink at sea and survive a loss in an island port. The Lighthouse grants extra movement. | Sixteen native owner, movement, shore and die combinations accompany move, GoTo, sentry, skip, island port, cargo and reload checks. |
| `global-warming` | Global pollution and previous events move the climate counter. A warning precedes the threshold. An event converts coastal and selected inland terrain and clears affected improvements. | Eleven native pressure and warning transitions and nine whole-map conversion digests cover the sequence and both edges of the stock map. |
| `embassy` | An eligible diplomat establishes a permanent embassy at no cost. The intelligence report uses the foreign leader, government, traits, treasury, relations and advances, with troop information at the two lowest difficulties. | Eighteen DOS mission cases cover capitals, barbarians, peace and repeat visits. Ten native dossiers compare visible advances, troops and traits for both second-slot identities at all five difficulties. The catalog check compares all fourteen personalities. |
| `investigate` | The diplomat opens the foreign city's read-only screen with the owner's exploration and garrison. Closing the visit spends the unit and returns to the map. | The native mission masks and dispatches are compared with SDL entry, attempted city commands, exit and save/reload. |
| `sabotage` | Sabotage consumes the diplomat without a fee or treaty change. It destroys production or eligible improvements. The signed high-word mask can destroy several industrial buildings together. | Thirty-six native cases compare buildings, shield stock and the final random state, including the last failed draw. Rival-turn tests cover peace, theft and fallback sabotage. |
| `caravan-wonder` | A caravan contributes its shield cost to a friendly wonder, including at home. The caravan is consumed immediately and the ordinary production phase completes the wonder. | Seven native stocks span zero, exact funding, surplus and the completion boundary. Campaign tests also cover delivery restrictions, reload and purchase of the balance. |

## Reproduce the comparisons

Run the local suite from the project root. The classic rules test uses the live game model. The foreign missions UI test drives the SDL mission selector and city screen. The purchase, finance, terrain, naval, lifecycle and retirement suites retain their individual DOS fixtures.

```powershell
.\build.ps1 -Test -Offline
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/foreign_missions.json
python tools/check_parity.py
```

In the foreign mission scenario, move the diplomat east into Babylon and choose Investigate. Exit the city to spend the diplomat. Restart the scenario and choose Establish Embassy to unlock Babylon's intelligence report.

The [roadmap](ROADMAP.md) tracks the separate setup and intelligence screens, diplomatic negotiations, rival strategic orders and the artwork for the endings.
