# Tactical rival land attacks and action replay

Version0.39 extends this tactical slice with [ordinary rival occupation](RIVAL_OCCUPATION.md).
[Ordinary city missions](RIVAL_MISSIONS.md) now approach distant targets with
saved local/fallback routes. Complete native routing and strategy remain open.

Version 0.34.0 extends the garrison/patrol slice with favorable adjacent attacks
for military land roles 1 and 2. City-defense retention still runs first. Eligible
surplus troops compare adjacent occupied targets, then use the existing combat
resolver. Surviving attackers stay on their origin cell, spend movement and can
make another eligible attack or move. A unit with insufficient remaining thirds
cannot attack. Removed troops are looked up again by ID; city destruction can
remove supported units whose turn slots have not yet run.

## Native numeric path

The estimator evaluates selected defender strength using terrain, fortification,
fortress/wall replacement, veterans and partial movement. Its integer ratio is
computed before the later combat difficulty modifiers. Defender selection is
shared with actual combat rather than approximated from the first unit.

The tactical score multiplies this estimate by enemy stack cost plus one, divides
by the **attacker's** cost, then applies city, offensive-posture and supporting-force
multipliers in native order. Scores at or above the configured threshold gain
the favorable weight; the native unfavorable penalty is compared separately.
This integration selects favorable attacks only. Native rare bribery, forced
poor-odds choices and strategic escape/target branches remain outside the slice.
Stock shield costs convert to native cost units; modded sub-unit costs clamp to
one. Checked arithmetic rejects overflowing modded decisions atomically.

Owned root `0x1A19E..0x1A439` supplies estimate arithmetic; root
`0x18C88..0x18E3F` supplies tactical preference. The executable identity is in
parity.json. Isolated execution produces 192 estimate cases and 160 scores with
adapted map/stack services. These fixtures verify arithmetic, not the complete
native dispatcher, observer masks or exact global random-call order.

## Peace and scope

Optional saved/scenario `peace_treaties` entries are sorted distinct owner pairs,
for example `[[0,3],[2,4]]`. Duplicate, reversed, same-owner and invalid pairs
reject the whole restore. A recorded peace blocks ordinary attacks and empty-city
occupation. A pair without recorded peace is eligible for the hostile target
branch, matching the inspected native peace-bit exclusion. This is a minimal
state foundation: contact dialogs, agreement creation/breaking, attitudes,
reputation and the Peace command are still missing. No diplomatic UI is implied.

Land troops avoid attacks on exposed aircraft they cannot intercept. Empty
foreign-city entry remains excluded from the rival dispatcher: full owner-aware
occupation/spoils/research handling follows separately. Existing combat can reduce
or destroy a defended city and remove its supported troops. Barbarians, naval/air
planning, long-range land targets, full ZOC/escape handling and exact owner phases
remain open.

`rival_attacks` in rules.json configures enablement, movement eligibility, estimate
scale, cost units, threshold, weights and multipliers. Missing/false disables
attacks while retaining the earlier peaceful policy. Compatible saves receive the
new optional policy; matching state remains schema 3. Land headings and owner
exploration retain deterministic continuation across saves.

## Presentation and saving

Each atomic opponent turn produces sparse, transient unit/city presentation
changes. The view reconstructs the preceding map and plays visible movement,
founding and battles in order using existing art. Interpolation uses the existing
motion helper. Battle participants, losses and city changes remain on screen for
the configured interval, with a target flash and localized outcome. Hidden actions
advance without messages, delays or camera jumps; development Reveal can show them.

This is functional feedback. Original explosion frames, sounds, exact flash timing,
observer-mask visibility, terrain-improvement timing and full native phase/HUD
presentation still require comparison. The current renderer is not claimed to
match the original combat sequence pixel-for-pixel.

Movement/battle duration and flash interval are in game.json. Disabling durations
skips their presentation. Resize and quit work during replay. Commands wait until
replay ends; Space/Enter/end-turn input during opponent playback is discarded to
avoid an extra turn. Production/research attention follows the replay.

The game model has already completed its transaction before replay starts. The
transient visual queue is not serialized. Quick save waits at the same input boundary as
ordinary movement and saves the completed model state; loading resumes that state
without replaying an old battle. Saving halfway through a visual effect is not a
separate model phase. All rule/state/presentation bindings remain in FirstDawn;
SCRP and its pin are unchanged.

## Regression coverage

Model checks cover the 352 native numeric cases, chosen defenders, movement
eligibility, garrison priority, peace persistence/rejection, hidden battles,
disabled policy, city destruction with pending unit slots, checked-overflow
rollback and sparse replay reconstruction. A generated game with Rome and research
runs 100 turns with periodic save/reload continuation; its checkpoint reaches
18 cities and 16 battles. Three SDL replays cover visible combat, hidden combat,
disabled animation, deferred saving and duplicate turn-input suppression.

`tests/scenarios/rival_attacks.json` prepares an interactive encounter; end the
turn to watch it. `rival_attacks_replay.json` resolves the prepared encounter for
simulation or final native-art inspection. Full original AI, diplomacy and combat presentation
remain partial. Next delivery is first contact/peace flow, then distant land
targets and rival city occupation.

Local validation: CTest 67/67, required PowerShell test/game builds, full stock
rules/game schema validation, backlog checks and native-art render smoke pass.
CI status is tracked separately from these results.
