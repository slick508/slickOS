<#
.SYNOPSIS
    Aplica o plano de energia "slickOS Competitive" (sintetizado a partir dos GUIDs vencedores de
    Khorvie, Atlas, XOS, Sapphire e FrameSyncBoost nos benchmarks de 1% lows e latencia):
    - Mantem Idle habilitado (5d76a2ca = 0) com Demote/Promote = 100% para preservar boost maximo
      e temperaturas seguras sem entrar em C-states profundos durante partidas.
    - Desativa PCIe ASPM, USB Selective Suspend, USB 3 LPM, USB Hub Timeout, NVMe Idle Timeout
      (Primary/Secondary) e AHCI HIPM/DIPM em AC (elimina micro-stutters de I/O e perifericos).
    - Configura Boost Mode Aggressive (2), Time Check Interval 5000ms, EPP = 0, e scheduling
      heterogeneo preferindo P-cores / nucleos de maior desempenho.
    - Protecao automatica:
      * AMD Dual-CCD X3D (7900X3D/7950X3D/9900X3D/9950X3D): mantem Balanced (core parking do
        V-Cache intacto) e aplica apenas os ajustes seguros de I/O (PCIe/USB/NVMe/EPP) em AC.
      * Notebooks (bateria): mantem Balanced em DC (bateria) e aplica otimizacoes apenas em AC.
#>
$ErrorActionPreference = "SilentlyContinue"

$BackupDir = "C:\ProgramData\slickOS\backups"
if (-not (Test-Path $BackupDir)) {
    New-Item -ItemType Directory -Path $BackupDir -Force | Out-Null
}

$CpuName = (Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name)
$HasBattery = $null -ne (Get-CimInstance Win32_Battery -ErrorAction SilentlyContinue)
$IsDualCcdX3D = $CpuName -match "(7900X3D|7950X3D|9900X3D|9950X3D)"
$IsIntelHybrid = $CpuName -match "Intel.*(12[0-9]{3}|13[0-9]{3}|14[0-9]{3}|Core\(TM\) Ultra)"

$BalancedGuid = "381b4222-f694-41f0-9685-ff5bb260df2e"
$HighPerfGuid = "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c"

function Set-CompetitiveIOAndLatencyAC {
    param([string]$SchemeGuid)

    # --- Storage / NVMe / AHCI (Khorvie, Atlas, XOS, Sapphire) ---
    # Hard Disk Turn Off -> Never (0)
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 6738e2c4-e8a5-4a42-b16a-e040e769756e 0
    # AHCI Link Power Management (HIPM/DIPM) -> Active (0)
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 0b2d69d7-a2a1-449c-9680-f91c70521c60 0
    # Primary & Secondary NVMe Idle Timeout -> 0 ms
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 d639518a-e56d-4345-8af2-b9f32fb26109 0
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 d3d55efd-c1ff-424e-9dc3-441be7833010 0
    # NVMe Power State Transition Latency Tolerance -> 0 ms
    powercfg /setacvalueindex $SchemeGuid 0012ee47-9041-4b5d-9b77-535fba8b1442 fc7372b6-ab2d-43ee-8797-15e9841f2cca 0

    # --- USB & PCIe (Khorvie, Atlas, XOS, Sapphire, FrameSyncBoost) ---
    # PCI Express Link State Power Management -> Off (0)
    powercfg /setacvalueindex $SchemeGuid 501a4d13-42af-4429-9fd1-a8218c268e20 ee12f906-d277-404b-b6da-e5fa1a576df5 0
    # USB Selective Suspend -> Disabled (0)
    powercfg /setacvalueindex $SchemeGuid 2a737441-1930-4402-8d77-b2bebba308a3 48e6b7a6-50f5-4782-a5d4-53bb8f07e226 0
    # USB 3 Link Power Management -> Off (0)
    powercfg /setacvalueindex $SchemeGuid 2a737441-1930-4402-8d77-b2bebba308a3 d4e98f31-5ffe-4ce1-be31-1b38b384c009 0
    # USB Hub Selective Suspend Timeout -> 0
    powercfg /setacvalueindex $SchemeGuid 2a737441-1930-4402-8d77-b2bebba308a3 0853a681-27c8-4100-a2fd-82013e970683 0

    # --- Sleep / Wake Timers ---
    # Allow Wake Timers -> Disabled (0)
    powercfg /setacvalueindex $SchemeGuid 238c9fa8-0aad-41ed-83f4-97be242c8f20 bd3b718a-0680-4d9d-8ab2-e1d2b4ac806d 0

    # --- Energy Performance Preference / Latency Hint (todos os planos vencedores = 0) ---
    powercfg /setacvalueindex $SchemeGuid 2e601130-5351-4d9d-8e04-252966bad054 d502f7ee-1dc7-4efd-a55d-f04b6f5c0545 0
}

