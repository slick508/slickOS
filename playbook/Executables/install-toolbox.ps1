<#
.SYNOPSIS
    Installs slick toolbox.exe to C:\ProgramData\slickOS\toolbox\, creates elevated
    shortcuts on Public Desktop and Start Menu, and writes C:\ProgramData\slickOS\first-logon.ps1
    (while elevated) so post-reboot logon applies wallpaper, mouse, visuals, 7-Zip HKCU menu,
    and guarantees the slick toolbox shortcut is present on the Desktop.
#>
$ErrorActionPreference = "SilentlyContinue"

$slickDir = "C:\ProgramData\slickOS"
$destDir  = Join-Path $slickDir "toolbox"
if (-not (Test-Path $destDir)) { New-Item -ItemType Directory -Path $destDir -Force | Out-Null }

# Stage helper assets in case backup-defaults was skipped
foreach ($asset in @("SlickNative.cs", "wallpaper.png")) {
    $srcAsset = Join-Path $PSScriptRoot $asset
    if (Test-Path $srcAsset) {
        Copy-Item -Path $srcAsset -Destination (Join-Path $slickDir $asset) -Force
    }
}

$srcExe  = Join-Path $PSScriptRoot "slick toolbox.exe"
$destExe = Join-Path $destDir "slick toolbox.exe"
if (Test-Path $srcExe) {
    Copy-Item -Path $srcExe -Destination $destExe -Force
}

function New-ElevatedShortcut([string]$lnkPath, [string]$targetExe, [string]$workDir, [string]$desc) {
    if (-not (Test-Path $targetExe)) { return }
    $shell = New-Object -ComObject WScript.Shell
    $sc = $shell.CreateShortcut($lnkPath)
    $sc.TargetPath = $targetExe
    $sc.WorkingDirectory = $workDir
    $sc.IconLocation = "$targetExe,0"
    $sc.Description = $desc
    $sc.Save()

    # Set SLDF_RUNAS_USER flag (byte 0x15 |= 0x20) so shortcut always launches elevated
    if (Test-Path $lnkPath) {
        $bytes = [System.IO.File]::ReadAllBytes($lnkPath)
        if ($bytes.Length -gt 0x15) {
            $bytes[0x15] = $bytes[0x15] -bor 0x20
            [System.IO.File]::WriteAllBytes($lnkPath, $bytes)
        }
    }
}

if (Test-Path $destExe) {
    New-ElevatedShortcut -lnkPath (Join-Path $env:PUBLIC "Desktop\slick toolbox.lnk") -targetExe $destExe -workDir $destDir -desc "slick toolbox"
    New-ElevatedShortcut -lnkPath (Join-Path $env:ProgramData "Microsoft\Windows\Start Menu\Programs\slick toolbox.lnk") -targetExe $destExe -workDir $destDir -desc "slick toolbox"
}

# Write first-logon.ps1 while elevated so currentUser never writes into ProgramData
$firstLogonScript = Join-Path $slickDir "first-logon.ps1"
$firstLogonContent = @'
$ErrorActionPreference = "SilentlyContinue"
$slickDir = "C:\ProgramData\slickOS"
$cs = Join-Path $slickDir "SlickNative.cs"
$wp = Join-Path $slickDir "wallpaper.png"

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

# Re-assert clean centered taskbar keys
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "TaskbarAl" -Value 1 -Type DWord -Force
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "TaskbarDa" -Value 0 -Type DWord -Force
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "TaskbarMn" -Value 0 -Type DWord -Force
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced" -Name "ShowTaskViewButton" -Value 0 -Type DWord -Force
Set-ItemProperty -Path "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Search" -Name "SearchboxTaskbarMode" -Value 0 -Type DWord -Force

# Apply clean per-user 7-Zip context menu options
if (Test-Path "C:\Program Files\7-Zip\7zFM.exe") {
    $szOpt = "HKCU:\SOFTWARE\7-Zip\Options"
    $szFm  = "HKCU:\SOFTWARE\7-Zip\FM"
    if (-not (Test-Path $szOpt)) { New-Item -Path $szOpt -Force | Out-Null }
    if (-not (Test-Path $szFm))  { New-Item -Path $szFm -Force | Out-Null }
    Set-ItemProperty -Path $szOpt -Name "CascadedMenu" -Value 1 -Type DWord -Force
    Set-ItemProperty -Path $szOpt -Name "MenuIcons" -Value 1 -Type DWord -Force
    Set-ItemProperty -Path $szOpt -Name "ContextMenu" -Value 33287 -Type DWord -Force
    Set-ItemProperty -Path $szFm  -Name "ShowDots" -Value 1 -Type DWord -Force
    Set-ItemProperty -Path $szFm  -Name "ShowRealFileIcons" -Value 1 -Type DWord -Force
}

# Guarantee slick toolbox shortcut is present on Desktop after reboot
$pubLnk  = Join-Path $env:PUBLIC "Desktop\slick toolbox.lnk"
$userLnk = Join-Path $env:USERPROFILE "Desktop\slick toolbox.lnk"
$exePath = Join-Path $slickDir "toolbox\slick toolbox.exe"
if ((Test-Path $exePath) -and (-not (Test-Path $pubLnk)) -and (-not (Test-Path $userLnk))) {
    $shell = New-Object -ComObject WScript.Shell
    $sc = $shell.CreateShortcut($userLnk)
    $sc.TargetPath = $exePath
    $sc.WorkingDirectory = Split-Path -Parent $exePath
    $sc.IconLocation = "$exePath,0"
    $sc.Description = "slick toolbox"
    $sc.Save()
    if (Test-Path $userLnk) {
        $bytes = [System.IO.File]::ReadAllBytes($userLnk)
        if ($bytes.Length -gt 0x15) {
            $bytes[0x15] = $bytes[0x15] -bor 0x20
            [System.IO.File]::WriteAllBytes($userLnk, $bytes)
        }
    }
}
'@
$firstLogonContent | Out-File -FilePath $firstLogonScript -Encoding utf8 -Force
