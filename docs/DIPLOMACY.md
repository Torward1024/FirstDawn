# Diplomacy, espionage and caravan trade

FirstDawn 0.76 completes the fifteen requirements in this roadmap package. Four earlier comparisons covered embassies, city investigation, sabotage and wonder deliveries. This release completes the other eleven. [Requirement inventory](PARITY_STATUS.md)

## Meeting a ruler

An emissary can interrupt a move or a rival turn. Yes opens the audience, No sends the envoy away, and Check Intelligence opens the foreign dossier when an embassy exists. Dismissing that dossier returns to the same emissary. A diplomat who visits a foreign city and selects Meet with the ruler has already requested the audience. The diplomat spends its remaining movement and enters the court directly. An automatic contact normally waits sixteen turns. Signing a treaty adds another sixteen. A diplomat can visit sooner.

Regional forces, power rankings, personality, past hostilities, nuclear forces, third parties, government, and the two treasuries affect the conversation. The player can trade or concede advances, exchange money, sign or break peace, receive a gift, answer demands about a third party and hire the ruler to fight another nation. The Senate can overrule the refusal of a peace offer. Paying a demand, signing and ending a meeting are separate decisions. Saved proceedings preserve charges, agreements and the interrupted turn. [Political decisions and council comparisons](INDEPENDENT_TURNS.md)

During a technology exchange the ruler names the advance being taken. Press Enter, Space or Escape, or click to acknowledge the payment, then choose a discovery from the list at court. The entries follow descending DOS technology slots. Saving during the payment or the selection resumes that stage. The target list for a joint war also appears at court. [VGA and input comparisons](PRESENTATION.md)

Each ruler uses the font selected by the DOS audience. Speech starts at column 36 on the lower court backdrop, and the choice highlight remaps the stone colors beneath it.

The supported DOS audience has no map-exchange offer or separately timed ceasefire. A pre-existing alliance flag appears as ALLIED in the intelligence overview and clears when peace ends. The ordinary peace signature sets the peace bit. A paid invitation to fight a third party transfers the price and closes the audience. These distinctions follow the executed treaty handlers and the choices available in the DOS audience.

## Intelligence and field missions

The advisor lists living civilizations in physical slot order. It shows the player's own summary and marks foreign slots without embassies. A numbered INFO button or its number key opens the corresponding foreign dossier. The dossier shows traits, capital, government, treasury, diplomatic relations and known advances in descending DOS slot order. Chieftain and Warlord also show a troop count. Escape or a click returns to the overview. Establishing an embassy opens its dossier directly.

The city menu offers embassy, investigation, theft, sabotage, revolt and audience in DOS order. Ineligible choices are dimmed. The original price arithmetic divides before multiplying. An isolated unit may desert, with the target's treasury, distance to its palace and unit cost determining the quote. The diplomat survives a bribe. A capital resists incitement, and civil disorder halves a revolt's price. Under a treaty the player can pay twice the quote for subversion. Ordinary revolt breaks peace and leaves a grievance with the former owner. Defecting troops in the city and eligible neighboring squares enter the new owner's roster in their former physical order. Units inside another city keep their allegiance.

Theft starts at one random advance slot, scans all 72 slots with wraparound, grants the first eligible discovery and consumes the successful diplomat. An unsuccessful human search leaves the diplomat available. A city supplies one successful theft. Under peace, the player must confirm the breach. Republic and Democracy can veto the order before the treaty, diplomat or random state changes.

## Caravan accounts

A caravan entering a foreign city makes its delivery immediately. A suitable domestic city offers the choice to continue moving, establish a route, or contribute to a wonder under construction. The receipt names the goods, home city, destination and revenue. Eight goods cycle by the caravan's roster slot. All eight use the same payment calculation.

The payment uses the home and destination cities' stored local trade from their last city calculation. The distance bonus, the original packed-region lookup, domestic discount, and destination knowledge of Railroad and Flight are applied in the original integer order. A delivery pays the same amount into the owner's treasury and research. It consumes the caravan, even when a duplicate destination or a weak trade bid leaves the route list intact. The home city has three slots. Foreign partners count double in the replacement comparison, and equal value leaves an established route in place. City INFO shows recurring income. [City accounts and INFO](CITY_SCREEN.md)

## Original presentation and comparisons

The game loads the local KING, BACK and GOVT pictures and palettes. Fourteen portraits use seven court layouts. The ruler's physical slot and power ranking select the council figures. The king supplies palette entries 64 through 143. Eye, mouth and council patches update independently. English diplomatic speech is read from the local KING.TXT sections. Translated text and UI choices use the active locale. Animation uses a presentation clock so frame rate does not change a saved campaign's random state.

| DOS routine or resource | Compared results |
| --- | --- |
| Diplomat overlay 22 | 27 bribery quotes, 36 revolt quotes and 20 theft searches, including the final random state. |
| Root delivery routine at 0x14CD0 | 64 payments to both treasury and research, and 48 three-slot route tables. The tests include empty slots, ties, duplicates, zero cached trade and foreign weighting. |
| Audience overlay 6 | Draw callbacks at 0x21AC and 0x2362 supplied coordinates and sprite selections for 98 combinations. Two complete 320 by 200 court frames per combination compare the SDL rendering against those original draws using local art. Each frame also checks the two palette changes underneath a selected answer. The audience font selection at 0x180F supplies the typeface for each of the fourteen rulers. |
| ISOUND.CVL | All 14 motifs, 14 anthems and the threat cue compare with the driver's per-interrupt PIT output. Both the number of periods and the stream fingerprint are checked. |

CI compares numeric DOS results without the original game. With the supported licensed installation, the following commands also compare the court pixels and speaker output. The source executable identity is in the [parity inventory](parity.json).

```powershell
.\build\cmake\firstdawn_peace_ui_tests.exe Source_Resources
.\build\cmake\firstdawn_unit_orders_tests.exe Source_Resources/ISOUND.CVL
.\build\cmake\firstdawn_air_orders_ui_tests.exe --embassy Source_Resources
.\firstdawn.exe --verify --resources Source_Resources
```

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
Rival councils and the land, air and shipping observation cases are covered in [Independent turns](INDEPENDENT_TURNS.md).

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
The diplomat order uses the adjacent city and the visiting unit. A hostile action can end peace subject to the government and mission rules.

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

## Earlier DOS comparisons

The supported owned executable hash is in [parity.json](parity.json). Contact
eligibility is owned root `0x156CD..0x156DE`; bilateral contact is recorded at
`0x1574D/0x1575A`. Owned overlay 6 provides regional pressure (`0x008F..0x01F5`),
nuclear/mercy/price branches (`0x02A0..0x04B1`), rival-council gate
(`0x05B3..0x0606`), tribute/signing (`0x0964..0x0D2A`) and treaty deferral
(`0x1A99`). The portrait mapping is in the owned data table at `DS:38E8`.

The peace model suite compares 192 independent native assessments and tests treaty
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
