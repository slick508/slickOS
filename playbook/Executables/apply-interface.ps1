<#
.SYNOPSIS
    Applies live slickOS competitive visual effects (ClearType ON, heavy animations OFF,
    pointer shadow OFF) and installs/applies the 4K slickOS wallpaper (C:\ProgramData\slickOS\wallpaper.png).
#>
$ErrorActionPreference = "SilentlyContinue"

$csPath = Join-Path $PSScriptRoot "SlickNative.cs"
if (Test-Path $csPath) {
    try { Add-Type -Path $csPath -ErrorAction SilentlyContinue } catch {}
}

# Copy 4K wallpaper to persistent slickOS folder
$slickDir = "C:\ProgramData\slickOS"
if (-not (Test-Path $slickDir)) { New-Item -ItemType Directory -Path $slickDir -Force | Out-Null }
$srcWp = Join-Path $PSScriptRoot "wallpaper.png"
$dstWp = Join-Path $slickDir "wallpaper.png"
if (Test-Path $srcWp) {
    Copy-Item -Path $srcWp -Destination $dstWp -Force
}

$desktopKey = "HKCU:\Control Panel\Desktop"
Set-ItemProperty -Path $desktopKey -Name "WallpaperStyle" -Value "10" -Type String -Force
Set-ItemProperty -Path $desktopKey -Name "TileWallpaper" -Value "0" -Type String -Force
Set-ItemProperty -Path "HKCU:\Control Panel\Colors" -Name "Background" -Value "0 0 0" -Type String -Force

if (Test-Path $dstWp) {
    Set-ItemProperty -Path $desktopKey -Name "Wallpaper" -Value $dstWp -Type String -Force
}

try {
    [SlickOS.MouseAndVisualNative]::ApplyCompetitiveVisuals()
    if (Test-Path $dstWp) {
        [SlickOS.MouseAndVisualNative]::SetWallpaperFile($dstWp)
    } else {
        [SlickOS.MouseAndVisualNative]::SetSolidBlackWallpaper()
    }
} catch {}
