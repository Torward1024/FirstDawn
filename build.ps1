param([switch]$Release, [switch]$Test, [switch]$Run, [switch]$Offline, [string]$EngineDir = '')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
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
$civ = @(Join-Path $root 'src\core\civ1\PicDecoder.cpp'; Join-Path $root 'src\core\civ1\FontDecoder.cpp'; Join-Path $root 'src\core\civ1\Resources.cpp')
$game = @('data\Rules.cpp', 'data\Limits.cpp', 'data\Visuals.cpp', 'game\Game.cpp', 'game\WorldGeneration.cpp', 'game\WorldStart.cpp', 'game\StartingBonuses.cpp', 'game\GameProgression.cpp', 'game\GameUnits.cpp', 'game\GameRivals.cpp', 'game\GameLandAI.cpp', 'game\LandNavigation.cpp', 'game\LandMissions.cpp', 'game\GameMissions.cpp', 'game\GameElimination.cpp', 'game\GameActions.cpp', 'game\GameDiplomacy.cpp', 'game\GameGovernment.cpp', 'game\PeaceMeeting.cpp', 'game\ProductionChoice.cpp', 'game\Finance.cpp', 'game\Research.cpp', 'game\GameCombat.cpp', 'game\GameCapture.cpp', 'game\GameScenario.cpp') | ForEach-Object { Join-Path $root "src\$_" }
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
$presentation = @('PixelWindow', 'Assets', 'Gfx', 'MicroFont', 'BitmapFont', 'Window') | ForEach-Object { Join-Path $EngineDir "src\$_.cpp" }
if ($Test) {
    Compile ($core + @(Join-Path $EngineDir 'tests\main.cpp')) 'scrp_tests.exe'
    & (Join-Path $outputDir 'scrp_tests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'SCRP tests failed' }
    Compile ($core + $civ + @(Join-Path $root 'tests\main.cpp')) 'firstdawn_tests.exe'
    & (Join-Path $outputDir 'firstdawn_tests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn tests failed' }
    Compile ($core + $game + @(Join-Path $root 'tests\game.cpp')) 'firstdawn_game_tests.exe'
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_game_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn game tests failed' }
    Compile ($core + $game + @(Join-Path $root 'tests\improvements.cpp')) 'firstdawn_improvement_tests.exe'
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_improvement_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn improvement tests failed' }
    Compile ($core + $game + @(Join-Path $root 'tests\population.cpp')) 'firstdawn_population_tests.exe'
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_population_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn population tests failed' }
    Compile ($core + $game + @(Join-Path $root 'tests\research.cpp')) 'firstdawn_research_tests.exe'
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_research_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn research tests failed' }
    foreach ($suite in @('combat', 'capture', 'occupation', 'elimination', 'diplomacy', 'government', 'peace', 'contacts', 'scenarios', 'startup', 'world_generation', 'competition', 'starting_bonuses', 'rival_opening', 'rival_expansion', 'rival_land', 'land_navigation', 'land_missions', 'rival_attacks', 'civilization_state', 'city_growth', 'rival_production', 'production_choice', 'production_completion', 'finance', 'purchase', 'budget_policy', 'rival_research', 'building_sale')) {
        Compile ($core + $game + @(Join-Path $root "tests\$suite.cpp")) "firstdawn_${suite}_tests.exe"
        Push-Location $root
        try { & (Join-Path $outputDir "firstdawn_${suite}_tests.exe") } finally { Pop-Location }
        if ($LASTEXITCODE -ne 0) { throw "FirstDawn $suite tests failed" }
    }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\occupation_ui.cpp')) 'firstdawn_occupation_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_occupation_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn occupation UI tests failed' }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\contact_ui.cpp')) 'firstdawn_contact_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_contact_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn contact UI tests failed' }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\peace_ui.cpp')) 'firstdawn_peace_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_peace_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn peace UI tests failed' }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\government_ui.cpp')) 'firstdawn_government_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_government_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn government UI tests failed' }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\diplomacy_ui.cpp')) 'firstdawn_diplomacy_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_diplomacy_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn diplomacy UI tests failed' }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\rival_actions_ui.cpp')) 'firstdawn_rival_actions_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_rival_actions_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn rival action UI tests failed' }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\sale_ui.cpp')) 'firstdawn_sale_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_sale_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn building sale UI tests failed' }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\production_ui.cpp')) 'firstdawn_production_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_production_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn production UI tests failed' }
    Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'tests\city_ui.cpp')) 'firstdawn_city_ui_tests.exe' $extra
    Push-Location $root
    try { & (Join-Path $outputDir 'firstdawn_city_ui_tests.exe') } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn city UI tests failed' }
    & python (Join-Path $root 'tests\civ1_tables.py')
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn catalog reader tests failed' }
    & python (Join-Path $root 'tools\check_parity.py')
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn parity inventory failed' }
    & python (Join-Path $root 'tests\parity.py')
    if ($LASTEXITCODE -ne 0) { throw 'FirstDawn parity checks failed' }
    Compile ($core + $presentation + @(Join-Path $root 'tests\input.cpp')) 'firstdawn_input_tests.exe' $extra
    $previousVideoDriver = $env:SDL_VIDEODRIVER
    try {
        $env:SDL_VIDEODRIVER = 'dummy'
        & (Join-Path $outputDir 'firstdawn_input_tests.exe')
        if ($LASTEXITCODE -ne 0) { throw 'FirstDawn SDL input tests failed' }
    } finally { $env:SDL_VIDEODRIVER = $previousVideoDriver }
    & python '-m' 'unittest' 'discover' '-s' (Join-Path $root 'tests') '-p' 'test_sync_engine.py'
    if ($LASTEXITCODE -ne 0) { throw 'SCRP bootstrap tests failed' }
    exit 0
}
Compile ($core + $civ + $game + $presentation + @(Join-Path $root 'src\game\Play.cpp'; Join-Path $root 'src\game\MapArt.cpp'; Join-Path $root 'src\game\MeetingArt.cpp'; Join-Path $root 'src\main.cpp')) 'firstdawn.exe' $extra $root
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
