# Takes all pictures of the gallery again and writes the gallery into the README.
#   pwsh -File tools/shots.ps1 [-Game <folder>]   take the pictures (needs game data and tools/build.ps1 before)
#   pwsh -File tools/shots.ps1 -Check             only check: the gallery of the README matches docs/images/shots.txt
#                                                 and all pictures are there
# From re-playbook/templates/tools/shots.ps1 (handbook chapter 21). Instead of starting the game once per picture, one
# run of the test program draws all scenes (tests/test_gallery.cpp): in the background, no window, the software renderer.
param([string]$Game = "", [switch]$Check)
$ErrorActionPreference = "Stop"

$repo = Split-Path -Parent $PSScriptRoot
$images = Join-Path $repo "docs/images"
$list = Join-Path $images "shots.txt"
if (-not (Test-Path $list)) { throw "docs/images/shots.txt is missing" }
$shots = @(Get-Content $list -Encoding utf8 | Where-Object { $_.Trim() -and -not $_.TrimStart().StartsWith("#") } | ForEach-Object {
	$name, $caption = $_ -split "\|", 2 | ForEach-Object { $_.Trim() }
	if ($name -notmatch '^[a-z0-9-]+$') { throw "name '$name' in shots.txt: only a-z, 0-9 and -" }
	[pscustomobject]@{ Name = $name; Caption = $caption }
})

function Set-Gallery([string]$text) {
	$rows = @("| | |", "|---|---|")
	for ($i = 0; $i -lt $shots.Count; $i += 2) {
		$cells = @(foreach ($s in $shots[$i..([Math]::Min($i + 1, $shots.Count - 1))]) { "![$($s.Caption)](docs/images/$($s.Name).jpg)<br>$($s.Caption)" })
		if ($cells.Count -eq 1) { $cells += "" }
		$rows += "| $($cells -join ' | ') |"
	}
	$block = "<!-- gallery:start -->`n$($rows -join "`n")`n<!-- gallery:end -->"
	if ($text -notmatch "<!-- gallery:start -->") { throw "the README has no <!-- gallery:start --> marker" }
	return [regex]::Replace($text, "(?s)<!-- gallery:start -->.*?<!-- gallery:end -->", { param($m) $block })
}

$readmePath = Join-Path $repo "README.md"
$readme = (Get-Content $readmePath -Raw -Encoding utf8) -replace "`r`n", "`n"

if ($Check) {
	$missing = @($shots | Where-Object { -not (Test-Path (Join-Path $images "$($_.Name).jpg")) } | ForEach-Object { "docs/images/$($_.Name).jpg" })
	$stale = (Set-Gallery $readme) -ne $readme
	if ($missing.Count) { Write-Host "pictures missing: $($missing -join ', ')" }
	if ($stale) { Write-Host "the gallery in the README does not match docs/images/shots.txt: pwsh -File tools/shots.ps1" }
	if ($missing.Count -or $stale) { exit 1 }
	Write-Host "gallery fits ($($shots.Count) pictures)"
	exit 0
}

# A worktree has no game data of its own: take that of the main work tree.
if (-not $Game) {
	$Game = Join-Path $repo ".local/game"
	if (-not (Test-Path $Game)) {
		$common = git -C $repo rev-parse --path-format=absolute --git-common-dir
		$Game = Join-Path (Split-Path -Parent $common) ".local/game"
	}
}
$exe = Join-Path $repo ".local/bin/roborumble_test.exe"
if (-not (Test-Path $exe)) { throw "$exe is missing: pwsh -File tools/build.ps1 first" }
$raw = Join-Path $repo ".local/shots/$(Get-Date -Format 'yyyyMMdd-HHmmss')"
New-Item -ItemType Directory -Force $raw | Out-Null

$env:ROBORUMBLE_BACKGROUND = "1"
$env:ROBORUMBLE_GALLERY = $raw
$info = [Diagnostics.ProcessStartInfo]::new($exe)
$info.ArgumentList.Add($Game)
$info.ArgumentList.Add("gallery_pictures")
$process = [Diagnostics.Process]::Start($info)
try {
	if (-not $process.WaitForExit(300000)) { throw "the pictures were not done after 300 s" }
	if ($process.ExitCode -ne 0) { throw "roborumble_test failed with exit code $($process.ExitCode)" }
}
finally {
	if (-not $process.HasExited) { $process.Kill($true) }
	$env:ROBORUMBLE_GALLERY = $null
}

Add-Type -AssemblyName System.Drawing
$jpeg = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq "image/jpeg" }
$quality = [System.Drawing.Imaging.EncoderParameters]::new(1)
$quality.Param[0] = [System.Drawing.Imaging.EncoderParameter]::new([System.Drawing.Imaging.Encoder]::Quality, [long]88)
foreach ($s in $shots) {
	$png = Join-Path $raw "$($s.Name).png"
	if (-not (Test-Path $png)) { throw "no scene '$($s.Name)' in tests/test_gallery.cpp" }
	$src = [System.Drawing.Image]::FromFile($png)
	$dst = [System.Drawing.Bitmap]::new(1024, [int][Math]::Round($src.Height * 1024 / $src.Width))
	$g = [System.Drawing.Graphics]::FromImage($dst)
	$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
	$g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half  # else the edge is half see-through
	$g.DrawImage($src, 0, 0, $dst.Width, $dst.Height)
	$g.Dispose(); $src.Dispose()
	$dst.Save((Join-Path $images "$($s.Name).jpg"), $jpeg, $quality)
	$dst.Dispose()
}
[System.IO.File]::WriteAllText($readmePath, (Set-Gallery $readme), [System.Text.UTF8Encoding]::new($false))
Write-Host "gallery updated ($($shots.Count) pictures), raw pictures in $raw"
