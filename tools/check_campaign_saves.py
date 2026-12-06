"""Verify on-disk resumption at every order of the registered campaign replays."""
import argparse
import json
import shutil
import subprocess
import tempfile
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="Configured CMake build directory")
    parser.add_argument("--ctest", type=Path, help="CTest from the configured CMake installation")
    parser.add_argument("--resources", type=Path, help="Also check the historical Earth games with an owned DOS installation")
    parser.add_argument("--full-game", action="store_true", help="Also reload at every decision from a new game through its ending")
    args = parser.parse_args()
    build = args.build.resolve()
    cache = (build / "CMakeCache.txt").read_text(encoding="utf8")
    ctest = args.ctest or next((line.partition("=")[2] for line in cache.splitlines()
                               if line.startswith("CMAKE_CTEST_COMMAND:")), shutil.which("ctest"))
    tests = json.loads(subprocess.check_output([str(ctest), "--test-dir", str(build), "--show-only=json-v1"]))
    program = next(Path(t["command"][0]) for t in tests["tests"] if t["name"]=="firstdawn_dos_saves")
    cases = []
    for test in tests["tests"]:
        command = test.get("command", [])
        if "--simulate" not in command:
            continue
        def option(flag, default):
            return command[command.index(flag)+1] if flag in command else default
        path = Path(option("--simulate", "")).resolve()
        cases.append(dict(path=str(path), seed=int(option("--seed",1)), tribe=option("--civilization",""),
                          difficulty=int(option("--difficulty",-1)), civilizations=int(option("--civilizations",-1)),
                          earth="--earth" in command))
    registered = {Path(case["path"]).resolve() for case in cases}
    profiles = {
        "first_research": {"tribe": "romans", "seed": 93, "difficulty": 0},
        "opening_science_report": {"tribe": "romans", "seed": 93, "difficulty": 0},
        "foreign_missions": {"tribe": "romans", "civilizations": 3},
        "spaceflight": {"tribe": "romans"},
    }
    for path in sorted(Path("tests/scenarios").glob("*.json")):
        if path.resolve() in registered:
            continue
        scenario = json.loads(path.read_text(encoding="utf8"))
        if "setup" in scenario:
            case = dict(path=str(path.resolve()), seed=1, tribe="", difficulty=-1, civilizations=-1, earth=False)
            case.update(profiles.get(path.stem, {}))
            cases.append(case)
    if args.resources:
        for tribe, seed, difficulty, civilizations, name in (("romans",25616,2,7,"earth_rome_retirement"),
                                                             ("russians",26258,4,3,"earth_russian_defeat")):
            cases.append(dict(path=f"tests/scenarios/{name}.json",seed=seed,tribe=tribe,difficulty=difficulty,
                              civilizations=civilizations,earth=True))
    with tempfile.TemporaryDirectory(dir=build, prefix="campaign-resume-") as tmp:
        manifest = Path(tmp)/"cases.json"
        manifest.write_text(json.dumps(cases), encoding="utf8")
        command = [str(program), "--resume-scenarios", str(manifest), tmp]
        if args.resources:
            command.append(str(args.resources.resolve()))
        subprocess.run(command, check=True)
        if args.full_game:
            subprocess.run([str(program), "--full-save-campaign", tmp], check=True)
    commands = sum(len(json.loads(Path(case["path"]).read_text(encoding="utf8"))["commands"]) for case in cases)
    print(f"{commands} on-disk command boundaries and {len(cases)} final states passed")


if __name__ == "__main__":
    main()
