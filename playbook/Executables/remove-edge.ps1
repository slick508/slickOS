<#
.SYNOPSIS
    Safely removes Microsoft Edge ONLY if another browser (Chrome, Brave, Firefox, etc.)
    is installed. Uses the EEA region uninstall path while preserving Microsoft Edge WebView2
    and blocking Edge auto-reinstall. If no other browser exists, keeps Edge and disables
    Startup Boost and Background Mode.
#>
$ErrorActionPreference = "SilentlyContinue"

function Test-AlternativeBrowserInstalled {
    $knownPaths = @(
        "${env:ProgramFiles}\BraveSoftware\Brave-Browser\Application\brave.exe",
        "${env:ProgramFiles(x86)}\BraveSoftware\Brave-Browser\Application\brave.exe",
        "${env:LOCALAPPDATA}\BraveSoftware\Brave-Browser\Application\brave.exe",
        "${env:ProgramFiles}\Google\Chrome\Application\chrome.exe",
        "${env:ProgramFiles(x86)}\Google\Chrome\Application\chrome.exe",
        "${env:LOCALAPPDATA}\Google\Chrome\Application\chrome.exe",
        "${env:ProgramFiles}\Mozilla Firefox\firefox.exe",
        "${env:ProgramFiles(x86)}\Mozilla Firefox\firefox.exe",
        "${env:ProgramFiles}\LibreWolf\librewolf.exe",
        "${env:ProgramFiles}\Zen Browser\zen.exe",
        "${env:LOCALAPPDATA}\Programs\Opera\opera.exe",
        "${env:LOCALAPPDATA}\Vivaldi\Application\vivaldi.exe"
    )
    foreach ($p in $knownPaths) {
        if (Test-Path $p) { return $true }
    }
    return $false
}

# Safety gate: never leave the system without a browser
if (-not (Test-AlternativeBrowserInstalled)) {
    $edgePol = "HKLM:\SOFTWARE\Policies\Microsoft\Edge"
    if (-not (Test-Path $edgePol)) { New-Item -Path $edgePol -Force | Out-Null }
    Set-ItemProperty -Path $edgePol -Name "StartupBoostEnabled" -Value 0 -Type DWord -Force
    Set-ItemProperty -Path $edgePol -Name "BackgroundModeEnabled" -Value 0 -Type DWord -Force
    exit 0
}

function Invoke-Timed($file, $arguments, $minutes) {
    $p = Start-Process -FilePath $file -ArgumentList $arguments -PassThru -WindowStyle Hidden
    if ($p -and -not $p.WaitForExit($minutes * 60000)) {
        & taskkill.exe /T /F /PID $p.Id 2>$null | Out-Null
    }
}

$geoKeys   = @("Registry::HKEY_USERS\.DEFAULT\Control Panel\International\Geo", "HKCU:\Control Panel\International\Geo")
$devRegKey = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Control Panel\DeviceRegion"

$origGeo = @{}
foreach ($k in $geoKeys) {
    $origGeo[$k] = Get-ItemProperty -Path $k -ErrorAction SilentlyContinue
    if (-not (Test-Path $k)) { New-Item -Path $k -Force | Out-Null }
    Set-ItemProperty -Path $k -Name "Nation" -Value "84" -Type String -Force
    Set-ItemProperty -Path $k -Name "Name"   -Value "FR" -Type String -Force
}
$origDevReg = (Get-ItemProperty -Path $devRegKey -Name "DeviceRegion" -ErrorAction SilentlyContinue).DeviceRegion
if (-not (Test-Path $devRegKey)) { New-Item -Path $devRegKey -Force | Out-Null }
Set-ItemProperty -Path $devRegKey -Name "DeviceRegion" -Value 84 -Type DWord -Force

Get-Process -Name "msedge", "MicrosoftEdgeUpdate" -ErrorAction SilentlyContinue | Stop-Process -Force

Remove-ItemProperty -Path "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Microsoft Edge" -Name "NoRemove" -ErrorAction SilentlyContinue
if (-not (Test-Path "HKLM:\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdateDev")) {
    New-Item -Path "HKLM:\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdateDev" -Force | Out-Null
}
Set-ItemProperty -Path "HKLM:\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdateDev" -Name "AllowUninstall" -Value 1 -Type DWord -Force

