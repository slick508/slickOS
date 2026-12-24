<#
.SYNOPSIS
    Applies tiered service and scheduled task optimizations for slickOS presets:
    - daily:       Safe telemetry/legacy cleanup (~18 services + core telemetry tasks)
    - competitive: Full competitive debloat (~35 services + extended tasks), FACEIT/Vanguard safe
    - extreme:     Maximum debloat (~48 services + all non-essential tasks, disables WSearch/SysMain)
    Automatically preserves laptop-critical services (Sensors, Wi-Fi/Hotspot, Battery/DPS, Biometrics).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("daily", "competitive", "extreme")]
    [string]$Preset
)

$ErrorActionPreference = "SilentlyContinue"

# Detect Laptop
$isLaptop = $false
$devFile = "C:\ProgramData\slickOS\backups\device-info.json"
if (Test-Path $devFile) {
    try { $isLaptop = (Get-Content $devFile -Raw | ConvertFrom-Json).IsLaptop } catch {}
} else {
    $isLaptop = $null -ne (Get-CimInstance Win32_Battery -ErrorAction SilentlyContinue)
}

# Services safe to keep on laptops
$laptopKeep = @(
    "lfsvc", "Ndu", "SEMgrSvc", "DPS", "WdiServiceHost", "WdiSystemHost",
    "DusmSvc", "icssvc", "WbioSrvc", "SensorService", "SensrSvc", "SensorDataService"
)

# Tier 1: Daily Use (~18 strictly safe services)
$svcDaily = @(
    "DiagTrack", "dmwappushservice", "diagnosticshub.standardcollector.service",
    "MapsBroker", "RetailDemo", "RemoteRegistry", "Fax", "WMPNetworkSvc",
    "WerSvc", "wercplsupport", "wisvc", "diagsvc", "PhoneSvc",
    "AJRouter", "SharedRealitySvc", "perceptionsimulation", "lltdsvc", "CscService"
)

# Tier 2: Competitive (+17 safe competitive services; FACEIT/Vanguard/Audio/Network/X3D intact)
$svcCompetitive = $svcDaily + @(
    "lfsvc", "WpcMonSvc", "TroubleshootingSvc", "PNRPsvc", "p2psvc", "p2pimsvc",
    "DPS", "Ndu", "WdiServiceHost", "WdiSystemHost", "SEMgrSvc", "Wecsvc",
    "DusmSvc", "TrkWks", "icssvc", "fhsvc", "WalletService",
    "PimIndexMaintenanceSvc", "MessagingService", "MSiSCSI", "Netlogon", "NfsClnt"
)

# Tier 3: Extreme (+13 aggressive services; dedicated gaming PC)
$svcExtreme = $svcCompetitive + @(
    "SysMain", "WSearch", "SSDPSRV", "upnphost", "TapiSrv",
    "SCardSvr", "ScDeviceEnum", "SCPolicySvc", "WbioSrvc",
    "SensorService", "SensrSvc", "SensorDataService", "StiSvc"
)

$targetServices = switch ($Preset) {
    "daily"       { $svcDaily }
    "competitive" { $svcCompetitive }
    "extreme"     { $svcExtreme }
}

foreach ($svcName in $targetServices) {
    if ($isLaptop -and ($laptopKeep -contains $svcName)) { continue }
    $regPath = "HKLM:\SYSTEM\CurrentControlSet\Services\$svcName"
    if (Test-Path $regPath) {
        Set-ItemProperty -Path $regPath -Name "Start" -Value 4 -Type DWord -Force
    }
    # Also handle per-user templated services (e.g. PimIndexMaintenanceSvc_xxxxx)
    Get-ChildItem "HKLM:\SYSTEM\CurrentControlSet\Services" -ErrorAction SilentlyContinue |
        Where-Object { $_.PSChildName -like "${svcName}_*" } |
        ForEach-Object {
            Set-ItemProperty -Path $_.PSPath -Name "Start" -Value 4 -Type DWord -Force
        }
}

# For Daily & Competitive, set SysMain to Manual (3) instead of Disabled (4)
if ($Preset -ne "extreme") {
    $sysMainPath = "HKLM:\SYSTEM\CurrentControlSet\Services\SysMain"
    if (Test-Path $sysMainPath) {
        Set-ItemProperty -Path $sysMainPath -Name "Start" -Value 3 -Type DWord -Force
    }
}

