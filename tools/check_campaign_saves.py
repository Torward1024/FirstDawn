"""Verify on-disk resumption at every order of the registered campaign replays."""
import argparse
import json
import shutil
import subprocess
import tempfile
from pathlib import Path


def compare_calendar(installation, directory):
    """Check every year transition and the original deadline in both uninterrupted games."""
    from check_dos_campaigns import (DATA, SUPPORTED_SHA256, Uc, UC_ARCH_X86, UC_MODE_16,
                                    UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_IP, put, word, unpack_exepack)
    import hashlib
    raw = (installation/"CIV.EXE").read_bytes()
    if hashlib.sha256(raw).hexdigest() != SUPPORTED_SHA256:
        raise ValueError("Unsupported DOS executable")
    image = unpack_exepack(raw)
    for seed,deadline in [(93,False),(3,True)]:
        years = (directory/f"years-{seed}.txt").read_text(encoding="ascii").splitlines()
        cpu = Uc(UC_ARCH_X86,UC_MODE_16)
        cpu.mem_map(0,0x100000)
        cpu.mem_write(0,image[:0x2a1b0])
        cpu.reg_write(UC_X86_REG_CS,0x140)
        cpu.reg_write(UC_X86_REG_DS,DATA//16)
        put(cpu,DATA+0xc140,(-4000)&65535)
        if len(years)<2:
            raise ValueError("Incomplete campaign calendar")
        for index,row in enumerate(years):
            turn,year,difficulty = map(int,row.split())
            if index:
                cpu.emu_start(0x26e3,0x275b,count=100)
                if 0x1400+cpu.reg_read(UC_X86_REG_IP)!=0x275b:
                    raise ValueError("DOS did not finish advancing the year")
            if turn!=index or word(cpu,DATA+0xc140)!=(year&65535):
                raise ValueError(f"Campaign {seed} calendar differs on turn {turn}, year {year}")
            put(cpu,DATA+0x6b06,difficulty)
            cpu.emu_start(0x2a98,0x2aaa,count=6)
            pc = 0x1400+cpu.reg_read(UC_X86_REG_IP)
            if pc != (0x2aad if deadline and index==len(years)-1 else 0x2aaa):
                raise ValueError(f"Campaign {seed} retirement decision differs in {year}")
        print(f"Campaign {seed}: {len(years)-1} DOS year changes and {len(years)} deadline checks matched")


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
            if args.resources:
                compare_calendar(args.resources, Path(tmp))
    commands = sum(len(json.loads(Path(case["path"]).read_text(encoding="utf8"))["commands"]) for case in cases)
    print(f"{commands} on-disk command boundaries and {len(cases)} final states passed")


if __name__ == "__main__":
    main()
