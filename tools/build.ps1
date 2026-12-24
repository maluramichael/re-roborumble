# Builds roborumble.exe, re-roborumble-launcher.exe and roborumble_test.exe (Release, Win32, v141_xp) into .local/bin and runs the test.
#   pwsh -File tools/build.ps1 [-NoTest] [-Game <folder>] [-BuildTimeout 900] [-TestTimeout 900]
# Needs Visual Studio 2022 with "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support for VS 2017 (v141)".
param([switch]$NoTest, [string]$Game = "", [int]$BuildTimeout = 900, [int]$TestTimeout = 900)
$ErrorActionPreference = "Stop"
(Get-Process -Id $PID).PriorityClass = 'BelowNormal'  # children inherit it

$repo = Split-Path -Parent $PSScriptRoot
# A worktree has no game data of its own: take that of the main work tree.
if (-not $Game) {
	$Game = Join-Path $repo ".local/game"
	if (-not (Test-Path $Game)) {
		$common = git -C $repo rev-parse --path-format=absolute --git-common-dir
		$Game = Join-Path (Split-Path -Parent $common) ".local/game"
	}
}
$build = Join-Path $repo ".local/build"
$bin = Join-Path $repo ".local/bin"

# Outer time limit: the whole process tree ends with it.
function Invoke-Limited([string]$What, [int]$Seconds, [string]$File, [string[]]$Arguments) {
	$info = [Diagnostics.ProcessStartInfo]::new($File)
	foreach ($a in $Arguments) { $info.ArgumentList.Add($a) }
	$info.WorkingDirectory = $repo
	$process = [Diagnostics.Process]::Start($info)
	try {
		if (-not $process.WaitForExit($Seconds * 1000)) { throw "$What stopped after $Seconds s" }
		if ($process.ExitCode -ne 0) { throw "$What failed with exit code $($process.ExitCode)" }
	}
	finally { if (-not $process.HasExited) { $process.Kill($true) } }
}

& (Join-Path $PSScriptRoot "check-names.ps1")
if (-not (Test-Path (Join-Path $build "CMakeCache.txt"))) {
	cmake -S $repo -B $build -G "Visual Studio 17 2022" -A Win32 -T v141_xp
	if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed" }
}
# At most two heavy builds on the machine at once.
# Two slots shared by all re repos, so keep the names. Mutexes, not a semaphore: a semaphore slot is lost for good
# when its holder is killed before finally runs, the mutex of a dead process passes on as "abandoned" (NFS-6203).
$slots = [System.Threading.WaitHandle[]]@([System.Threading.Mutex]::new($false, "re-build-slot-1"), [System.Threading.Mutex]::new($false, "re-build-slot-2"))
try { $slot = [System.Threading.WaitHandle]::WaitAny($slots, 1800000) }
catch [System.Threading.AbandonedMutexException] { $slot = $_.Exception.MutexIndex }   # ours now
if ($slot -eq [System.Threading.WaitHandle]::WaitTimeout) { $slots | ForEach-Object Dispose; throw "two other builds are still running after 30 min" }
try {
	Invoke-Limited "Build" $BuildTimeout "cmake" @("--build", $build, "--config", "Release", "-j", "4", "--",
		"/nologo", "/v:minimal", "/nr:false", "/p:XPDeprecationWarning=false")
}
finally { $slots[$slot].ReleaseMutex(); $slots | ForEach-Object Dispose }

New-Item -ItemType Directory -Force $bin | Out-Null
# The license of the fonts inside the launcher goes with it.
Copy-Item (Join-Path $build "_deps/anvil-src/third_party/archivo/OFL.txt") (Join-Path $bin "OFL-Archivo.txt") -Force
$programs = "app/Release/roborumble.exe", "launcher/Release/re-roborumble-launcher.exe", "tests/Release/roborumble_test.exe"
foreach ($exe in $programs) {
	try { Copy-Item (Join-Path $build $exe) $bin -Force }
	catch { throw "$(Split-Path -Leaf $exe) is running and locked: close it, then build again" }
}
Write-Host "built: $bin/roborumble.exe, $bin/re-roborumble-launcher.exe, $bin/roborumble_test.exe"
# Next to the game data, where it starts without switches.
if (Test-Path $Game) {
	foreach ($exe in "roborumble.exe", "re-roborumble-launcher.exe") {
		try { Copy-Item (Join-Path $bin $exe) $Game -Force }
		catch { Write-Warning "$exe in the game folder is running and was not replaced" }
	}
}

if (-not $NoTest) {
	$env:ROBORUMBLE_BACKGROUND = "1"
	Invoke-Limited "roborumble_test" $TestTimeout (Join-Path $bin "roborumble_test.exe") @($Game)
}
