<#
.SYNOPSIS
    Creates and activates the hardware-aware power plan named exactly "slickOS".
    - Preserves CPU Idle (5d76a2ca = 0) and CPPC/HWP autonomous boost (never breaks PBO/Turbo).
    - Disables PCIe ASPM, USB Selective Suspend, USB 3 LPM, USB Hub Timeout, NVMe Idle Timeout,
      and AHCI HIPM/DIPM on AC.
    - Automatic safety:
      * AMD Dual-CCD X3D (7900X3D/7950X3D/9900X3D/9950X3D): duplicates Balanced as "slickOS"
        so AMD 3D V-Cache core parking stays 100% intact, and applies AC I/O & latency tuning.
      * Laptops: duplicates Balanced as "slickOS", preserves DC battery saving, applies AC I/O tuning.
      * Standard Desktops & Intel Hybrid: duplicates High Performance as "slickOS" with full AC tuning
        (Idle ON, Boost Aggressive, EPP=0, P-core preference, no sleep/hibernation).
#>
$ErrorActionPreference = "SilentlyContinue"

$BackupDir = "C:\ProgramData\slickOS\backups"
if (-not (Test-Path $BackupDir)) { New-Item -ItemType Directory -Path $BackupDir -Force | Out-Null }

$CpuName = (Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name)
$IsDualCcdX3D  = $CpuName -match "(7900X3D|7950X3D|9900X3D|9950X3D)"
$IsIntelHybrid = $CpuName -match "Intel.*(12[0-9]{3}|13[0-9]{3}|14[0-9]{3}|Core\(TM\) Ultra)"

$IsLaptop = $false
$devFile = Join-Path $BackupDir "device-info.json"
if (Test-Path $devFile) {
    try { $IsLaptop = (Get-Content $devFile -Raw | ConvertFrom-Json).IsLaptop } catch {}
} else {
    $IsLaptop = $null -ne (Get-CimInstance Win32_Battery -ErrorAction SilentlyContinue)
}

$BalancedGuid = "381b4222-f694-41f0-9685-ff5bb260df2e"
$HighPerfGuid = "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c"

function Set-SlickIOAndLatencyAC {
    param([string]$SchemeGuid)
    # Storage / NVMe / AHCI
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 6738e2c4-e8a5-4a42-b16a-e040e769756e 0
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 0b2d69d7-a2a1-449c-9680-f91c70521c60 0
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 d639518a-e56d-4345-8af2-b9f32fb26109 0
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 d3d55efd-c1ff-424e-9dc3-441be7833010 0
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 fc7372b6-ab2d-43ee-8797-15e9841f2cca 0
    # PCIe & USB
    powercfg /setacvalueindex $SchemeGuid 501a4d13-42af-4429-9fd1-a8218c268e20 ee12f906-d277-404b-b6da-e5fa1a576df5 0
    powercfg /setacvalueindex $SchemeGuid 2a737441-1930-4402-8d77-b2bebba308a3 48e6b7a6-50f5-4782-a5d4-53bb8f07e226 0
    powercfg /setacvalueindex $SchemeGuid 2a737441-1930-4402-8d77-b2bebba308a3 d4e98f31-5ffe-4ce1-be31-1b38b384c009 0
    powercfg /setacvalueindex $SchemeGuid 2a737441-1930-4402-8d77-b2bebba308a3 0853a681-27c8-4100-a2fd-82013e970683 0
    # Wake Timers OFF
    powercfg /setacvalueindex $SchemeGuid 238c9fa8-0aad-41ed-83f4-97be242c8f20 bd3b718a-0680-4d9d-8ab2-e1d2b4ac806d 0
    # Latency Hint / EPP = 0 on AC
    powercfg /setacvalueindex $SchemeGuid 2e601130-5351-4d9d-8e04-252966bad054 d502f7ee-1dc7-4efd-a55d-f04b6f5c0545 0
    powercfg /setacvalueindex $SchemeGuid 54533251-82be-4824-96c1-47b60b740d00 36687f9e-e3a5-4dbf-b1dc-15eb381c6863 0
}

