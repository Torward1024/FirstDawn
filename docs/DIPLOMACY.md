# Diplomatic meetings

Version 0.38.0 adds ordinary sight contacts and saved rival-turn continuation to
the 0.37 peace/tribute/leader scenes and the 0.35 reception path. Full diplomacy remains partial.
SCRP and its pinned revision are unchanged.

## Playable flow

An eligible human land encounter stops before combat for an emissary's Yes/No
request. Double-clicking a visible foreign land unit is another entry. No refuses
the emissary. A human pre-combat request does not
execute the interrupted attack; the player retries it explicitly after the meeting.

Receiving the emissary evaluates the ordinary regional/military pressure branch:

- An ordinary peace proposal defaults to Reject. Accept signs bilateral peace;
  the existing movement/attack and rival-planning paths honor that treaty.
- Republic/Democracy's Senate can overrule rejection of an ordinary peace offer.
  It does not force payment of rejected tribute.
- A demand for tribute requires strictly more cash than its quoted price. Payment
  transfers gold to that rival and opens a separate peace-signing decision. Paying
  tribute alone does not create a treaty; neither step is repeated after loading.
- An unaffordable hostile demand ends without an agreement. An existing peace pair
  is shown as an existing agreement rather than silently canceled.

The signed treaty or Senate response remains visible until acknowledged. Pending
reception, quoted tribute, paid tribute awaiting signature and signed confirmation
all survive F5/F9. World orders wait during the meeting. Up/Down and Enter choose;
Escape rejects the current proposal or returns from a confirmation. Mouse rows,
resize and quit work. Queued confirmations cannot answer a second dialog or end
an extra turn.

Normal contact eligibility uses 16 elapsed turns. Signing adds the native extra
16-turn deferral, giving the stock 32-turn automatic-contact interval. Exact
unsigned subtraction preserves this behavior near the maximum turn counter.

## Sight contacts and turn continuation

Ordinary land movement checks the adjacent directions for an eligible foreign
unit. A completed human step keeps its position and remaining movement while an
emissary is answered. Other eligible neighbors are offered in succession; closing
a meeting does not repeat the human step or imply an attack.

Rival settler and military processing can stop before a unit's next decision
or after a step reveals a contact with the human. The active owner's production,
budget and assignments have already run. Later civilizations still have their
city and movement phases ahead of them. Unit order, cursor, remaining movement,
visited cells, initial threat, regional postures and accumulated events survive
save/load. A reply resumes the interrupted unit. Later physical slots finish
the outgoing year. Earlier slots act in the new year before the player's cities
and units take their turn. A second emissary can therefore arrive in a new year.

Visible actions committed before a meeting replay first. Its reply can produce
another replay segment. Loading resumes the model checkpoint without replaying
old actions. Research and production attention wait until the turn finishes;
queued confirmations and duplicate Yes/No clicks cannot answer the next emissary.
While an emissary is on screen the sidebar keeps the save/load controls and
hides the unit and end-turn prompts.

Each exposed segment is transactional. A rejected reply or failed continuation
keeps its previous checkpoint. Earlier committed city work is retained across a
meeting. Settlers, sentries and military units check for contact in roster order.
AI-to-AI meetings and full per-unit observer masks remain open. The current human-facing
entry still requires a visible foreign land unit; all airborne, naval and port/cargo
contact exceptions have not been integrated.

## Leader artwork and palettes

JSON binds all fourteen civilizations to their owned KINGnn.PIC/KINGnn.PAL files.
The original portrait region is `(181,67,139,133)`, displayed at `(90,0)` in the
native 320x200 scene. BACK files follow government and Invention-era bindings.
The scene stays at native logical scale inside an expanded canvas.

Background and leader textures retain their appropriate palettes independently;
applying a leader PAL to the backdrop would replace its colors with unused
palette entries. A synthetic PIC/PAL SDL regression checks actual background and
portrait pixels without original assets. Source pictures remain read-only/local.