$state = "HKLM:\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\ClientState\{56EB18F8-B008-4CBD-B6D2-8C97FE7E9062}"
if (Test-Path $state) {
    Remove-ItemProperty -Path $state -Name "experiment_control_labels" -ErrorAction SilentlyContinue
    $stub = Join-Path $env:SystemRoot "SystemApps\Microsoft.MicrosoftEdge_8wekyb3d8bbwe"
    New-Item -ItemType Directory -Path $stub -Force | Out-Null
    New-Item -ItemType File -Path (Join-Path $stub "MicrosoftEdge.exe") -Force | Out-Null
    $info = Get-ItemProperty -Path $state
    if ($info.UninstallString -and $info.UninstallArguments -and (Test-Path $info.UninstallString)) {
        $windir = $env:windir
        $env:windir = ""
        Invoke-Timed $info.UninstallString "$($info.UninstallArguments) --force-uninstall --delete-profile" 5
        $env:windir = $windir
    }
}

$edgeApp = "${env:ProgramFiles(x86)}\Microsoft\Edge\Application"
if (Test-Path (Join-Path $edgeApp "msedge.exe")) {
    $setup = Get-ChildItem -Path $edgeApp -Recurse -Filter "setup.exe" |
             Where-Object { $_.FullName -like "*\Installer\setup.exe" } |
             Sort-Object FullName -Descending | Select-Object -First 1
    if ($setup) {
        Invoke-Timed $setup.FullName "--uninstall --system-level --force-uninstall --delete-profile" 5
    }
}

# Remove Edge Appx packages while strictly preserving WebView2
Get-AppxPackage -AllUsers -Name "*MicrosoftEdge*" |
    Where-Object { $_.Name -notlike "*WebView*" } |
    Remove-AppxPackage -AllUsers
Get-AppxProvisionedPackage -Online |
    Where-Object { $_.DisplayName -like "*MicrosoftEdge*" -and $_.DisplayName -notlike "*WebView*" } |
    Remove-AppxProvisionedPackage -Online -AllUsers

# Block Edge auto-reinstall while keeping WebView2 updates working
$euKey = "HKLM:\SOFTWARE\Microsoft\EdgeUpdate"
if (-not (Test-Path $euKey)) { New-Item -Path $euKey -Force | Out-Null }
Set-ItemProperty -Path $euKey -Name "DoNotUpdateToEdgeWithChromium" -Value 1 -Type DWord -Force

$euPol = "HKLM:\SOFTWARE\Policies\Microsoft\EdgeUpdate"
if (-not (Test-Path $euPol)) { New-Item -Path $euPol -Force | Out-Null }
Set-ItemProperty -Path $euPol -Name "InstallDefault" -Value 0 -Type DWord -Force
Set-ItemProperty -Path $euPol -Name "Install{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}" -Value 1 -Type DWord -Force
Set-ItemProperty -Path $euPol -Name "Update{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}" -Value 1 -Type DWord -Force

foreach ($svc in @("edgeupdate", "edgeupdatem", "MicrosoftEdgeElevationService")) {
    $sp = "HKLM:\SYSTEM\CurrentControlSet\Services\$svc"
    if (Test-Path $sp) { Set-ItemProperty -Path $sp -Name "Start" -Value 4 -Type DWord -Force }
}

# Remove leftover Edge shortcuts if Edge binary is gone
if (-not (Test-Path (Join-Path $edgeApp "msedge.exe"))) {
    $links = @(
        (Join-Path $env:ProgramData "Microsoft\Windows\Start Menu\Programs\Microsoft Edge.lnk"),
        (Join-Path $env:PUBLIC "Desktop\Microsoft Edge.lnk")
    )
    Get-ChildItem -Path "C:\Users" -Directory -Force | ForEach-Object {
        $links += Join-Path $_.FullName "Desktop\Microsoft Edge.lnk"
        $links += Join-Path $_.FullName "AppData\Roaming\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar\Microsoft Edge.lnk"
    }
    foreach ($l in $links) {
        if (Test-Path $l) { Remove-Item -Path $l -Force }
    }
}

# Restore original Geo/Region values
foreach ($k in $geoKeys) {
    $o = $origGeo[$k]
    foreach ($n in @("Nation", "Name")) {
        if ($o -and $o.$n) { Set-ItemProperty -Path $k -Name $n -Value $o.$n -Type String -Force }
        else { Remove-ItemProperty -Path $k -Name $n -ErrorAction SilentlyContinue }
    }
}
if ($null -ne $origDevReg) { Set-ItemProperty -Path $devRegKey -Name "DeviceRegion" -Value $origDevReg -Type DWord -Force }
else { Remove-ItemProperty -Path $devRegKey -Name "DeviceRegion" -ErrorAction SilentlyContinue }
