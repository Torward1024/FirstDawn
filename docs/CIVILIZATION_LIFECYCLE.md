# Starvation loss and human defeat

Version 0.44 connects non-military city destruction to the existing rival
initializer and introduces a saved human defeat outcome. Military rival
[replacement](RIVAL_REPLACEMENT.md) and [knowledge reset](REPLACEMENT_KNOWLEDGE.md)
remain separate, independently tested phases.

## Non-military rival loss

After starvation destroys a city, check whether its owner still has another
city. Losing the last one invokes the same unit/exploration/diplomacy cleanup,
knowledge borrowing, candidate-search RNG and paired replacement/refusal as
ordinary military loss. A supported settler is removed before population is
reduced, as in the existing native food phase; that alone does not destroy a city.

The settler-production abandonment caller also checks for last-city loss. Its
native production rule preserves the last city, so ordinary abandonment of one
of several cities does not clear the civilization or the newly produced settler.

Native non-military callers pass the unattributed/barbarian slot as the attacker.
FirstDawn reserves owner zero for the human, so `captor: null` represents this
unattributed loss in `eliminations` and `replacements`. It grants no capture gold
or captured technology to the human. The current status notice reports collapse
without assigning an attacker; the original destruction popup remains open.

## Human survival and defeat

The original human-admission check tests the city census and the **settler**
census, not the total army. With no cities, a living settler still permits
rebuilding, including a sentry/fortified settler or one aboard a transport.
Military units alone do not prevent defeat. Foreign settlers do not count.
Modded founder types follow their JSON `found_city` capability.

Check this condition when the rival turn has completed and human control would
resume. Losing a city does not immediately erase the human's surviving units.
A pending diplomatic contact remains saveable and must finish before the outcome
is committed. Once defeated, all model orders are rejected and automatic turns
stop. Saving, loading and starting a new game remain available in the application.

A localized summary window appears after any pending movement/combat replay.
It uses the configured new-game, load and exit bindings, with mouse actions for
the same choices. Queued Enter/Space and movement keys cannot resume play or
silently start a new game. Cancelling the new-game menu returns to the frozen
defeat state. This summary is a functional development interface; original defeat
artwork, animations and complete scoring/ending presentation are not implemented.

## Configuration and saves

`civilization_lifecycle` contains `non_military_loss` and `human_defeat`, both
enabled in the standard JSON rules. They apply to the native-world campaign;
development-generator fixtures retain their previous isolated behaviour. Missing
policy fields are not invented by the parser; the normal older-save suffix
migration adopts the current policy block when the whole block is absent.

A terminal save contains `outcome: {"kind":"defeat","turn":"101"}`. The turn
uses exact unsigned serialization. Restore requires the current turn, the native
policy, no human cities/founders and no unfinished rival/contact/capture choice.
Unknown outcomes, inconsistent states and malformed unattributed histories are
rejected atomically. Older saves with no remaining human cities or settlers
reach the defeat check at the next human admission. Legacy conquest saves use
their permanent rival loss history. New game clears the result.

## Native evidence and scope

Root `0x15E13..0x15F98` clears and scans the unit census. Only live type-zero
settlers increment `7FE8 + 2*owner`; their activity flags do not exclude them.
Root `0x02558..0x02597` checks human `6AE6` cities and `7FE8` settlers. With both
zero, it calls overlay `02:1523` and writes **-1** to `EB68`. Disassembling through
the `INT 3F` overlay call as ordinary instructions gives misleading boundaries.

Root `0x0D865..0x0D8C1` removes a supported settler or reduces population, destroys
a zero-population city and calls `05:0E67(owner,0)`. The corresponding settler
production caller is `0x0E797`; its last-city guard is `0x0E715..0x0E72E`.

`tests/fixtures/lifecycle_outcomes.json` records 90 actual native census/defeat
cases and 18 starvation callback cases on synthetic state. Strength/map/sidebar
and ending-display services are adapted; the census classification and defeat
branches execute. Existing native food/replacement fixtures validate those phases
independently. Model tests cover frozen orders, supported/carried settlers, saved
contacts/results, legacy migration, malformed data and exact wide counters. Five
added SDL paths cover early/late starvation and replay/zero-duration/reloaded
defeat, including new-game cancellation and repeated confirmations.

Version 0.46 applies eligible capital splits, including slot reuse across
generations, and retains the earlier elimination and replacement entries.
Version 0.47 closes the round and shows the conquest total when the last
surviving rival permanently falls. Precise owner/city phase interleaving,
barbarian cleanup, space victory and original ending artwork remain open.
Version 0.48 adds voluntary retirement and saved continuation at the calendar
deadline. [Retirement and continued play](RETIREMENT.md)
[World conquest](CONQUEST.md)
[Capital capture](POWER_AND_CIVIL_WAR.md)
