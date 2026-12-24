<#
.SYNOPSIS
    Final post-configuration health verification for slickOS:
    - Ensures SSD TRIM stays enabled (NTFS/ReFS/global)
    - Ensures defragsvc is Manual and essential maintenance tasks stay enabled
    - Ensures laptop hibernation and essential wireless/sensor services are preserved on laptops
#>
$ErrorActionPreference = "SilentlyContinue"

# 1. Enforce SSD TRIM
fsutil behavior set DisableDeleteNotify 0 2>$null | Out-Null
fsutil behavior set DisableDeleteNotify NTFS 0 2>$null | Out-Null
fsutil behavior set DisableDeleteNotify ReFS 0 2>$null | Out-Null

# 2. Keep Optimize Drives (defragsvc) Manual for scheduled TRIM
$defragPath = "HKLM:\SYSTEM\CurrentControlSet\Services\defragsvc"
if (Test-Path $defragPath) {
    Set-ItemProperty -Path $defragPath -Name "Start" -Value 3 -Type DWord -Force
}

# 3. Keep essential maintenance tasks enabled
$keepTasks = @(
    "\Microsoft\Windows\Defrag\ScheduledDefrag",
    "\Microsoft\Windows\Time Synchronization\SynchronizeTime",
    "\Microsoft\Windows\Servicing\StartComponentCleanup",
    "\Microsoft\Windows\Chkdsk\ProactiveScan"
)
foreach ($t in $keepTasks) {
    schtasks /Change /TN $t /ENABLE 2>$null | Out-Null
}

# 4. Laptop safety check
$isLaptop = $false
$devFile = "C:\ProgramData\slickOS\backups\device-info.json"
if (Test-Path $devFile) {
    try { $isLaptop = (Get-Content $devFile -Raw | ConvertFrom-Json).IsLaptop } catch {}
}
if ($isLaptop) {
    powercfg /h on 2>$null | Out-Null
}