function Set-SlickDesktopCpuTuningAC {
    param([string]$SchemeGuid)
    $SUB_PROC = "54533251-82be-4824-96c1-47b60b740d00"
    # Keep CPU Idle ENABLED (0) for safe temps & max single-core boost; Demote/Promote = 100%
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 5d76a2ca-e8c0-402f-a133-2158492d58ad 0
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 4b92d758-5a24-4851-a470-815d78aee119 100
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 7b224883-b3cc-4d79-819f-8374152cbe7c 100
    # Boost Mode Aggressive (2), Time Check Interval 5000ms
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC be337238-0d82-4146-a960-4f3749d470c7 2
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 4d2b0152-7d5c-498b-88e2-34345392a2c5 5000
    # Min/Max Processor State 100%, Core Parking Min Cores 100% (non-X3D desktops)
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 893dee8e-2bef-41e0-89c6-b55d0929964c 100
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC bc5038f7-23e0-4960-96da-33abaf5935ec 100
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 0cc5b647-c1df-4637-891a-dec35c318583 100
    # Heterogeneous scheduling: prefer performant cores
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 93b8b6dc-0698-4d1c-9ee4-0644e900c85d 5
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC bae08b81-2d5e-4688-ad6a-13243356654b 2
    # Interrupt Steering -> Unparked
    powercfg /setacvalueindex $SchemeGuid 48672f38-7a9a-4bb2-8bf8-3d85be19de4e 2bfc24f9-5ea2-4801-8213-3dbae01aa39d 3
    if ($IsIntelHybrid) {
        powercfg /setacvalueindex $SchemeGuid $SUB_PROC 0cc5b647-c1df-4637-891a-dec35c318584 100
    }
}

# Remove any previous duplicate plan named "slickOS" to avoid clutter
$existing = powercfg /list | Select-String -Pattern "([0-9a-fA-F-]{36})\s+\(slickOS\)"
foreach ($m in $existing) {
    $oldGuid = $m.Matches[0].Groups[1].Value
    if ($oldGuid) {
        powercfg /setactive $BalancedGuid 2>$null | Out-Null
        powercfg /delete $oldGuid 2>$null | Out-Null
    }
}

$BaseGuid = if ($IsDualCcdX3D -or $IsLaptop) { $BalancedGuid } else { $HighPerfGuid }
$DupOut = powercfg /duplicatescheme $BaseGuid
$ActiveGuid = $BaseGuid
$AppliedMode = "Fallback"

if ($DupOut -match "([0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})") {
    $NewGuid = $Matches[1]
    powercfg /changename $NewGuid "slickOS" "Low-latency competitive gaming power plan (hardware-aware)."
    Set-SlickIOAndLatencyAC -SchemeGuid $NewGuid
    if (-not $IsDualCcdX3D -and -not $IsLaptop) {
        Set-SlickDesktopCpuTuningAC -SchemeGuid $NewGuid
        $AppliedMode = "slickOS_Desktop_Full"
    } else {
        $AppliedMode = if ($IsDualCcdX3D) { "slickOS_DualCCD_X3D_Balanced_IOTuned" } else { "slickOS_Laptop_Balanced_IOTuned" }
    }
    powercfg /setactive $NewGuid
    $ActiveGuid = $NewGuid
}

# Sleep & Hibernation timeouts
powercfg /change standby-timeout-ac 0
powercfg /change hibernate-timeout-ac 0
if (-not $IsLaptop) {
    powercfg /change standby-timeout-dc 0
    powercfg /change hibernate-timeout-dc 0
    powercfg /h off
}

[ordered]@{
    CpuName       = $CpuName
    IsLaptop      = $IsLaptop
    IsDualCcdX3D  = $IsDualCcdX3D
    IsIntelHybrid = $IsIntelHybrid
    Mode          = $AppliedMode
    ActiveGuid    = $ActiveGuid
} | ConvertTo-Json | Out-File -FilePath (Join-Path $BackupDir "slickos-power-state.json") -Encoding utf8
