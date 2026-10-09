# Changelog

## [Unreleased]

## [0.2.0] - 2026-10-09

- First game loop: settler, eight-direction movement, exploration, turns, founding
  and naming a city, save/load.
- World, terrain and unit parameters in JSON. Map, entity, population, money, turn
  and city-name caps are separate `limits.json` fields; `null` means no gameplay cap.
- Layered original map graphics: ground and ocean, connected terrain variants,
  coast quadrants, river connections and mouths.
- Corrected settler binding and scene palette. Civilization colors remap palette
  indices simultaneously; transparency preserves the separate black color.
- City background, icon, original FONTS.CV population digits, and independent
  garrison/wall frames. Sleep, fortify and construction commands remain future work.
- Synthetic codec, state, limit, mod and visual-binding checks, console scenarios,
  a tile catalogue, JSON schemas and VS Code profiles.
- English documentation, comments and service text throughout FirstDawn.
- A hidden memorial easter egg for my father, George Rudnitskij.

The generator and interface are development scaffolds. Economy, production, AI
and combat are not implemented; full parity with DOS Civilization is not claimed.

## Shared engine extraction - 2026-10-09

- Moved the complete SCRP runtime into its own public repository.
- Games use an exact commit in `scrp.lock.json`, synchronized automatically.
- Removed embedded engine implementations and legacy fallback paths.
- The game executable and runtime DLLs are built into the project root.
- Updated builds, CI, VS Code settings and documentation.

## [0.1.0] - 2026-10-09

Initial resource laboratory, before playable game state.

- Extracted shared SCRP JSON/VFS facilities from Scrapheart.
- Added indexed images, BMP export and an SDL2 window module.
- Implemented Civ1 PIC v3/PAL adapters: LZW, RLE, X0/X1 and M0.
- Added gallery, resource verification and JSON setting overlays.
- Added PowerShell/CMake builds, synthetic tests and CI configuration.
- Added local resource fingerprints and Git repository boundary checks.
- Connected Scrapheart adapters to shared JSON/VFS APIs.
- Documented architecture, original resource research and reproduction milestones.

Validated locally on Windows: 106 PIC, 10 MAP and 38 PAL files. At this milestone,
gameplay, original MAP/SVE import, audio, fonts and game screens were not available.