# Scheduled Tasks — Core Telemetry (all presets)
$tasksDaily = @(
    "\Microsoft\Windows\Application Experience\Microsoft Compatibility Appraiser",
    "\Microsoft\Windows\Application Experience\ProgramDataUpdater",
    "\Microsoft\Windows\Application Experience\StartupAppTask",
    "\Microsoft\Windows\Application Experience\AitAgent",
    "\Microsoft\Windows\Autochk\Proxy",
    "\Microsoft\Windows\Customer Experience Improvement Program\Consolidator",
    "\Microsoft\Windows\Customer Experience Improvement Program\UsbCeip",
    "\Microsoft\Windows\Customer Experience Improvement Program\KernelCeipTask",
    "\Microsoft\Windows\DiskDiagnostic\Microsoft-Windows-DiskDiagnosticDataCollector",
    "\Microsoft\Windows\Feedback\Siuf\DmClient",
    "\Microsoft\Windows\Feedback\Siuf\DmClientOnScenarioDownload",
    "\Microsoft\Windows\Maps\MapsToastTask",
    "\Microsoft\Windows\Maps\MapsUpdateTask",
    "\Microsoft\Windows\Power Efficiency Diagnostics\AnalyzeSystem",
    "\Microsoft\Windows\Windows Error Reporting\QueueReporting"
)

$tasksCompetitive = $tasksDaily + @(
    "\Microsoft\Windows\Application Experience\MareBackup",
    "\Microsoft\Windows\Application Experience\PcaWallpaperAppDetect",
    "\Microsoft\Windows\Device Information\Devicecensus",
    "\Microsoft\Windows\DUSM\dusmtask",
    "\Microsoft\Windows\NetTrace\GatherNetworkInfo",
    "\Microsoft\Windows\PI\Sqm-Tasks",
    "\Microsoft\Windows\MemoryDiagnostic\ProcessMemoryDiagnosticEvents",
    "\Microsoft\Windows\MemoryDiagnostic\RunFullMemoryDiagnostic",
    "\Microsoft\Windows\Retail Demo\CleanupOfflineContent",
    "\Microsoft\Windows\Shell\FamilySafetyMonitor",
    "\Microsoft\Windows\Shell\FamilySafetyRefreshTask"
)

$tasksExtreme = $tasksCompetitive + @(
    "\Microsoft\Windows\Application Experience\PcaPatchDbTask",
    "\Microsoft\Windows\CloudExperienceHost\CreateObjectTask",
    "\Microsoft\Windows\Maintenance\WinSAT",
    "\Microsoft\Windows\DiskFootprint\Diagnostics",
    "\Microsoft\Windows\Diagnosis\Scheduled",
    "\Microsoft\Windows\Offline Files\Background Synchronization",
    "\Microsoft\Windows\PushToInstall\LoginCheck",
    "\Microsoft\Windows\PushToInstall\Registration",
    "\Microsoft\Windows\SettingSync\BackgroundUploadTask",
    "\Microsoft\Windows\SettingSync\BackupTask",
    "\Microsoft\Windows\SettingSync\NetworkStateChangeTask",
    "\Microsoft\Windows\Speech\SpeechModelDownloadTask",
    "\Microsoft\Windows\UNP\RunUpdateNotificationMgr",
    "\Microsoft\Windows\Windows Media Sharing\UpdateLibrary",
    "\Microsoft\Windows\Workplace Join\Automatic-Device-Join",
    "\Microsoft\Windows\Flighting\OneSettings\RefreshCache"
)

$targetTasks = switch ($Preset) {
    "daily"       { $tasksDaily }
    "competitive" { $tasksCompetitive }
    "extreme"     { $tasksExtreme }
}

foreach ($t in $targetTasks) {
    if ($isLaptop -and $t -eq "\Microsoft\Windows\DUSM\dusmtask") { continue }
    schtasks /Change /TN $t /DISABLE 2>$null | Out-Null
}

# Always disable Windows Update scheduled tasks (Windows Update paused until 2038)
$wuPaths = @("*UpdateOrchestrator*", "*WindowsUpdate*", "*WaaSMedic*", "*UpdateAssistant*", "*RUXIM*")
Get-ScheduledTask -ErrorAction SilentlyContinue | Where-Object {
    $tp = $_.TaskPath
    ($wuPaths | Where-Object { $tp -like $_ }).Count -gt 0
} | Disable-ScheduledTask -ErrorAction SilentlyContinue | Out-Null
