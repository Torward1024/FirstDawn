# Roadmap

My first goal is complete reproduction of DOS Civilization. Expansions follow
verified original behaviour, with parameters and caps exposed as JSON.

## Available: first city (0.2.0)

- Pinned shared SCRP runtime and original resource laboratory.
- Settler movement/exploration, turn changes, founding/naming a city and saves.
- Layered terrain, native settler/city graphics and original population digits.
- JSON rules, visual bindings and optional limits; independent command scenarios.
- A memorial easter egg for my father, George Rudnitskij.

This is a development slice, not a complete game. The terrain generator and menus
are scaffolds. Text uses native fonts and localization. Sleeping/fortified
garrisons and walls have state and visual support but no gameplay commands yet.

## Available: localization and native fonts (0.3.0)

Shared language fallback, UTF-8, JSON plural rules, translated notices and original
map fonts are implemented. English is supplied; other languages provide catalogues
and any additional glyph resources they need. City-name editing preserves UTF-8.

## Next: establish an original reference

Identify the DOS build/localization, capture representative original screens and
turn sequences, and compare native terrain variants, palettes and city states.
Document confirmed behaviour separately from hypotheses. Add original UI font
layouts and original world/save import from MAP/SVE when their structures are known.

## City and civilization simulation

Reproduce worked tiles, food, shields, trade, growth, production and city screens.
Add settler roads, irrigation and mining; unit orders, transport and stacking.
Implement the original calendar, technology, government and happiness rules from
verified references rather than invented formulas.

## Complete game

Add combat, diplomacy, AI, wonders, advisers, Civilopedia, victories and sound.
Validate complete scenarios against the identified DOS version. Original resource
files remain supplied by the user throughout this work.

## Extensions after parity

Add optional expanded rules, larger worlds and new content through JSON and mods.
Create an original open source asset set. Keep generic facilities in SCRP and
Civ-specific behaviour in FirstDawn.
