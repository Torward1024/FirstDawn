# Discovery origins and replacement knowledge

Version 0.42.0 adds persistent first-discoverer information and the knowledge
part of native civilization reinitialization. It is connected to the existing
late permanent military-loss path. Version 0.43 adds ordinary early military
replacement and new-start placement. Other initializer exceptions,
human defeat and complete initialization are still open.

## First discoverer

`discovery_origins` saves technology/owner records separately from current
knowledge and turn-zero starting bonuses. The first successful acquisition after
turn zero records its recipient. Later research, capture or Great Library grants
retain that owner. Turn-zero grants and attempts to grant an already held ordinary
advance leave the table unchanged. Future Tech can record its first recipient;
its subsequent repetitions retain that origin.

Owner 0 identifies the human in FirstDawn. The original uses civilization slots
1 through 7 and reserves slot 0 for barbarians; native fixture adapters account
for that difference. An origin identifies the owner slot, not a dated civilization
identity. Version 0.72 records how each recipient acquired its advances and renders the discovery using the preceding era. Other global status bits remain open. [Opening campaign comparisons](STARTUP_CAMPAIGN.md)

Eliminating an owner does not erase its historical origins. History does not grant
knowledge or independently obsolete wonders: the native wonder query scans current
knowledge in all owner slots, including eliminated slots.

## Connected late-loss behavior

After clearing the defeated rival's previous knowledge, the game visits the JSON
research order. A nonrepeatable advance is eligible when the human currently holds
it and its known first discoverer is another owner. Each eligible advance consumes
one native scaled Microsoft RNG draw; the stock rule grants it on `Random(2)==0`.
Unknown origins, human-first advances, unheld advances and Future Tech consume no
draw. Original reserved IDs remain gaps in the research order.

Granted knowledge remains in the eliminated owner's slot. It uses the existing
discovery path, including Great Library propagation. The failed replacement's
research-count base is zero, rather than the active civilization's initial base.
Diplomacy, units, exploration, treasury and economic state remain cleared. The
owner stays eliminated and cannot meet or act again.

Human capture finishes its saved technology choice first. That grant preserves
an existing origin or records the human if this is the first post-turn-zero grant;
the subsequent borrowing step uses the resulting state.

`replacement_knowledge` in `rules.json` owns `enabled`, `random_range`,
`winning_value` and `initial_advance_count`. The latter supports exact wide
counters. Invalid rules, inconsistent borrowed knowledge and overflow reject
atomically. The normal and saved-contact paths share this implementation.

## Compatibility and remaining work

Older saves without provenance migrate observable non-starting knowledge as an
unknown origin (`null`), never an invented discoverer. Unknown entries remain
unknown after later acquisition and are excluded from borrowing. Lost historical
information cannot be reconstructed. Existing valid older elimination saves
contain no borrowed knowledge and still load. A borrowed eliminated slot requires
consistent provenance in new saves. Scenario setup can explicitly seed or clear
`discovery_origins`; changing current knowledge alone preserves history.

Owned root `0xCA63..0xCADD` and `0xCEA2..0xCEBE` establish the turn-zero,
already-known and first-owner gates. Overlay 05 `0x094F..0x09BE` supplies the
complete borrowing loop. The wonder lookup at root `0x13B3B..0x13B93` checks
current knowledge rather than the origin table.

`tests/fixtures/discovery_origins.json` contains 64 native grant-metadata cases
and 64 complete borrowing loops on synthetic state. Grant presentation/wonder
services are bypassed; borrowing adapts knowledge/grant services and the previously
verified RNG. Model tests cover all 67 eligible ordinary advances, Future Tech
exclusion, save/load, capture-choice continuation, the Great Library, malformed
history, legacy migration, wide counters and rollback on overflow.

Version 0.43 connects the same borrowing loop to [early military replacement](RIVAL_REPLACEMENT.md).
Candidate search, late-refusal draws and paired identities are now delivered.
Successful spawning retains borrowed knowledge as a count-exempt starting package
and resets the default research count to one. Remaining status/source fields,
barbarian cleanup, civil war, phase exceptions and original ending screens
remain required for version1.0.0. Version0.44 connects [starvation and human
defeat](CIVILIZATION_LIFECYCLE.md) to saved outcomes.