function Set-CompetitiveCpuTuningAC {
    param([string]$SchemeGuid)

    $SUB_PROC = "54533251-82be-4824-96c1-47b60b740d00"

    # Keep CPU Idle ENABLED (0) for safe temps & max single-core boost, but keep Demote/Promote at 100%
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 5d76a2ca-e8c0-402f-a133-2158492d58ad 0
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 4b92d758-5a24-4851-a470-815d78aee119 100
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 7b224883-b3cc-4d79-819f-8374152cbe7c 100

    # Processor Performance Boost Mode -> Aggressive (2) (Khorvie & Sapphire)
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC be337238-0d82-4146-a960-4f3749d470c7 2

    # Processor Performance Time Check Interval -> 5000ms (Khorvie, Sapphire, Hybred, VTRL)
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 4d2b0152-7d5c-498b-88e2-34345392a2c5 5000

    # Min / Max Processor State -> 100%
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 893dee8e-2bef-41e0-89c6-b55d0929964c 100
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC bc5038f7-23e0-4960-96da-33abaf5935ec 100

    # Core Parking Min Cores -> 100% (unparked on standard/Intel Hybrid CPUs)
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 0cc5b647-c1df-4637-891a-dec35c318583 100

    # Heterogeneous Thread Scheduling (Khorvie & XOS): prefer performant cores for foreground/short threads
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC 93b8b6dc-0698-4d1c-9ee4-0644e900c85d 5
    powercfg /setacvalueindex $SchemeGuid $SUB_PROC bae08b81-2d5e-4688-ad6a-13243356654b 2

    # Interrupt Steering Mode -> Unparked / Lock Routing (3 = Atlas/XOS/Hybred safe unparked)
    powercfg /setacvalueindex $SchemeGuid 48672f38-7a9a-4bb2-8bf8-3d85be19de4e 2bfc24f9-5ea2-4801-8213-3dbae01aa39d 3

    if ($IsIntelHybrid) {
        # Garante P-Cores sem parking em AC (Efficiency Class 1 Min Cores = 100%)
        powercfg /setacvalueindex $SchemeGuid $SUB_PROC 0cc5b647-c1df-4637-891a-dec35c318584 100
    }
}

$AppliedMode = ""
$ActiveGuid = $BalancedGuid

if ($IsDualCcdX3D -or $HasBattery) {
    powercfg /setactive $BalancedGuid
    Set-CompetitiveIOAndLatencyAC -SchemeGuid $BalancedGuid
    powercfg /setactive $BalancedGuid
    $ActiveGuid = $BalancedGuid
    $AppliedMode = if ($IsDualCcdX3D) { "AMD_DualCCD_X3D_Balanced_IOTuned" } else { "Laptop_Balanced_AC_IOTuned" }
} else {
    $DupOut = powercfg /duplicatescheme $HighPerfGuid
    if ($DupOut -match "([0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})") {
        $NewGuid = $Matches[1]
        powercfg /changename $NewGuid "slickOS Competitive" "Low-latency competitive power plan (Khorvie/Atlas/XOS/Sapphire synthesized AC profile)."
        Set-CompetitiveIOAndLatencyAC -SchemeGuid $NewGuid
        Set-CompetitiveCpuTuningAC -SchemeGuid $NewGuid
        powercfg /setactive $NewGuid
        $ActiveGuid = $NewGuid
        $AppliedMode = "slickOS_Competitive_Full"
    }
}

[ordered]@{
    CpuName = $CpuName
    HasBattery = $HasBattery
    IsDualCcdX3D = $IsDualCcdX3D
    IsIntelHybrid = $IsIntelHybrid
    Mode = $AppliedMode
    ActiveGuid = $ActiveGuid
} | ConvertTo-Json | Out-File -FilePath (Join-Path $BackupDir "slickos-power-state.json") -Encoding utf8
