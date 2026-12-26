# The icon the launcher embeds (icon.png), out of app/roborumble.ico. Run after a change of the icon:
#   pwsh -File launcher/art/render.ps1
# title.png, lettering.png and spine.png are composed from the game's own art, their raw material stays in .local/.
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$png = [System.Drawing.Imaging.ImageFormat]::Png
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
