# The convoy from Ur and the attack on Ostia

You command a Roman ironclad near the island Babylon wants to settle. Press
Enter to end a turn. Use the arrow keys or numeric keypad to move the ironclad.
The left bracket key saves and the right bracket key loads. Both scenarios use the stock rules and seed 1.

```powershell
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/naval_convoy.json
.\firstdawn.exe --seed 1 --civilization romans --civilizations 3 --scenario-start tests/scenarios/coastal_assault.json
```

**Hold position at Ur.** A sailing ship calls at port for a legion, a phalanx
and a settler. On turn 14 all three are aboard. A cruiser wakes to answer the
ship's signal. By turn 16 it has sunk your ironclad. The three passengers land
in roster order, a new city stands on the eastern shore on turn 19 and the
transport is back at Ur on turn 22.

**Intercept the convoy.** End the first three turns. In 3440 BC (turn 13),
move the ironclad four squares west. Its last move advances the turn with the
default settings. If end-turn confirmation is enabled, press Enter. In 3420 BC
move northwest, then west into the loaded ship. The transport and its three passengers go down together.
The cruiser can still retaliate. The eastern shore remains unsettled.
An SDL keyboard replay checked this branch with the original graphics, automatic
end of turn and a quick save during the approach. The restored world matched
the model at each input checkpoint.

**Defend Ostia.** The Roman garrison faces a Babylonian battleship offshore
and cavalry on land. End the first turn to watch the bombardment and occupation.
The ship defeats the defender from the water. The city retains its population
during the shot and changes hands when the cavalry enters. The scenarios also
run headless with `--simulate`. [Convoy](../tests/scenarios/naval_convoy.json) · [Ostia](../tests/scenarios/coastal_assault.json)

## Orders and routing

A transport with at most three movement thirds remaining can request a fixed
water station halfway to its destination. An offensive landing requests a
station at the ship's actual berth. Priorities are 3 and 5. On the next
planning pass, ordinary role-3 ships compete for those stations using the
shared mission table. A field sentry can take the order. A sentry in port
stays there. Requests outlive their sender until that planning pass.

En route, a warship checks for adjacent targets after every step. Treaties,
defender strength, stack value and terrain determine whether it attacks.
Submarines engage at sea. Other armed ships can fire on occupied land from
the water. The default improved routing also uses current friendly sightings
to reach a firing position and handles the shortest crossing of the map seam.
A ship without an order or contact can scout a frontier coast and patrol open
water. [Frontier scenarios and DOS comparisons](NAVAL_PATROL.md)

`rival_fleet` in `assets/data/rules.json` configures both priorities, the
remaining movement for the passage signal and the interception range in turns.
A range of zero keeps opportunistic adjacent combat. Saved games retain pending
signals and their recipients' coordinates. Classic routing uses the DOS
coordinate average at the seam and the region test for assigning a station.

## DOS comparisons

The following decisions were executed against the local unpacked DOS image
using synthetic rosters, terrain lookups, movement and random results.

| Decision | DOS image offsets | Independent cases |
| --- | --- | --- |
| Passage and landing signal | `0x17ADE–0x17B2A`, `0x17B55–0x17BD1` | 12 cases cover remaining movement, missing destinations, land, wrap and four landing postures. |
| Warship attack score | `0x18C88–0x18E3F` | 18 comparisons cover stack and attacker costs, city weighting, posture and the attack threshold. |
| Trireme loss | `0x7C73–0x7CB7`, `0x7D46–0x7E01` | 16 combinations of owner, movement, shore and die result. The exhausting human order draws before checking the coast, including with the Lighthouse. A rival ship skips the draw. [Timing and save coverage](CLASSIC_RULES.md) |
| Carrier movement | `0x6DF3–0x6FC3` | 12 single-passenger cases cover both owners, port and open water, active and sentried aircraft, and land passengers. |

Carriers take friendly aircraft from their square at sea. A sentried aircraft
can board in port. A carried plane refuels, appears in movement replay and can
fly off under its own orders. Original linked-stack ordering for mixed port
stacks, obstructed long-distance sea routes, battle visuals and audio still need
comparison. [Aircraft missions and fuel](AIR_CAMPAIGN.md). [Native observations](../tests/fixtures/naval_campaign.json) · [Campaign tests](../tests/naval_campaign.cpp)
