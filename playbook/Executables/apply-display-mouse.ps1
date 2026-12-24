<#
.SYNOPSIS
    Sets every active monitor to its maximum non-interlaced refresh rate (Hz)
    and applies raw mouse settings ((None) scheme, pointer shadow OFF, Enhance Pointer Precision OFF,
    sensitivity 10) via Win32 API.
#>
$ErrorActionPreference = "SilentlyContinue"

$csPath = Join-Path $PSScriptRoot "SlickNative.cs"
if (Test-Path $csPath) {
    try {
        Add-Type -Path $csPath -ErrorAction SilentlyContinue
    } catch {}
}

# 1. Max monitor refresh rate (Hz)
try {
    $displays = [SlickOS.DisplayNative]::GetDisplays()
    foreach ($d in $displays) {
        if ($d.MaxHz -gt $d.CurrentHz) {
            [SlickOS.DisplayNative]::SetRefreshRate($d.Device, $d.MaxHz) | Out-Null
        }
    }
} catch {}

# 2. Raw mouse via Win32 + Cursor Scheme (None)
$cursorKey = "HKCU:\Control Panel\Cursors"
if (-not (Test-Path $cursorKey)) { New-Item -Path $cursorKey -Force | Out-Null }
Set-ItemProperty -Path $cursorKey -Name "(Default)" -Value "" -Type String -Force
Set-ItemProperty -Path $cursorKey -Name "Scheme Source" -Value 0 -Type DWord -Force
$cursorNames = @(
    "AppStarting", "Arrow", "Crosshair", "Hand", "Help", "IBeam", "No",
    "NWPen", "Person", "Pin", "SizeAll", "SizeNESW", "SizeNS", "SizeNWSE",
    "SizeWE", "UpArrow", "Wait"
)
foreach ($cn in $cursorNames) {
    Set-ItemProperty -Path $cursorKey -Name $cn -Value "" -Type String -Force
}

try {
    [SlickOS.MouseAndVisualNative]::ApplyRawMouse()
} catch {}
