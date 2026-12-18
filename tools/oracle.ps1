# One unattended run of the original (invisible and silent, see docs/oracle.md). Needs tools/build.ps1 first.
#   pwsh -File tools/oracle.ps1 -Scenario tools/oracle/scenarios/menu.txt [-Name menu] [-Seconds 120]
#        [-Game <GOG DATA folder>] [-RealClock] [-Fps 60] [-Rate 60]
# Pictures and logs go to .local/oracle/runs/<name>-<time>/. Exit code of tools/oracle/runner.cpp: 0 good.
param(
    [Parameter(Mandatory)] [string]$Scenario,
    [string]$Name = "",
    [int]$Seconds = 120,
    [string]$Game = "",
    [switch]$RealClock,
    [int]$Fps = 60,     # frames per second of real time, at most
    [int]$Rate = 60     # frames per second of game time (virtual clock)
)
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
if (-not $Name) { $Name = [IO.Path]::GetFileNameWithoutExtension($Scenario) }
# A worktree has no game data of its own: take that of the main work tree.
if (-not $Game) {
    $Game = Join-Path $repo ".local/game-gog/DATA"
    if (-not (Test-Path (Join-Path $Game "rr_soft.exe"))) {
        $common = git -C $repo rev-parse --path-format=absolute --git-common-dir
        $Game = Join-Path (Split-Path -Parent $common) ".local/game-gog/DATA"
    }
}
if (-not (Test-Path (Join-Path $Game "rr_soft.exe"))) { throw "rr_soft.exe of the GOG copy not found in $Game" }
$runner = Join-Path $repo ".local/build/tools/oracle/Release/oracle_runner.exe"
$shim = Join-Path $repo ".local/build/tools/oracle/Release/DDRAW.dll"
if (-not (Test-Path $runner) -or -not (Test-Path $shim)) { throw "build first: pwsh -File tools/build.ps1" }

# The game gets a folder of its own, its settings fresh every run. The big files are copied once.
$copy = Join-Path $repo ".local/oracle/game"
New-Item -ItemType Directory -Force (Join-Path $copy "PAK") | Out-Null
foreach ($file in @("rr_soft.exe", "rrpak.lst") + (Get-ChildItem (Join-Path $Game "PAK") -File | ForEach-Object { "PAK/$($_.Name)" })) {
    $to = Join-Path $copy $file
    if (-not (Test-Path $to)) { Copy-Item (Join-Path $Game $file) $to }
}
Copy-Item (Join-Path $PSScriptRoot "oracle/rrumble.ini") (Join-Path $copy "rrumble.ini") -Force
Copy-Item $shim (Join-Path $copy "DDRAW.dll") -Force

# A folder per run: pictures of the original are never overwritten.
$out = Join-Path $repo ".local/oracle/runs/$Name-$(Get-Date -Format 'MMdd-HHmmss')"
New-Item -ItemType Directory -Force $out | Out-Null
$env:ORACLE_OUT = $out
$env:ORACLE_SCENARIO = (Resolve-Path $Scenario).Path
$env:ORACLE_CLOCK = if ($RealClock) { "real" } else { "virtual" }
$env:ORACLE_FPS = $Fps
$env:ORACLE_RATE = $Rate
try { & $runner $copy $Seconds | Tee-Object (Join-Path $out "runner.log") }
finally { Remove-Item env:ORACLE_OUT, env:ORACLE_SCENARIO, env:ORACLE_CLOCK, env:ORACLE_FPS, env:ORACLE_RATE }
$code = $LASTEXITCODE
Write-Host "pictures and logs: $out (exit $code)"
exit $code