This is static presentation. Ranked guards, leader/greeting animations, original
sound, every royal title and whole-scene DOS pixel comparisons remain open.

## Rules and persistence

`diplomacy` controls reception and its base interval. Optional `peace_meetings`
controls assessment enablement, first-contact divisor, price divisions/steps,
mercy factors, power ratio, treaty deferral and Senate governments; see
[rules.json](../assets/data/rules.json). These are native demand-formula parameters,
not treasury caps. Currency/unit/city limits remain in limits.json and default
to unlimited. Normal texts and scene bindings remain in JSON.
Optional `contact_scheduling.enabled` enables the automatic sight/phase path;
older compatible rules adopt it without starting a turn or creating a contact.

`Audience` / scenario `audience` uses `dx` for the foreign owner and `name` for
`request`, `receive`, `decline` or `leave`. `Peace` / scenario `peace` answers the
current quote with `name: "accept"` or `"reject"` and the same owner in `dx`.
It is not yet a complete remote communication or treaty-breaking command.

Schema-3 saves retain the earlier contact/audience fields. Automatic meetings add
`sight_probe`. Paused rivals save `pending_turn` with the active `owner_slot`,
unit phase, queue, path, regional postures and events. Older saves without an
owner slot finish the global queue once. Restore rejects another owner's queued
unit or regional posture, human units in rival queues, wrong probes/cursors,
impossible neighbors and malformed paths/events before publishing any state. Contact history can
add exact `defer_turns`; a received audience can add `offer` and tribute `gold`.
Offers are immutable through save/load. Validation rejects bad types/owners,
inconsistent peace/confirmation stages, invalid tribute and impossible pending
choices atomically. Old received summaries without an offer remain dismissible;
compatible old rules adopt the optional policy without granting a treaty.

## Evidence, validation and remaining scope

The supported owned executable hash is in [parity.json](parity.json). Contact
eligibility is owned root `0x156CD..0x156DE`; bilateral contact is recorded at
`0x1574D/0x1575A`. Owned overlay 6 provides regional pressure (`0x008F..0x01F5`),
nuclear/mercy/price branches (`0x02A0..0x04B1`), rival-council gate
(`0x05B3..0x0606`), tribute/signing (`0x0964..0x0D2A`) and treaty deferral
(`0x1A99`). The portrait mapping is in the owned data table at `DS:38E8`.

The new model suite compares 192 independent native assessments and tests treaty
responses, Senate, tribute balances, overflow rollback, saved stages, old states
and maximum turn counters. Six independent SDL replays cover signing, rejection,
Senate, paid tribute and continuation; the rendering regression checks palette
isolation. A command-line scenario verifies signing and subsequent attack denial.
Earlier reception tests retain 36 native gate cases and six SDL paths.

Owned root `0x8BA7..0x8C18` provides the adjacent contact domain/land gate;
36 isolated cases execute those branches with terrain queries adapted. The
contact model adds 251 checks including a saved mid-movement RNG comparison with
an uninterrupted turn, multi-owner pauses and atomic malformed-state rejection.
Four SDL continuations cover pending/chained/signed states and movement replay;
a CLI scenario closes two rival meetings and completes exactly one turn.

The numeric oracle covers clean bilateral relations without late hegemonic or
third-party/grudge flags. The game adapter uses current land components and actual
unit forces; native hidden city-reserve caches/rankings and full observer masks
are not restored. Technology exchanges/counteroffers can precede or follow peace
in the original and remain open, along with diplomatic reputation, alliances,
treaty breaking, Chieftain city-stack cleanup and rival government-change effects.
Greeting/animation RNG and full native owner scheduling are not claimed by these
isolated assessment comparisons.

Ordinary adjacent [rival occupation](RIVAL_OCCUPATION.md) is delivered in0.39.
Ordinary city targets and saved local/fallback routes are integrated in0.40.
Version 0.57 saves the shared land route field when a marching army meets the
human. Other mission sources, full dispatcher visibility and remaining
negotiation branches stay in the [roadmap](ROADMAP.md).
