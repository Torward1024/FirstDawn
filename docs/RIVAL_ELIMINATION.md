# Late rival elimination

Version 0.41.0 implements the permanent military-loss branch for an active
non-human civilization after the original replacement window has closed.
This is a bounded part of civilization lifecycle, not complete elimination,
replacement, victory or defeat parity.

## Implemented behavior

After ordinary occupation or battle destruction of the last city, the game checks
the victim's remaining cities and identity. Human victims are excluded. The late
gate is strictly `turn > 350 - 50 * difficulty`, with zero-based difficulty.
The equality turn still belongs to the replacement window. Both values are in
`rival_elimination` in `rules.json`; wide turn counters do not wrap as DOS words.

An eligible rival loses every remaining unit, including homeless settlers,
ships and cargo. Its treasury, economy, research, knowledge, exploration,
embassies, contacts, bilateral treaties and cached regional postures are cleared.
Version 0.42 then applies [replacement knowledge](REPLACEMENT_KNOWLEDGE.md):
selected human-held advances remain in the eliminated slot with a reset research
count base. Their normal Great Library effects still apply. Historical origins
survive independently of current knowledge. Historical participants remain available
for names and reports. Destroyed or captured wonders retain existing history.

Human capture selects its acquired technology before this cleanup. When the
chooser is pending, `pending_elimination` saves the deferred loss; choosing the
advance completes cleanup atomically. Rival captors already choose their advance
synchronously. Ordinary capture rewards keep their previous owner-aware rules.

`eliminations` persists ordered victim/captor/turn records. Restore rejects
duplicate or human victims, invalid chronology, a captor already eliminated at
that point, live victim assets or leftover diplomatic/economic state. Queued
movement may retain deleted entity IDs; existing continuation skips them safely.
Removing a rival during a saved contact does not repeat its loss or rewards.
Older saves without history keep their recorded state; losses are not inferred
retroactively from a civilization having no cities.

Replay removes distant collateral units at the committed action boundary.
The localized status message appears after movement/replay and can be restored
from the persistent history. This is a status summary, not the original mandatory
destruction popup. Version 0.47 uses the final-rival condition to close the round
and display the conquest total after any captured advance. [World conquest](CONQUEST.md)

## Evidence and limits

Owned overlay 05, `0x0E67..0x0FCE`, checks city ownership and excludes the human
and barbarian owners. It removes every live unit slot and clears that owner's
world exploration bit before calling initialization at `0x07C2`. The latter's
`0x0CB5..0x0D0D` branch contains the difficulty/turn replacement limit.

`tests/fixtures/elimination.json` has 120 native age/identity/city gates and 16
native unit/visibility cleanup cases on synthetic state. External unit deletion,
text and display services are adapted. Model tests cover cash/knowledge ordering,
all unit classes, other owners, malformed and older saves, exact wide counters,
replay, a saved technology choice and a saved military/contact continuation.
Three added SDL cases exercise visible, hidden and zero-duration replay/save/load.
The independent CLI fixture uses scenario `turn` and `year` setup values to reach
the late branch without simulating centuries first.

Version 0.43 connects [military rival replacement](RIVAL_REPLACEMENT.md): early
ordinary military loss now searches for a new start and may introduce the paired
civilization. The candidate loop also consumes its native draws before late
refusal. Successful/failed replacement state and replay are covered separately.
Version0.44 adds [starvation loss and human defeat](CIVILIZATION_LIFECYCLE.md).
Remaining status fields, barbarian cleanup, precise phase interleaving, capital
civil war, original notifications and ending/score flow remain open.
The complete original lifecycle is still required for version 1.0.0.
