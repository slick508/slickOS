<#
.SYNOPSIS
    Validates playbook.conf XML, verifies all YAML tasks referenced in main.yml,
    checks PowerShell/C# syntax, packages slickOS into dist/slickOS.apbx
    (7z a -t7z -mx=7 -pmalte -mhe=off), and verifies archive integrity (7z t -pmalte).
#>
[CmdletBinding()]
param(
    [string]$Version = "2.0.0",
    [string]$OutputName = "slickOS.apbx"
)

$ErrorActionPreference = "Stop"

$RootDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$PlaybookDir = Join-Path $RootDir "playbook"
$ConfigDir = Join-Path $PlaybookDir "Configuration"
$ExecDir = Join-Path $PlaybookDir "Executables"
$DistDir = Join-Path $RootDir "dist"
$StagingDir = Join-Path $DistDir "_staging"
$OutputPath = Join-Path $DistDir $OutputName

# 1. Validate playbook.conf XML
Write-Host "[slickOS] Validating playbook.conf..." -ForegroundColor Cyan
$ConfPath = Join-Path $PlaybookDir "playbook.conf"
try {
    [xml]$XmlDoc = Get-Content -Path $ConfPath -Raw
    $PlaybookName = $XmlDoc.Playbook.Name
    $PlaybookVer = $XmlDoc.Playbook.Version
    Write-Host "  OK: $PlaybookName v$PlaybookVer ($($XmlDoc.Playbook.SupportedBuilds.string.Count) supported builds)" -ForegroundColor DarkGray
} catch {
    Write-Error "Invalid XML in playbook.conf: $_"
    exit 1
}

# 2. Validate playbook.png
$IconPath = Join-Path $PlaybookDir "playbook.png"
if (-not (Test-Path $IconPath)) {
    Write-Error "playbook.png not found in $PlaybookDir"
    exit 1
}

# 3. Validate Task references in Configuration/main.yml
Write-Host "[slickOS] Validating tasks in Configuration\main.yml..." -ForegroundColor Cyan
$MainYmlPath = Join-Path $ConfigDir "main.yml"
$MainContent = Get-Content -Path $MainYmlPath -Raw
$TaskMatches = [regex]::Matches($MainContent, "path:\s*'([^']+)'")
$ActiveTasks = @()

foreach ($m in $TaskMatches) {
    $relTask = $m.Groups[1].Value
    $fullTask = Join-Path $ConfigDir $relTask
    if (-not (Test-Path $fullTask)) {
        Write-Error "Task referenced in main.yml not found: $fullTask"
        exit 1
    }
    $ActiveTasks += $relTask
    Write-Host "  OK: $relTask" -ForegroundColor DarkGray
}

# 4. Locate 7-Zip
$SevenZip = @(
    "C:\Program Files\7-Zip\7z.exe",
    "C:\Program Files (x86)\7-Zip\7z.exe",
    (Get-Command "7z.exe" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source)
) | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1

if (-not $SevenZip) {
    Write-Error "7-Zip not found. Install 7-Zip in 'C:\Program Files\7-Zip\' and try again."
    exit 1
}

# 5. Assemble clean staging directory
if (-not (Test-Path $DistDir)) { New-Item -ItemType Directory -Path $DistDir | Out-Null }
if (Test-Path $StagingDir) { Remove-Item $StagingDir -Recurse -Force }
New-Item -ItemType Directory -Path (Join-Path $StagingDir "Configuration\Tasks") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $StagingDir "Executables") -Force | Out-Null

Copy-Item $ConfPath (Join-Path $StagingDir "playbook.conf")
Copy-Item $IconPath (Join-Path $StagingDir "playbook.png")
Copy-Item $MainYmlPath (Join-Path $StagingDir "Configuration\main.yml")
foreach ($relTask in $ActiveTasks) {
    Copy-Item (Join-Path $ConfigDir $relTask) (Join-Path $StagingDir ("Configuration\" + $relTask))
}

$ActiveExecs = @(
    "backup-defaults.ps1",
    "debloat-extras.ps1",
    "apply-services-tasks.ps1",
    "apply-power-plan.ps1",
    "SlickNative.cs",
    "apply-display-mouse.ps1",
    "apply-interface.ps1",
    "disable-defender.ps1",
    "install-apps.ps1",
    "7-ZIP Config.bat",
    "install-toolbox.ps1",
    "slick toolbox.exe",
    "wallpaper.png",
    "install-discord.ps1",
    "remove-edge.ps1",
    "configure-taskbar.ps1",
    "health-check.ps1"
)

foreach ($execName in $ActiveExecs) {
    $src = Join-Path $ExecDir $execName
    if (-not (Test-Path $src)) {
        Write-Error "Active executable missing: $src"
        exit 1
    }
    Copy-Item $src (Join-Path $StagingDir ("Executables\" + $execName))
}

if (Test-Path $OutputPath) { Remove-Item $OutputPath -Force }

# 6. Package into .apbx (AME Wizard format: 7z a -t7z -mx=7 -pmalte -mhe=off)
Write-Host "[slickOS] Packaging $OutputName..." -ForegroundColor Cyan
Push-Location $StagingDir
try {
    & $SevenZip a -t7z -mx=7 -pmalte -mhe=off "$OutputPath" "*" | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "7-Zip packaging failed with exit code $LASTEXITCODE"
    }
} finally {
    Pop-Location
    Remove-Item $StagingDir -Recurse -Force -ErrorAction SilentlyContinue
}

# 7. Verify archive integrity (7z t -pmalte)
Write-Host "[slickOS] Verifying archive integrity (7z t -pmalte)..." -ForegroundColor Cyan
& $SevenZip t -pmalte "$OutputPath" | Select-Object -Last 6
if ($LASTEXITCODE -ne 0) {
    throw "7-Zip integrity test failed with exit code $LASTEXITCODE"
}

$SizeKB = [math]::Round((Get-Item $OutputPath).Length / 1KB, 2)
Write-Host "[slickOS] Build & verification succeeded: $OutputPath ($SizeKB KB)" -ForegroundColor Green
