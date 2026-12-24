<#
.SYNOPSIS
    Disables Windows Defender services, policies, SmartScreen, Smart App Control,
    and Defender scheduled tasks (only executed when user selects defender-disable).
#>
$ErrorActionPreference = "SilentlyContinue"

function Set-Reg($path, $name, $type, $val) {
    if (-not (Test-Path $path)) { New-Item -Path $path -Force | Out-Null }
    New-ItemProperty -Path $path -Name $name -PropertyType $type -Value $val -Force | Out-Null
}

Set-Reg "HKLM:\SOFTWARE\Microsoft\Windows Defender\Features" "TamperProtection" "DWord" 0
Set-Reg "HKLM:\SOFTWARE\Microsoft\Windows Defender\Features" "TamperProtectionSource" "DWord" 2

Set-Reg "HKLM:\SOFTWARE\Policies\Microsoft\Windows Defender" "DisableAntiSpyware" "DWord" 1
Set-Reg "HKLM:\SOFTWARE\Policies\Microsoft\Windows Defender" "DisableAntiVirus" "DWord" 1
Set-Reg "HKLM:\SOFTWARE\Policies\Microsoft\Windows Defender\Real-Time Protection" "DisableRealtimeMonitoring" "DWord" 1
Set-Reg "HKLM:\SOFTWARE\Policies\Microsoft\Windows Defender\Real-Time Protection" "DisableBehaviorMonitoring" "DWord" 1
Set-Reg "HKLM:\SOFTWARE\Policies\Microsoft\Windows Defender\Real-Time Protection" "DisableOnAccessProtection" "DWord" 1
Set-Reg "HKLM:\SOFTWARE\Policies\Microsoft\Windows Defender\Real-Time Protection" "DisableScanOnRealtimeEnable" "DWord" 1

Set-Reg "HKLM:\SOFTWARE\Policies\Microsoft\Windows\System" "EnableSmartScreen" "DWord" 0
Set-Reg "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer" "SmartScreenEnabled" "String" "Off"
Set-Reg "HKLM:\SOFTWARE\Microsoft\Windows Defender\UX Configuration" "Notification_Suppress" "DWord" 1
Set-Reg "HKLM:\SYSTEM\CurrentControlSet\Control\CI\Policy" "VerifiedAndReputablePolicyState" "DWord" 0

$services = @(
    "WinDefend", "WdNisSvc", "WdNisDrv", "WdFilter", "WdBoot", "Sense",
    "MDCoreSvc", "SecurityHealthService", "wscsvc", "MsSecCore", "MsSecWfp", "MsSecFlt"
)
foreach ($s in $services) {
    $sp = "HKLM:\SYSTEM\CurrentControlSet\Services\$s"
    if (Test-Path $sp) {
        Set-ItemProperty -Path $sp -Name "Start" -Value 4 -Type DWord -Force
    }
}

Get-ScheduledTask -ErrorAction SilentlyContinue |
    Where-Object { $_.TaskPath -like "*Windows Defender*" } |
    Disable-ScheduledTask -ErrorAction SilentlyContinue | Out-Null
