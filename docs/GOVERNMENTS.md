# Revolutions and government choice

Version 0.36.0 delivers voluntary human revolutions and a playable government
chooser. Full government-transition and government-screen parity remain partial.
SCRP and its pinned revision are unchanged.

## Playable behavior

Open GAME by clicking its map header or pressing the JSON-bound F10 key. Select
REVOLUTION! and confirm Yes; No is the default and Escape cancels without changing
the game. The menu also exposes the existing tax/luxury controls, save and quit.
Retire closes the current campaign. Find City and Options remain in the roadmap.
[Retirement and continued play](RETIREMENT.md)

A confirmed revolution sets the human government to Anarchy. Normal unit/city
interaction remains available while waiting. At the next eligible owner boundary,
the government chooser becomes mandatory: world orders and extra turns wait for
a valid choice. Only available governments appear, in the rules catalog order;
Anarchy is excluded. Existing prerequisite checks and Pyramids' all-government
effect determine availability. Pyramids' no-anarchy effect bypasses waiting.

Up/Down and Enter select; clicking a row also selects. The mandatory chooser
cannot be dismissed with Escape or Space. F5/F9 save and restore either the
waiting or mandatory stage. Resize/close remain available. Queued confirmation
keys are discarded on return, preventing an accidental extra turn.

Adoption immediately changes the government used by yields, support, happiness,
corruption and city finances. Human trade rates are retained. Anarchy suppresses
collected taxes and accumulated science through the existing finance/research
paths; food and production continue under its existing government effects.

## Original evidence and scope

The supported owned executable is identified in [parity.json](parity.json).
Its root `0x14F74..0x14FF0` checks Anarchy and the low two bits of the turn counter.
The ordinary voluntary human branch offers a government on the four-turn cycle;
the owned Pyramids query at `0x14FC2` also permits selection outside that boundary.
The corresponding human chooser starts at owned root `0x15409`. The original
menu's revolution confirmation requires its Yes entry, and the new government
list excludes Anarchy.

`tests/fixtures/government_phase.json` contains 64 independent phase decisions
from the owned code: 32 starting turns, with and without Pyramids. Tests also
cover prerequisites, all five selectable governments, existing economy effects,
continued unit movement, unchanged rates, save/reload, invalid-state rollback,
old rules, custom periods, disabled policy and maximum turn counters. Seven SDL
input replays exercise cancel/default-No, waiting/mandatory saves, selection,
Pyramids and the mouse path without original assets.

This restores the voluntary human branch inside the current atomic turn model.
Full native owner/city phase order and its exact economic timing are still open;
the numeric comparisons establish the selection gate, not complete turn parity.
Forced coups/overthrow flags, rival government decisions, discovery-time offers,
all diplomatic reactions, original revolution scenes/audio and pixel comparisons
for the complete menu/chooser remain separate backlog branches.

## JSON and saves

Optional rules policy:

```json
"government_transition": {
  "enabled": true,
  "period_turns": 4,
  "anarchy": "anarchy"
}
```

Absent/disabled policy disables the new command. The old reserved
`policies.revolution_turns` field does not control this native cycle. A basic
government with no prerequisites must remain available. Menu binding and normal
text are in game.json and localization catalogues.

`Order::Government` / scenario `government` takes `name: "revolution"` to begin,
then an available government ID to adopt after the choice opens. Saves retain
the existing `government` field and add optional `government_transition:
{"ready": false}` while waiting, or `{"ready": true}` while choosing. Completed
transitions omit this object. Invalid types, owners of the effect, unavailable
pending choices and incompatible state combinations are rejected atomically.
Compatible old saves adopt the optional policy without starting a revolution.
