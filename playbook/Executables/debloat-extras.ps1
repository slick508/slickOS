<#
.SYNOPSIS
    Cleanly uninstalls OneDrive (without deleting user files), disables legacy Windows
    optional features and Recall, and optionally removes Microsoft Store or Xbox apps.
#>
[CmdletBinding()]
param(
    [switch]$RemoveStore,
    [switch]$RemoveXbox
)

$ErrorActionPreference = "SilentlyContinue"

if ($RemoveStore) {
    Get-AppxPackage -AllUsers -Name "Microsoft.WindowsStore" | Remove-AppxPackage -AllUsers
    Get-AppxProvisionedPackage -Online | Where-Object { $_.DisplayName -eq "Microsoft.WindowsStore" } | Remove-AppxProvisionedPackage -Online -AllUsers
    exit 0
}

if ($RemoveXbox) {
    $xboxApps = @(
        "Microsoft.GamingApp",
        "Microsoft.XboxGamingOverlay",
        "Microsoft.XboxGameOverlay",
        "Microsoft.XboxIdentityProvider",
        "Microsoft.XboxSpeechToTextOverlay",
        "Microsoft.Xbox.TCUI"
    )
    foreach ($app in $xboxApps) {
        Get-AppxPackage -AllUsers -Name $app | Remove-AppxPackage -AllUsers
        Get-AppxProvisionedPackage -Online | Where-Object { $_.DisplayName -eq $app } | Remove-AppxProvisionedPackage -Online -AllUsers
    }
    exit 0
}

# 1. Cleanly uninstall OneDrive (never deletes user OneDrive folders/files)
Get-Process -Name "OneDrive" -ErrorAction SilentlyContinue | Stop-Process -Force
$oneDrivePaths = @(
    (Join-Path $env:SystemRoot "System32\OneDriveSetup.exe"),
    (Join-Path $env:SystemRoot "SysWOW64\OneDriveSetup.exe")
)
foreach ($od in $oneDrivePaths) {
    if (Test-Path $od) {
        $p = Start-Process -FilePath $od -ArgumentList "/uninstall" -PassThru -WindowStyle Hidden
        if ($p -and -not $p.WaitForExit(180000)) {
            & taskkill.exe /T /F /PID $p.Id 2>$null | Out-Null
        }
    }
}
Get-AppxPackage -AllUsers -Name "*OneDrive*" | Remove-AppxPackage -AllUsers
Get-AppxProvisionedPackage -Online | Where-Object { $_.DisplayName -like "*OneDrive*" } | Remove-AppxProvisionedPackage -Online -AllUsers
Remove-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run" -Name "OneDriveSetup" -ErrorAction SilentlyContinue
Remove-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run" -Name "OneDrive" -ErrorAction SilentlyContinue

# 2. Disable legacy optional features & Recall (if present)
$features = @(
    "SMB1Protocol",
    "WorkFolders-Client",
    "Printing-XPSServices-Features",
    "MSRDC-Infrastructure",
    "Recall"
)
foreach ($f in $features) {
    $state = (Get-WindowsOptionalFeature -Online -FeatureName $f -ErrorAction SilentlyContinue).State
    if ($state -eq "Enabled") {
        Disable-WindowsOptionalFeature -Online -FeatureName $f -NoRestart -ErrorAction SilentlyContinue | Out-Null
    }
}
