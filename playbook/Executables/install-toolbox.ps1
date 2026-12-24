<#
.SYNOPSIS
    Installs slick toolbox.exe to C:\ProgramData\slickOS\toolbox\ and creates
    elevated (Run as Administrator) shortcuts on Public Desktop and Start Menu.
#>
$ErrorActionPreference = "SilentlyContinue"

$srcExe = Join-Path $PSScriptRoot "slick toolbox.exe"
if (-not (Test-Path $srcExe)) { exit 0 }

$destDir = "C:\ProgramData\slickOS\toolbox"
if (-not (Test-Path $destDir)) { New-Item -ItemType Directory -Path $destDir -Force | Out-Null }

$destExe = Join-Path $destDir "slick toolbox.exe"
Copy-Item -Path $srcExe -Destination $destExe -Force

function New-ElevatedShortcut([string]$lnkPath, [string]$targetExe, [string]$workDir, [string]$desc) {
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

$desktopLnk = Join-Path $env:PUBLIC "Desktop\slick toolbox.lnk"
New-ElevatedShortcut -lnkPath $desktopLnk -targetExe $destExe -workDir $destDir -desc "slick toolbox"

$startMenuLnk = Join-Path $env:ProgramData "Microsoft\Windows\Start Menu\Programs\slick toolbox.lnk"
New-ElevatedShortcut -lnkPath $startMenuLnk -targetExe $destExe -workDir $destDir -desc "slick toolbox"
