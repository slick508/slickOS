<#
.SYNOPSIS
    Cleans Windows taskbar pins via IPinnedList3 COM so ONLY File Explorer and the
    installed/chosen browser remain pinned, enforces centered taskbar (TaskbarAl=1),
    and registers RunOnce to run the pre-staged C:\ProgramData\slickOS\first-logon.ps1
    after reboot (zero writes to ProgramData from non-elevated currentUser).
#>
$ErrorActionPreference = "SilentlyContinue"

$slickDir = "C:\ProgramData\slickOS"
$csPath = Join-Path $slickDir "SlickNative.cs"
if (-not (Test-Path $csPath)) { $csPath = Join-Path $PSScriptRoot "SlickNative.cs" }
if (Test-Path $csPath) {
    try { Add-Type -Path $csPath -ErrorAction SilentlyContinue } catch {}
}

# Detect primary installed browser (preferring user-installed browsers over Edge)
$browserCandidates = @(
    @{ Name = "Brave";   Exe = "${env:ProgramFiles}\BraveSoftware\Brave-Browser\Application\brave.exe"; Pattern = "brave" },
    @{ Name = "Brave";   Exe = "${env:LOCALAPPDATA}\BraveSoftware\Brave-Browser\Application\brave.exe"; Pattern = "brave" },
    @{ Name = "Chrome";  Exe = "${env:ProgramFiles}\Google\Chrome\Application\chrome.exe"; Pattern = "chrome" },
    @{ Name = "Chrome";  Exe = "${env:ProgramFiles(x86)}\Google\Chrome\Application\chrome.exe"; Pattern = "chrome" },
    @{ Name = "Firefox"; Exe = "${env:ProgramFiles}\Mozilla Firefox\firefox.exe"; Pattern = "firefox" },
    @{ Name = "Edge";    Exe = "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe"; Pattern = "msedge|edge" }
)
$chosenBrowser = $browserCandidates | Where-Object { Test-Path $_.Exe } | Select-Object -First 1

try {
    $pins = [SlickOS.TaskbarNative]::ListPins()
    $hasExplorer = $false
    $hasBrowser  = $false

    foreach ($pin in $pins) {
        $sig = "$($pin.Name)|$($pin.Path)|$($pin.AppId)"
        $isExplorer = ($sig -match "explorer\.exe|Microsoft\.Windows\.Explorer|File Explorer|Explorador de Arquivos")
        $isChosenBrowser = ($null -ne $chosenBrowser) -and ($sig -match $chosenBrowser.Pattern)

        if ($isExplorer) { $hasExplorer = $true; continue }
        if ($isChosenBrowser) { $hasBrowser = $true; continue }
        [SlickOS.TaskbarNative]::UnpinId($pin.Id)
    }

    if (-not $hasExplorer) {
        [SlickOS.TaskbarNative]::PinFile((Join-Path $env:SystemRoot "explorer.exe"))
    }
    if ($chosenBrowser -and -not $hasBrowser) {
        [SlickOS.TaskbarNative]::PinFile($chosenBrowser.Exe)
    }
} catch {}

# Ensure taskbar alignment is centered (TaskbarAl = 1)
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "TaskbarAl" -Value 1 -Type DWord -Force

# Register RunOnce to run elevated-staged first-logon.ps1 on first logon after reboot
$firstLogonScript = Join-Path $slickDir "first-logon.ps1"
if (Test-Path $firstLogonScript) {
    $runOnce = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\RunOnce"
    if (-not (Test-Path $runOnce)) { New-Item -Path $runOnce -Force | Out-Null }
    Set-ItemProperty -Path $runOnce -Name "slickOSFirstLogon" -Value "powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$firstLogonScript`"" -Type String -Force
}
