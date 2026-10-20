# Restoring the complete original game

My target for 1.0.0 is the full original Civilization: rules, opponents, every
screen, graphics, input, sound and complete games. Feature priorities determine
the order of implementation; none of these areas is optional.

## One inventory

[parity.json](parity.json) is the machine-readable backlog.
[PARITY_STATUS.md](PARITY_STATUS.md) is its generated, ranked view. Each requirement
has a stable ID, status, work package and acceptance condition. Implementation and
test paths identify existing foundations; evidence anchors identify inspected
original behavior. A test file's presence does not prove complete native parity.

The inventory explicitly covers all current technology, unit, product,
civilization, terrain and government IDs, all catalog effect keys and all declared
commands, including unsupported commands. New entries cannot silently escape the
inventory: CI compares it with rules.json and the command enum.

Statuses:

- `verified`: the stated behavior has native evidence, regression coverage and a
  recorded original comparison. Broad systems must satisfy every acceptance clause.
- `partial`: some behavior or presentation exists, but the full contract is open.
- `missing`: the required behavior has no working implementation.
- `unresearched`: the original contract or its implementation coverage has not
  been established. This is an explicit investigation task, not presumed completion.

The initial inventory is a structured scope audit, **not a claim that every native
rule has already been extracted**. A binary contains control flow as well as
tables; no table dump can enumerate all rules by itself. Discovery can split
requirements and add new ones. Do not calculate game completion from entry counts.
Catalog facts and behavior have separate evidence. In particular, all 68 advances
and 45 products being present does not mean all their effects and screens work.

## Extraction procedure

1. Identify the supported executable by hash. Keep the exact DOS build/localization
   unresolved until independently identified. Reject unrecognized offsets.
2. Index the main image and all 23 overlays. Record entry points, calls, data tables,
   globals, menu dispatch and turn phases. For every region, distinguish reviewed
   code, data, padding and unknown regions. Existing inspected spans are anchors,
   not a complete disassembly or a coverage percentage.
3. Work outward from startup and the turn dispatcher. Trace each command, city
   phase, civilization phase, event and screen transition. Check alternative
   branches: difficulty, human/computer/barbarian, government, domain, technology,
   wonders, ownership, cancellation, failure and end-of-game.
4. Record the rule, preconditions, arithmetic/rounding, random draws, state changes,
   phase/order and side effects. Link native addresses to a stable requirement.
   Other reconstructions are navigation aids; confirm behavior in this executable.
5. Put configurable facts and policies in game JSON. Keep native-format decoding
   and Civ-specific logic in FirstDawn. Add reusable facilities to canonical SCRP,
   with its internal journal, tests in both consumers and a pinned revision update.
6. Implement an independent synthetic fixture before claiming completion. Test
   boundaries, invalid commands, save/load and deterministic continuation. Original
   assets must never be needed by CI.
7. Complete the associated screen in the same work package: native resources,
   palette, layout, text, keyboard/mouse, modal focus, animation and audio triggers.
   Compare original DOS sequences at native resolution; also test expanded canvases.
8. Run integrated scenarios through the feature and preserve private comparison
   evidence. Only then promote the requirement to `verified`.

Every function/data range found during a native sweep must map to a requirement
or an explicit classification. Track unresolved calls and predicates. A module
cannot become verified merely because its file has been dumped or disassembled.

## Ranked delivery

The generated backlog defines the exact package order and dependencies. Begin with
startup through the first research decision: real world settings and generation,
rival placement, original starting-condition bonuses, difficulty, civilization and
leader name. Then establish independent rival turns and the full city screen.
Complete orders, diplomacy, global effects and endings in dependency order.

Screen work accompanies every package. The final presentation package closes
remaining comparisons and shared input/audio gaps; it is not permission to defer
all original interfaces until gameplay is finished. Every package must produce a
playable path with state persistence, not disconnected placeholder controls.

The next native investigation is overlay 05 startup scoring/placement and its
generation callees. The bonus loop at 0x1344..0x1378 is confirmed, but its complete
geographic scoring contract remains open. Do not replace it with arbitrary fixed
free advances. The normal research offer cycle is already implemented separately.

## Commands and private exports

```powershell
python tools/check_parity.py
python tools/check_parity.py --write-report
python tools/check_parity.py --export-local --native-dir local/research
python tools/read_civ1_tables.py Source_Resources/CIV.EXE --check-rules assets/data/rules.json
```

The private export writes `local/parity/inventory.json`: the backlog, catalog and
effect coverage, every configured JSON value (including empty containers), and
optional hashes/sizes of existing unpacked images. It never modifies originals.
It contains **configured values**, not an automatically reconstructed specification.
Unindexed native regions remain unknown. Screenshots, disassembly, extracted
resources, traces and reports stay ignored; public files contain code, factual
rules, evidence descriptions and independent fixtures.

## Release gate

Before 1.0.0, close every required behavior and screen, complete the native semantic
map with no unexplained reachable gameplay/UI branches, and verify all catalog
effects. Compare full games across difficulties and civilizations, government
changes, wars, diplomacy, trade, nuclear/global events and every ending.
Save/reload at modal and turn boundaries must preserve outcomes. Review all native
palettes, screen layouts, animations, music and sound triggers. Passing unit tests
or finishing this initial list alone cannot establish complete original parity.
