# Diplomatic meetings

Version 0.37.0 adds ordinary bilateral peace proposals, tribute and static native
leader scenes to the 0.35 reception path. Full diplomacy remains partial.
SCRP and its pinned revision are unchanged.

## Playable flow

An eligible human land encounter stops before combat for an emissary's Yes/No
request. Double-clicking a visible foreign land unit is another entry. No is a
refusal to receive the emissary; it does not execute the interrupted movement.
The player retries movement explicitly after the meeting.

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

`Audience` / scenario `audience` uses `dx` for the foreign owner and `name` for
`request`, `receive`, `decline` or `leave`. `Peace` / scenario `peace` answers the
current quote with `name: "accept"` or `"reject"` and the same owner in `dx`.
It is not yet a complete remote communication or treaty-breaking command.

Schema-3 saves retain the earlier contact/audience fields. Contact history can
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

The numeric oracle covers clean bilateral relations without late hegemonic or
third-party/grudge flags. The game adapter uses current land components and actual
unit forces; native hidden city-reserve caches/rankings and full observer masks
are not restored. Technology exchanges/counteroffers can precede or follow peace
in the original and remain open, along with diplomatic reputation, alliances,
treaty breaking, Chieftain city-stack cleanup and rival government-change effects.
Greeting/animation RNG and full native owner scheduling are not claimed by these
isolated assessment comparisons.

Next: ordinary sight/rival contact detection with resumable owner phases. Further
negotiation branches remain in the complete [ROADMAP.md](ROADMAP.md).
