# Rival sea transport

In the twelve-turn Ur expedition, a sailing ship travels to a port, collects
two soldiers and a settler, puts them ashore and returns. The settler founds the
civilization's third city. The scenario uses the normal rival turn dispatcher.
[Play the expedition](../tests/scenarios/sea_transport.json)

## Port and passengers

The transport issues the call for passengers. It scores its civilization's
reachable coastal cities by wrapped distance. With stock rules, a candidate
region needs 16 defense. Another transport in the port adds 16 to the score.
An expedition posture subtracts one quarter of regional attack. Other postures
add 16. City planning slot breaks a tie.

A score within three times the request priority qualifies for a signal. An
expedition uses priority four and calls for a settler, defender and attacker,
in that order. Other postures use priority two and omit the role matching the
posture. Land units receive orders on their civilization's next assignment
pass. A task expires when the port changes hands or the ship leaves.

Three waiting land units qualify a docked ship to sail. One qualifies at sea.
A stack consisting entirely of settlers keeps collecting. Each ship carries
up to its own capacity. An expedition port retains one fortified unit plus
one per five population before releasing surplus guards. FirstDawn uses roster
slots to choose between eligible passengers and records each passenger's ship.
[Stock transport policy](../assets/data/rules.json)

## Sailing and landing

Larger ships can target foreign cities in the current turn's group of planning
slots, or a friendly city on a different island. Triremes skip those city
targets. For a frontier expedition FirstDawn chooses a reachable uncolonized
coast. Its weighted search handles wraparound, occupied water and coastlines,
and prefers fewer diagonal steps among equally short crossings. Selection of
a frontier in DOS uses random directional samples. Exact ship routes in the
original and the random stream on those routes remain open.

The default minimum landing area is five tiles. Two rows at either pole are
excluded. A ship stays offshore and issues the unload order. Each passenger
moves in its own roster slot. A passenger that has already acted waits until
the next turn. The ship waits for those passengers. Land movement, founding
and contact then use the usual game rules.

## Reference and validation

Controlled runs in the owned DOS executable covered seven stack combinations,
six port decisions and eight shore decisions. The stack and signal branches
are at unpacked image offsets `0x1758A` through `0x178D2`. The unloading
decision extends through `0x17B2A`. A port with regional defense 15 was
rejected. Raising defense to 16 enabled the call. Adding a second transport
could suppress that call. A five-tile shore at row 47 qualified and row 48
did not. Eligible cases returned the unload command and consumed the ship's
remaining movement. The runs supplied synthetic stacks and map lookups.

The game tests check these boundary cases and compare uninterrupted play
with loading after each turn, including the interval between two passengers
landing. A second run saves during first contact on the beach. Movement replay
also checks all three passengers on each sailing step. Escorts now respond to
water stations, fight and cover landings. The offshore trireme loss check in
the DOS image applies to the human owner. Original frontier routes and a
turn-by-turn comparison of a complete DOS voyage remain open. [Naval campaign](NAVAL_CAMPAIGN.md)
[Model tests](../tests/sea_transport.cpp) · [Reference cases](../tests/fixtures/sea_transport.json)
