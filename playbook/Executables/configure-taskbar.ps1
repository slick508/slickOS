<#
.SYNOPSIS
    Cleans Windows taskbar pins via IPinnedList3 COM so ONLY File Explorer and the
    installed/chosen browser remain pinned, enforces centered taskbar (TaskbarAl=1),
    and registers a one-shot RunOnce script to re-assert solid #000000 wallpaper,
    raw mouse, and clean taskbar on first logon after reboot.
#>
$ErrorActionPreference = "SilentlyContinue"

$csPath = Join-Path $PSScriptRoot "SlickNative.cs"
$slickDir = "C:\ProgramData\slickOS"
if (-not (Test-Path $slickDir)) { New-Item -ItemType Directory -Path $slickDir -Force | Out-Null }
if (Test-Path $csPath) {
    Copy-Item $csPath (Join-Path $slickDir "SlickNative.cs") -Force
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

# Unpin everything except File Explorer and chosen browser
try {
    $pins = [SlickOS.TaskbarNative]::ListPins()
    $hasExplorer = $false
    $hasBrowser  = $false

    foreach ($pin in $pins) {
        $sig = "$($pin.Name)|$($pin.Path)|$($pin.AppId)"
        $isExplorer = ($sig -match "explorer\.exe|Microsoft\.Windows\.Explorer|File Explorer|Explorador de Arquivos")
        $isChosenBrowser = ($null -ne $chosenBrowser) -and ($sig -match $chosenBrowser.Pattern)

        if ($isExplorer) {
            $hasExplorer = $true
            continue
        }
        if ($isChosenBrowser) {
            $hasBrowser = $true
            continue
        }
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

# Register one-shot RunOnce polish script so first logon preserves 4K slickOS wallpaper & raw mouse
$firstLogonScript = Join-Path $slickDir "first-logon.ps1"
$firstLogonContent = @'
$ErrorActionPreference = "SilentlyContinue"
$cs = "C:\ProgramData\slickOS\SlickNative.cs"
$wp = "C:\ProgramData\slickOS\wallpaper.png"
if (Test-Path $cs) {
    try {
        Add-Type -Path $cs -ErrorAction SilentlyContinue
        if (Test-Path $wp) {
            [SlickOS.MouseAndVisualNative]::SetWallpaperFile($wp)
        } else {
            [SlickOS.MouseAndVisualNative]::SetSolidBlackWallpaper()
        }
        [SlickOS.MouseAndVisualNative]::ApplyCompetitiveVisuals()
        [SlickOS.MouseAndVisualNative]::ApplyRawMouse()
    } catch {}
}
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "TaskbarAl" -Value 1 -Type DWord -Force
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "TaskbarDa" -Value 0 -Type DWord -Force
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "TaskbarMn" -Value 0 -Type DWord -Force
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "ShowTaskViewButton" -Value 0 -Type DWord -Force
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Search" -Name "SearchboxTaskbarMode" -Value 0 -Type DWord -Force
'@
$firstLogonContent | Out-File -FilePath $firstLogonScript -Encoding utf8 -Force

$runOnce = "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\RunOnce"
if (-not (Test-Path $runOnce)) { New-Item -Path $runOnce -Force | Out-Null }
Set-ItemProperty -Path $runOnce -Name "slickOSFirstLogon" -Value "powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$firstLogonScript`"" -Type String -Force
