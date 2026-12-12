# FirstDawn

I made FirstDawn in memory of my father, George Rudnitskij. We used to play
Civilization together on a 386.

## Start playing

1. Extract the entire archive into a writable folder. Keep the libraries
   and the `assets` directory beside the executable.
2. Copy the files from your own DOS Civilization installation into a folder
   named `Source_Resources` beside the executable. I tested revision 475.01.
3. On Windows run `firstdawn.exe`. On Linux or macOS open a terminal in
   the extracted directory and run `./firstdawn`. Choose a new game or open a saved campaign from
   **Load Game**. Keep each original `.SVE` file with its matching `.MAP`.

You can also use your installation in place. Open PowerShell in the extracted
folder and replace the example path with your game directory.

```powershell
.\firstdawn.exe --resources "D:\Games\Dos\Civ"
```

The `FIRSTDAWN_RESOURCES` environment variable accepts the same directory.
FirstDawn reads the original files without writing to them. Keep the entire
extracted folder when moving to another computer, including your local saves.

On Linux or macOS the same options work in a terminal.

```sh
./firstdawn --resources "$HOME/Games/Civ"
```

The Linux package targets x86-64 desktop systems compatible with Ubuntu 22.04.
It includes SDL2 and uses the system graphics and audio libraries. The macOS
build targets macOS 12 or later on Apple Silicon and Intel. The macOS files have
local ad hoc signatures and no Apple notarization.

## Check the installation

```powershell
.\firstdawn.exe --version
.\firstdawn.exe --resources "D:\Games\Dos\Civ" --verify
.\firstdawn.exe --help
```

An original save contains the map seed and its historical log. Individual
random rolls are absent, so rival orders, combat and scores can change when you
play forward. FirstDawn saves preserve the running random state.

The MIT license covers FirstDawn. The runtime notices are in `licenses`.
The archive contains no original DOS files.
