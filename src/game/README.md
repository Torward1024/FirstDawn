# Game modules

`Game` holds pure C++ state and applies movement, exploration, turn, skip and
found-city commands. JSON scenarios and save/restore work without SDL or original
resources. Entity IDs, turns, money and city population use exact unsigned 64-bit
storage. Caps are supplied by the separate JSON Limits adapter.

`MapArt` uploads decoded original indexed atlases, applies scene palettes/remaps,
and draws JSON-selected layers and original population digits. `Play` connects
SDL events to commands, selection, the viewport, dialogs and local capture.

The world generator and UI are development scaffolds. City economy, production,
combat, research, diplomacy and AI remain future work. Unit sleeping/fortified
activity and city walls persist and control independent city frames; orders for
those states are not yet exposed. The memorial screen is presentation only.

Commands return notice keys/arguments for SCRP Localization. Native UI font roles
and Unicode slot mappings are visuals.json data. City-name input/save validation
uses shared UTF-8 helpers; game state and identifiers do not depend on language.
