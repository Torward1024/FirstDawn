"""Package FirstDawn and run the extracted build without any development files."""
import argparse
import hashlib
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]


def runtime(prefix, sdl_mingw):
    if sys.platform=="win32":
        sdl = sdl_mingw/"x86_64-w64-mingw32" if sdl_mingw else prefix
        files = {"licenses/SDL2.txt": sdl_mingw/"LICENSE.txt" if sdl_mingw else prefix/"share/licenses/SDL2/LICENSE.txt",
                 "licenses/libwinpthread.txt": prefix/"share/licenses/libwinpthread/COPYING"}
        for dll, source in (("SDL2.dll", sdl), ("libwinpthread-1.dll", prefix)):
            files[dll] = ROOT/dll
            if files[dll].read_bytes() != (source/"bin"/dll).read_bytes():
                raise ValueError(f"{dll} differs from the selected runtime installation")
        return "windows-x64", "firstdawn.exe", files
    if sys.platform=="linux":
        soname = "libSDL2-2.0.so.0"
        links = subprocess.check_output(["ldd",ROOT/"firstdawn"],text=True)
        library = next(line.split()[2] for line in links.splitlines() if line.strip().startswith(soname+" => /"))
        return "linux-x64", "firstdawn", {soname: Path(library), "licenses/SDL2.txt": prefix/"share/doc/libsdl2-2.0-0/copyright"}
    if sys.platform=="darwin":
        library = "libSDL2-2.0.0.dylib"
        return "macos-universal", "firstdawn", {library: prefix/"lib"/library, "licenses/SDL2.txt": prefix/"LICENSE.txt"}
    raise ValueError(f"Unsupported system {sys.platform}")


def package(prefix, resources, sdl_mingw=None):
    version = re.search(r'FIRSTDAWN_VERSION "([0-9.]+)"', (ROOT/"src/Version.h").read_text(encoding="utf8"))[1]
    system, binary, files = runtime(prefix, sdl_mingw)
    if sys.platform!="darwin" and platform.machine().lower() not in ("amd64","x86_64"):
        raise ValueError("The Windows and Linux packages require x86-64")
    name = f"FirstDawn-{version}-{system}"
    output = ROOT/"dist"
    output.mkdir(exist_ok=True)
    files.update({f: ROOT/f for f in (binary, "LICENSE", "CHANGELOG.md")})
    files["README.md"] = ROOT/"docs/INSTALL.md"
    # Only tracked game configuration belongs in the package. Never walk the
    # workspace, original installation, save directories or resource cache.
    tracked = subprocess.check_output(["git","ls-files","-z","--","assets/data"],cwd=ROOT)
    for entry in tracked.decode("utf8").split("\0"):
        if not entry:
            continue
        if not entry.endswith(".json") or (ROOT/entry).is_symlink():
            raise ValueError(f"Unexpected distribution file {entry}")
        files[entry] = ROOT/entry
    if "assets/data/rules.json" not in files:
        raise ValueError("Missing game data")
    with tempfile.TemporaryDirectory(dir=output) as temp:
        stage = Path(temp)/name
        for entry,path in sorted(files.items()):
            if not path.is_file():
                raise FileNotFoundError(f"Missing release input for {entry}: {path}")
            target = stage/entry
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path,target)
        if sys.platform=="darwin":
            for path in (stage/"libSDL2-2.0.0.dylib",stage/binary):
                subprocess.run(["lipo",path,"-verify_arch","arm64","x86_64"],check=True)
                subprocess.run(["codesign","--force","--sign","-",path],check=True)
        root = Path(temp)/"unpacked"/name
        if sys.platform=="win32":
            archive = Path(temp)/(name+".zip")
            with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
                for entry in sorted(files):
                    out.write(stage/entry,f"{name}/{entry}")
            with zipfile.ZipFile(archive) as built:
                built.extractall(root.parent)
        else:
            archive = Path(temp)/(name+".tar.gz")
            with tarfile.open(archive,"w:gz") as out:
                out.add(stage,arcname=name)
            with tarfile.open(archive,"r:gz") as built:
                built.extractall(root.parent,filter="data")
        exe = root/binary
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        if sys.platform=="win32":
            env["PATH"] = os.path.join(os.environ["SystemRoot"],"System32")
        for key in ("LD_LIBRARY_PATH","DYLD_LIBRARY_PATH"):
            env.pop(key,None)
        env.pop("FIRSTDAWN_RESOURCES",None)
        if sys.platform=="linux":
            links = subprocess.check_output(["ldd",exe],env=env,text=True)
            if str(root/"libSDL2-2.0.so.0") not in links:
                raise ValueError("The extracted executable did not load the bundled SDL2 library")
        if sys.platform=="darwin":
            links = subprocess.check_output(["otool","-L",exe],text=True)
            if "@rpath/libSDL2-2.0.0.dylib" not in links:
                raise ValueError("The SDL2 install name must be relative to the executable")
        reported = subprocess.check_output([exe,"--version"],cwd=root,env=env,text=True).strip()
        if reported != f"FirstDawn {version}":
            raise ValueError(f"Wrong executable version: {reported}")
        scenario = ROOT/"tests/scenarios/first_city.json"
        for command in (["--simulate",scenario],["--diagnostic","--smoke-test","--script",scenario]):
            subprocess.run([exe,*command,"--save-dir","test-saves"],cwd=root,env=env,check=True)
        if resources:
            for command in ("--verify","--smoke-test"):
                subprocess.run([exe,"--resources",resources.resolve(),command],cwd=root,env=env,check=True)
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        line = f"{digest}  {archive.name}\n"
        archive.replace(output/archive.name)
        (output/(archive.name+".sha256")).write_bytes(line.encode("ascii"))
        print(f"{len(files)} files, {line}",end="")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix",type=Path,required=True,help="Runtime installation prefix")
    parser.add_argument("--sdl-mingw",type=Path,help="Extracted SDL2 MinGW SDK used for the Windows build")
    parser.add_argument("--resources",type=Path,help="Local DOS installation for additional checks")
    args = parser.parse_args()
    package(args.prefix,args.resources,args.sdl_mingw)
