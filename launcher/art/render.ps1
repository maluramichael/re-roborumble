# Renders the two drawings of the launcher's box (title.svg, lettering.svg) to the PNG files the launcher embeds, with
# a headless Edge, and takes the icon from app/roborumble.ico. Run after a change:
#   pwsh -File launcher/art/render.ps1
# The drawings are our own (design study of the shared launcher look); nothing comes from the game.
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$edge = "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe"
$profileDir = Join-Path $PSScriptRoot "../../.local/edge-render"
$png = [System.Drawing.Imaging.ImageFormat]::Png
foreach ($art in @(@("title", 960, 1120), @("lettering", 960, 390))) {
	$name, $width, $height = $art
	$shot = Join-Path $profileDir "$name-shot.png"
	$null = New-Item -ItemType Directory -Force $profileDir
	Remove-Item $shot -ErrorAction SilentlyContinue
	$uri = ([Uri](Join-Path $PSScriptRoot "$name.svg")).AbsoluteUri
	# The window is larger than the drawing: headless Edge leaves part of it to a frame. The drawing is cut out below.
	$run = Start-Process $edge -PassThru -ArgumentList "--headless=new", "--disable-gpu", "--hide-scrollbars",
		"--user-data-dir=`"$profileDir`"", "--default-background-color=00000000",
		"--window-size=$($width + 200),$($height + 200)", "--screenshot=`"$shot`"", "`"$uri`""
	if (-not $run.WaitForExit(60000)) { $run.Kill($true); throw "Edge did not end" }
	$whole = [System.Drawing.Bitmap]::new($shot)
	$cut = $whole.Clone([System.Drawing.Rectangle]::new(0, 0, $width, $height), $whole.PixelFormat)
	$cut.Save((Join-Path $PSScriptRoot "$name.png"), $png)
	$whole.Dispose()
}
# The 256 px picture of the icon: a BMP entry (header, then BGRA rows from the bottom up).
$ico = [IO.File]::ReadAllBytes((Join-Path $PSScriptRoot "../../app/roborumble.ico"))
$entry = 0..([BitConverter]::ToUInt16($ico, 4) - 1) | ForEach-Object { 6 + 16 * $_ } | Where-Object { $ico[$_] -eq 0 }
$start = [BitConverter]::ToInt32($ico, $entry + 12) + 40
$icon = [System.Drawing.Bitmap]::new(256, 256, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$bits = $icon.LockBits([System.Drawing.Rectangle]::new(0, 0, 256, 256), "WriteOnly", $icon.PixelFormat)
for ($y = 0; $y -lt 256; $y++) {
	[Runtime.InteropServices.Marshal]::Copy($ico, $start + (255 - $y) * 1024, [IntPtr]::Add($bits.Scan0, $y * $bits.Stride), 1024)
}
$icon.UnlockBits($bits)
$icon.Save((Join-Path $PSScriptRoot "icon.png"), $png)
