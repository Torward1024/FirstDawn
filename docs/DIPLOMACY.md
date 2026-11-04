# Diplomatic reception

Version 0.35.0 implements the emissary reception slice, not complete diplomacy.
The shared SCRP runtime and engine pin are unchanged.

## Playable path

An eligible human land unit attempting to enter a visible foreign land-unit tile
opens the reception before combat. Double-clicking a visible foreign land unit
opens the same request explicitly. Ships, aircraft, hidden units and transported
cargo do not provide this entry. A pending captured-technology choice takes priority.

The request uses the original emissary question and Yes/No choices. Enter confirms,
Up/Down selects, Y/N answers, and Escape declines. Receiving the emissary opens a
development summary showing the civilization, leader, government and current treaty
state. Enter/Escape or End audience returns to the map. This summary does not claim
the original king scene, animation or negotiation behavior.

The interrupted movement is not executed by an answer. The unit's position and
movement points are unchanged; the player may retry the movement explicitly.
Declining or ending an audience records contact and its turn. Further automatic
reception attempts are eligible after 16 turns, including after a refusal.
Receiving an emissary does not grant peace, spend money, exchange advances or
change the existing peace pairs. The Peace command remains unsupported.

World orders and automatic turn changes wait while the audience is open. F5 saves
and F9 reloads either stage. Resize and quit remain available; queued modal
confirmations are discarded on return so they cannot finish an extra turn.

## Rules and persistence

Optional `rules.json` policy:

```json
"diplomacy": {"enabled": true, "contact_interval_turns": 16}
```

An absent policy or `enabled: false` disables reception. Text is in the localization
catalogue. Model/scenario command `Audience` / `audience` uses `dx` for the foreign
owner and `name` for `request`, `receive`, `decline` or `leave`. This is a reception
adapter; it is separate from the still-missing original Peace command.

Optional schema-3 save fields are `diplomatic_contacts`, an array of
`{owner, turn, received}`, and `audience`, `{owner, received}`. In history, `received`
means an audience was previously accepted; in the pending object it selects the
summary stage. Owners, timestamps, types, duplicates and stage availability are
validated atomically. Older saves adopt the optional policy without changing their
map, RNG or balances. Contact counters use exact unsigned 64-bit serialization.

## Evidence and validation

The supported owned executable is identified in [parity.json](parity.json).
Root `0x156CD..0x156DE` tests the contact bit and compares elapsed turns with 16;
`0x1574D` and `0x1575A` record bilateral contact even after a refused reception.
The owned overlay 6 supplies the emissary question and reception branch.
Thirty-six independent numeric cases cover unseen/known contact and the 15/16/17
turn boundary at several starting turns. The widened counter is also tested near
its maximum; original signed counter overflow is not reproduced.

`tests/diplomacy.cpp` covers pre-combat interruption, absence of hidden combat,
accept/refuse/return, modal command rejection, malformed-save rollback, old saves,
disabled policy and saved continuation. `tests/diplomacy_ui.cpp` replays six SDL
input paths without original assets: pending/received saves, refusal by key,
Escape or mouse, and return with duplicate confirmation protection.

## Still open

- Contact triggered by ordinary sight/exploration or during rival phases, with
  native owner scheduling and resumable movement.
- Original leader scenes, reception/greeting variants, intelligence and animations.
- Native attitude/strength evaluation, peace/war offers, Senate intervention,
  treaty breaking and reputation.
- Technology, money, map, tribute and alliance negotiations and AI diplomacy.

The broader contact and diplomacy-screen requirements remain partial. The active
queue is in [ROADMAP.md](ROADMAP.md).
