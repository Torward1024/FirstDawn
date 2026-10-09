# SCRP dependency

`SCRP/` is an ignored, automatically managed clone of the standalone engine.
Normal builds resolve the exact revision from `../scrp.lock.json` into this path.
There are no independently maintained engine sources in this game.

Use `python tools/sync_engine.py --update` from the game root to adopt remote main,
then build/test and commit the updated lock. Normal builds never follow a moving branch.
Use `build.ps1 -EngineDir E:\Dev\SCRP` to test local engine edits explicitly.
Do not edit this cache: synchronization refuses to overwrite local changes.
