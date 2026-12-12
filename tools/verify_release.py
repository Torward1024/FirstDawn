"""Check the complete set of release attachments without executing or extracting them."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import tarfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]
RUNTIMES = {
    "windows-x64": {"firstdawn.exe", "SDL2.dll", "libwinpthread-1.dll", "licenses/libwinpthread.txt"},
    "linux-x64": {"firstdawn", "libSDL2-2.0.so.0"},
    "macos-universal": {"firstdawn", "libSDL2-2.0.0.dylib"},
}


def verify(version, directory):
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+",version):
        raise ValueError("Invalid version")
    if f'#define FIRSTDAWN_VERSION "{version}"' not in (ROOT/"src/Version.h").read_text().splitlines():
        raise ValueError("Tag and game versions differ")
    tracked = subprocess.check_output(["git","ls-files","-z","--","assets/data"],cwd=ROOT)
    common = {"README.md","LICENSE","CHANGELOG.md","licenses/SDL2.txt"}
    common.update(name for name in tracked.decode("utf8").split("\0") if name.endswith(".json"))
    names = set()
    for system, runtime in RUNTIMES.items():
        folder = f"FirstDawn-{version}-{system}"
        archive = directory/(folder+(".zip" if system=="windows-x64" else ".tar.gz"))
        checksum = directory/(archive.name+".sha256")
        names.update((archive.name,checksum.name))
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        if checksum.read_text(encoding="ascii").split() != [digest,archive.name]:
            raise ValueError(f"SHA-256 mismatch for {archive.name}")
        expected = {f"{folder}/{entry}" for entry in common | runtime}
        if system=="windows-x64":
            with zipfile.ZipFile(archive) as data:
                entries = [f.filename for f in data.infolist() if f.file_size]
                if data.testzip() or len(data.infolist())!=len(expected):
                    raise ValueError("Invalid ZIP payload")
        else:
            with tarfile.open(archive,"r:gz") as data:
                entries = []
                for member in data:
                    if member.isdir() and any(p.startswith(member.name+"/") for p in expected):
                        continue
                    if not member.isfile() or not member.size:
                        raise ValueError(f"Invalid archive member {member.name}")
                    if member.name==folder+"/firstdawn" and not member.mode & 0o111:
                        raise ValueError("Missing execute permission")
                    entries.append(member.name)
        if set(entries)!=expected or len(entries)!=len(expected):
            raise ValueError(f"Unexpected contents of {archive.name}: {set(entries)^expected}")
        print(digest,archive.name)
    if {p.name for p in directory.iterdir()}!=names:
        raise ValueError("Unexpected release attachments")


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version")
    parser.add_argument("directory",type=Path)
    args = parser.parse_args()
    verify(args.version,args.directory)
