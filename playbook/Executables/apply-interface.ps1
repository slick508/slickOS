<#
.SYNOPSIS
    Applies live slickOS competitive visual effects (ClearType ON, heavy animations OFF,
    pointer shadow OFF) and applies the 4K slickOS wallpaper in the current user session.
    Reads pre-staged files from C:\ProgramData\slickOS\ (no ProgramData writes needed).
#>
$ErrorActionPreference = "SilentlyContinue"

$slickDir = "C:\ProgramData\slickOS"
$csPath = Join-Path $slickDir "SlickNative.cs"
if (-not (Test-Path $csPath)) { $csPath = Join-Path $PSScriptRoot "SlickNative.cs" }
if (Test-Path $csPath) {
    try { Add-Type -Path $csPath -ErrorAction SilentlyContinue } catch {}
}

$wpPath = Join-Path $slickDir "wallpaper.png"
if (-not (Test-Path $wpPath)) { $wpPath = Join-Path $PSScriptRoot "wallpaper.png" }

$desktopKey = "HKCU:\Control Panel\Desktop"
Set-ItemProperty -Path $desktopKey -Name "WallpaperStyle" -Value "10" -Type String -Force
Set-ItemProperty -Path $desktopKey -Name "TileWallpaper" -Value "0" -Type String -Force
Set-ItemProperty -Path "HKCU:\Control Panel\Colors" -Name "Background" -Value "0 0 0" -Type String -Force

if (Test-Path $wpPath) {
    Set-ItemProperty -Path $desktopKey -Name "Wallpaper" -Value $wpPath -Type String -Force
}

try {
    [SlickOS.MouseAndVisualNative]::ApplyCompetitiveVisuals()
    if (Test-Path $wpPath) {
        [SlickOS.MouseAndVisualNative]::SetWallpaperFile($wpPath)
    } else {
        [SlickOS.MouseAndVisualNative]::SetSolidBlackWallpaper()
    }
} catch {}
