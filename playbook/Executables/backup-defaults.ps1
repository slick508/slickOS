<#
.SYNOPSIS
    Saves a full pre-install snapshot of Windows settings, services, power scheme, BCD,
    and hardware/laptop detection to C:\ProgramData\slickOS\backups\.
#>
$ErrorActionPreference = "SilentlyContinue"

$SlickRoot = "C:\ProgramData\slickOS"
$BackupDir = Join-Path $SlickRoot "backups"
if (-not (Test-Path $BackupDir)) {
    New-Item -ItemType Directory -Path $BackupDir -Force | Out-Null
}

# Stage shared assets into C:\ProgramData\slickOS while elevated (avoids ACL errors in currentUser tasks)
foreach ($asset in @("SlickNative.cs", "wallpaper.png")) {
    $srcAsset = Join-Path $PSScriptRoot $asset
    if (Test-Path $srcAsset) {
        Copy-Item -Path $srcAsset -Destination (Join-Path $SlickRoot $asset) -Force
    }
}

# Robust Laptop vs Desktop detection (ChassisTypes + Win32_Battery)
$portableChassis = @(8, 9, 10, 11, 12, 14, 18, 21, 30, 31, 32)
$desktopChassis  = @(3, 4, 5, 6, 7, 13, 15, 16, 24, 35, 36)
$enclosure = Get-CimInstance Win32_SystemEnclosure -ErrorAction SilentlyContinue
$chassisTypes = @()
if ($enclosure -and $enclosure.ChassisTypes) {
    $chassisTypes = @($enclosure.ChassisTypes | ForEach-Object { [int]$_ })
}
$hasBattery = $null -ne (Get-CimInstance Win32_Battery -ErrorAction SilentlyContinue)
$isPortableChassis = ($chassisTypes | Where-Object { $portableChassis -contains $_ }).Count -gt 0
$isDesktopChassis  = ($chassisTypes | Where-Object { $desktopChassis -contains $_ }).Count -gt 0
$isLaptop = $isPortableChassis -or ($hasBattery -and -not $isDesktopChassis)

$Os  = Get-CimInstance Win32_OperatingSystem
$Cpu = Get-CimInstance Win32_Processor | Select-Object -First 1

[ordered]@{
    DeviceType   = if ($isLaptop) { "Laptop" } else { "Desktop" }
    IsLaptop     = $isLaptop
    HasBattery   = $hasBattery
    ChassisTypes = $chassisTypes
    CpuName      = $Cpu.Name
    WindowsBuild = $Os.BuildNumber
} | ConvertTo-Json | Out-File -FilePath (Join-Path $BackupDir "device-info.json") -Encoding utf8

# Backup all Windows Services startup values once
$ServicesBackup = Join-Path $BackupDir "services-original.csv"
if (-not (Test-Path $ServicesBackup)) {
    $svcList = Get-ChildItem "HKLM:\SYSTEM\CurrentControlSet\Services" -ErrorAction SilentlyContinue | ForEach-Object {
        $p = Get-ItemProperty -Path $_.PSPath -ErrorAction SilentlyContinue
        if ($null -ne $p.Start) {
            [PSCustomObject]@{
                Name             = $_.PSChildName
                Start            = $p.Start
                DelayedAutostart = $p.DelayedAutostart
            }
        }
    }
    $svcList | Export-Csv -Path $ServicesBackup -NoTypeInformation -Encoding utf8
}

# Pre-install snapshot (never overwrites original factory snapshot)
$SnapshotFile = Join-Path $BackupDir "pre-install-snapshot.json"
if (Test-Path $SnapshotFile) { exit 0 }

function Read-RegValue {
    param([string]$Path, [string]$Name)
    if (-not (Test-Path $Path)) { return @{ Exists = $false; Value = $null } }
    $props = Get-ItemProperty -Path $Path -Name $Name -ErrorAction SilentlyContinue
    if ($null -eq $props -or $null -eq $props.$Name) { return @{ Exists = $false; Value = $null } }
    return @{ Exists = $true; Value = $props.$Name }
}

$Snapshot = [ordered]@{
    TimestampUtc      = (Get-Date).ToUniversalTime().ToString("o")
    PlaybookVersion   = "2.0.0"
    WindowsCaption    = $Os.Caption
    WindowsBuild      = $Os.BuildNumber
    CpuName           = $Cpu.Name
    IsLaptop          = $isLaptop
    ActivePowerScheme = (powercfg /getactivescheme)
    BcdEnum           = ((bcdedit /enum "{current}") -join "`n")
    Registry          = [ordered]@{
        Win32PrioritySeparation = Read-RegValue "HKLM:\SYSTEM\CurrentControlSet\Control\PriorityControl" "Win32PrioritySeparation"
        SystemResponsiveness    = Read-RegValue "HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile" "SystemResponsiveness"
        NetworkThrottlingIndex  = Read-RegValue "HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile" "NetworkThrottlingIndex"
        HwSchMode               = Read-RegValue "HKLM:\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" "HwSchMode"
        FthEnabled              = Read-RegValue "HKLM:\SOFTWARE\Microsoft\FTH" "Enabled"
        PowerThrottlingOff      = Read-RegValue "HKLM:\SYSTEM\CurrentControlSet\Control\Power\PowerThrottling" "PowerThrottlingOff"
        HiberbootEnabled        = Read-RegValue "HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Power" "HiberbootEnabled"
        VbsEnabled              = Read-RegValue "HKLM:\SYSTEM\CurrentControlSet\Control\DeviceGuard" "EnableVirtualizationBasedSecurity"
        HvciEnabled             = Read-RegValue "HKLM:\SYSTEM\CurrentControlSet\Control\DeviceGuard\Scenarios\HypervisorEnforcedCodeIntegrity" "Enabled"
        SmbThrottling           = Read-RegValue "HKLM:\SYSTEM\CurrentControlSet\Services\LanmanServer\Parameters" "EnableBandwidthThrottling"
    }
}

$Snapshot | ConvertTo-Json -Depth 5 | Out-File -FilePath $SnapshotFile -Encoding utf8
