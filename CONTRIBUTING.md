# Contributing

FirstDawn aims to reproduce DOS Civilization before expanding its rules. Prefer
small changes with evidence of original behaviour. Record an unverified assumption
as a hypothesis rather than claiming exact compatibility.

## Code and data

Use C++17. Reusable facilities belong in the standalone SCRP repository under the
`scrp` namespace. Civ formats, gameplay, typed data adapters and presentation stay
in FirstDawn. Core game state must run without SDL and without original resources.

Keep moddable parameters, caps, input/resource bindings and graphics coordinates
in JSON. Objects merge recursively; arrays and explicit null replace earlier data.
Do not duplicate engine implementations in the game or edit `engine/SCRP` caches.

Documentation, comments and diagnostics use English and UTF-8. PowerShell scripts
may use UTF-8 with BOM when required by Windows PowerShell 5.1.

## Validation

```powershell
.\build.ps1 -Test
.\build.ps1
python tools/check_repository.py
.\firstdawn.exe --simulate tests/scenarios/first_city.json
```

For decoder or resource-binding changes, also run `--verify` against a local copy
of the original game and inspect relevant native frames. CI uses synthetic data
and diagnostic graphics. Add meaningful boundary/regression tests when changing
binary parsing, saved state or gameplay; avoid tests that merely repeat code.

## Shared engine changes

Explicitly use `-EngineDir E:\Dev\SCRP` while developing. Check SCRP and both
consumers, publish the engine, then run `python tools/sync_engine.py --update` in
the consumer. Test the pinned build and commit its lock. Normal builds must remain
reproducible and must not switch a sibling developer checkout automatically.

Preserve concurrent work in all repositories. Never reset unrelated changes.

## Commits and releases

Use concise `feat`, `fix`, `docs` or `chore` messages, with a scope when useful.
Keep public descriptions accurate for the final implementation. Update
`src/Version.h`, CMake and the changelog together when changing the game version.
A version bump does not automatically publish a distribution.

## Repository boundary

Original resources, extracted images, runtime libraries, saves and build output
must not enter Git. Keep inspection reports and captures under ignored `local/`.
Create synthetic test fixtures yourself. Local instructions, tool settings and
internal change journals also remain ignored.
