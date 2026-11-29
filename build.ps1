param([switch]$Release, [switch]$Test, [switch]$Run, [switch]$Offline, [string]$EngineDir = '', [ValidateRange(1,64)][int]$Jobs = 2)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$developmentEngine = [bool]$EngineDir
$syncArgs = @((Join-Path $root 'tools\sync_engine.py'), '--project', $root, '--ensure', '--print-path')
if ($EngineDir) { $syncArgs += @('--engine-dir', $EngineDir) }
if ($Offline) { $syncArgs += '--offline' }
$EngineDir = & python @syncArgs
if ($LASTEXITCODE -ne 0) { throw 'SCRP synchronization failed' }
$EngineDir = ([string]$EngineDir).Trim()
$outputDir = Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $outputDir | Out-Null
$compiler = $null
foreach ($prefix in @($env:MSYS2_ROOT, 'C:\msys64', 'D:\msys64')) {
    if ($prefix -and (Test-Path (Join-Path $prefix 'ucrt64\bin\g++.exe'))) {
        $compiler = Join-Path $prefix 'ucrt64\bin\g++.exe'; break
    }
}
if (-not $compiler) {
    $found = Get-Command g++ -ErrorAction SilentlyContinue
    if ($found) { $compiler = $found.Source }
}
if (-not $compiler) { throw 'g++ not found. Install MSYS2 UCRT64 GCC and SDL2.' }
$toolchainBin = Split-Path $compiler
$env:PATH = $toolchainBin + ';' + $env:PATH
$flags = @('-std=c++17', '-Wall', '-Wextra', '-Wpedantic', "-I$EngineDir\include", "-I$root\src")
if ($Release) { $flags += @('-O2', '-DNDEBUG') } else { $flags += @('-g', '-O0') }
$core = @('Json.cpp', 'Localization.cpp', 'Vfs.cpp', 'IndexedImage.cpp', 'Config.cpp', 'SaveStore.cpp', 'Rnc.cpp', 'PackWriter.cpp') | ForEach-Object { Join-Path $EngineDir "src\$_" }
$civ = @(Join-Path $root 'src\core\civ1\PicDecoder.cpp'; Join-Path $root 'src\core\civ1\Speaker.cpp'; Join-Path $root 'src\core\civ1\FontDecoder.cpp'; Join-Path $root 'src\core\civ1\Resources.cpp'; Join-Path $root 'src\core\civ1\DosSave.cpp')
$game = @('data\Rules.cpp', 'data\Limits.cpp', 'data\Visuals.cpp', 'game\Game.cpp', 'game\WorldGeneration.cpp', 'game\WorldStart.cpp', 'game\StartingBonuses.cpp', 'game\GameProgression.cpp', 'game\GameUnits.cpp', 'game\GameSpecialMissions.cpp', 'game\GameRivals.cpp', 'game\GameLandAI.cpp', 'game\LandNavigation.cpp', 'game\LandMissions.cpp', 'game\GameMissions.cpp', 'game\GameElimination.cpp', 'game\GameReplacement.cpp', 'game\CivilWar.cpp', 'game\GamePower.cpp', 'game\GameCivilWar.cpp', 'game\GameActions.cpp', 'game\GameDiplomacy.cpp', 'game\GameGovernment.cpp', 'game\PeaceMeeting.cpp', 'game\ProductionChoice.cpp', 'game\Finance.cpp', 'game\Research.cpp', 'game\GameCombat.cpp', 'game\GameCapture.cpp', 'game\GameScenario.cpp') | ForEach-Object { Join-Path $root "src\$_" }
function Compile([string[]]$sources, [string]$target, [string[]]$extra = @(), [string]$destination = $outputDir) {
    Write-Host "Building $target"
    & $compiler @flags @sources @extra '-o' (Join-Path $destination $target)
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $target" }
}
$sdlRoot = $null
$sdlInclude = $null
foreach ($candidate in @($env:SDL2_DIR, (Split-Path $toolchainBin), (Join-Path $root 'libs\SDL2'))) {
    if (-not $candidate) { continue }
    foreach ($inc in @((Join-Path $candidate 'include\SDL2'), (Join-Path $candidate 'include'))) {
        if ((Test-Path (Join-Path $inc 'SDL.h')) -and
            (Test-Path (Join-Path $candidate 'lib\libSDL2.dll.a'))) {
            $sdlRoot = $candidate; $sdlInclude = $inc; break
        }
    }
    if ($sdlRoot) { break }
}
if (-not $sdlRoot) { throw 'SDL2 not found. Set SDL2_DIR or provide libs\SDL2 (include, lib, bin).' }
$env:PATH = (Join-Path $sdlRoot 'bin') + ';' + $env:PATH
$extra = @("-I$sdlInclude", "-L$sdlRoot\lib", '-lSDL2', '-static-libgcc', '-static-libstdc++')
$game += Join-Path $root 'src\game\HallOfFame.cpp'
$game += Join-Path $root 'src\game\GameDosSave.cpp'
$game += Join-Path $root 'src\game\CampaignReplay.cpp'
$game += Join-Path $root 'src\game\ReportLayout.cpp'
$game += Join-Path $root 'src\game\InformationReports.cpp'
$game += Join-Path $root 'src\game\GameNavigation.cpp'
$game += Join-Path $root 'src\game\GameSeaTransport.cpp'
$game += Join-Path $root 'src\game\GameBarbarians.cpp'
$game += Join-Path $root 'src\game\GameFleet.cpp'
$game += Join-Path $root 'src\game\NavalPatrol.cpp'
$game += Join-Path $root 'src\game\CoastalSight.cpp'
$game += Join-Path $root 'src\game\UnitStack.cpp'
$game += Join-Path $root 'src\game\GameAir.cpp'
$game += Join-Path $root 'src\game\GameDifficulty.cpp'
$game += Join-Path $root 'src\game\GameCouncil.cpp'
$game += Join-Path $root 'src\game\GameRivalSpace.cpp'
$game += Join-Path $root 'src\game\CityPanorama.cpp'
$game += Join-Path $root 'src\game\CityLabor.cpp'
$presentation = @('PixelWindow', 'Assets', 'Gfx', 'MicroFont', 'BitmapFont', 'Window') | ForEach-Object { Join-Path $EngineDir "src\$_.cpp" }
if ($Test) {
    $cmakeCommand = Get-Command cmake -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    $cmake = if ($cmakeCommand) { $cmakeCommand.Source } else {
        Get-ChildItem (Join-Path $root 'libs\cmake\*\bin\cmake.exe') -File -ErrorAction SilentlyContinue |
            Select-Object -First 1 -ExpandProperty FullName
    }
    if (-not $cmake) { throw 'CMake not found. Install MSYS2 UCRT64 CMake or provide libs/cmake/<version>/bin/cmake.exe.' }
    $ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
    if (-not (Test-Path -LiteralPath $ctest)) { throw 'CTest not found beside CMake.' }
    $ninjaCommand = Get-Command ninja -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    $ninja = if ($ninjaCommand) { $ninjaCommand.Source } else { Join-Path $root 'libs\ninja\ninja.exe' }
    if (-not (Test-Path -LiteralPath $ninja)) { throw 'Ninja not found. Install MSYS2 UCRT64 Ninja or provide libs/ninja/ninja.exe.' }
    $python = (Get-Command python -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
    $configuration = if ($Release) { 'Release' } else { 'Debug' }
    $cmakeBuildDir = Join-Path $outputDir 'cmake'
    $cmakeEngineDir = if ($developmentEngine) { $EngineDir } else { '' }
    & $cmake '-S' $root '-B' $cmakeBuildDir '-G' 'Ninja' "-DCMAKE_BUILD_TYPE=$configuration" `
        "-DCMAKE_CXX_COMPILER=$compiler" "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_PREFIX_PATH=$sdlRoot" `
        "-DPython3_EXECUTABLE=$python" "-DSCRP_ENGINE_DIR=$cmakeEngineDir" "-DSCRP_OFFLINE=$($Offline.IsPresent)" '-DBUILD_TESTING=ON'
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
    & $cmake '--build' $cmakeBuildDir '--parallel' $Jobs
    if ($LASTEXITCODE -ne 0) { throw 'CMake build failed' }
    & $ctest '--test-dir' $cmakeBuildDir '--parallel' '1' '--output-on-failure'
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn tests failed' }
    exit 0
}

Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\CityDisplay.cpp'; Join-Path $root 'src\game\EndgameView.cpp'; Join-Path $root 'src\game\PalaceView.cpp'; Join-Path $root 'src\game\ReportView.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'src\game\Civilopedia.cpp'; Join-Path $root 'src\main.cpp')) 'firstdawn.exe' $extra $root
foreach ($dll in @('SDL2.dll', 'libwinpthread-1.dll')) {
    $sourceDll = Join-Path $sdlRoot "bin\$dll"
    if (-not (Test-Path $sourceDll)) { $sourceDll = Join-Path $toolchainBin $dll }
    if (Test-Path $sourceDll) {
        $targetDll=Join-Path $root $dll
        if (-not (Test-Path $targetDll) -or (Get-FileHash -LiteralPath $sourceDll).Hash -ne (Get-FileHash -LiteralPath $targetDll).Hash) {
            Copy-Item -LiteralPath $sourceDll -Destination $root -Force
        }
    }
}
Write-Host 'Build complete: firstdawn.exe'
if ($Run) {
    Push-Location $root
    try { & (Join-Path $root 'firstdawn.exe') } finally { Pop-Location }
}
