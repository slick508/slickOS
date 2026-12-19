<#
.SYNOPSIS
    Salva um snapshot completo do estado original do Windows em C:\ProgramData\slickOS\backups\
    antes de qualquer modificacao do slickOS, garantindo reversao limpa no futuro.
#>
$ErrorActionPreference = "SilentlyContinue"

$BackupDir = "C:\ProgramData\slickOS\backups"
if (-not (Test-Path $BackupDir)) {
    New-Item -ItemType Directory -Path $BackupDir -Force | Out-Null
}

$SnapshotFile = Join-Path $BackupDir "pre-install-snapshot.json"

# Nao sobrescreve um snapshot original ja existente (preserva o estado de fabrica)
if (Test-Path $SnapshotFile) {
    exit 0
}

function Read-RegValue {
    param([string]$Path, [string]$Name)
    if (-not (Test-Path $Path)) { return @{ Exists = $false; Value = $null } }
    $props = Get-ItemProperty -Path $Path -Name $Name -ErrorAction SilentlyContinue
    if ($null -eq $props -or $null -eq $props.$Name) {
        return @{ Exists = $false; Value = $null }
    }
    return @{ Exists = $true; Value = $props.$Name }
}

$Os = Get-CimInstance Win32_OperatingSystem
$Cpu = Get-CimInstance Win32_Processor | Select-Object -First 1

$Snapshot = [ordered]@{
    TimestampUtc = (Get-Date).ToUniversalTime().ToString("o")
    PlaybookVersion = "1.0.0"
    WindowsCaption = $Os.Caption
    WindowsBuild = $Os.BuildNumber
    CpuName = $Cpu.Name
    ActivePowerScheme = (powercfg /getactivescheme)
    BcdEnum = ((bcdedit /enum "{current}") -join "`n")
    Registry = [ordered]@{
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
