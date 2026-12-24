<#
.SYNOPSIS
    Installs Discord cleanly via direct official download (ZERO Winget):
    - Kills running Discord processes
    - Cleans %LocalAppData%\Discord\SquirrelTemp
    - Launches DiscordSetup.exe unelevated via explorer.exe (prevents InconsistentInstallerState)
#>
$ErrorActionPreference = "SilentlyContinue"

$LogDir = "C:\ProgramData\slickOS\logs"
$LogFile = Join-Path $env:TEMP "slickOS-discord.log"
try {
    if (-not (Test-Path $LogDir)) { New-Item -ItemType Directory -Path $LogDir -Force -ErrorAction Stop | Out-Null }
    $probe = Join-Path $LogDir "apps-install.log"
    "" | Out-File -FilePath $probe -Append -Encoding utf8 -ErrorAction Stop
    $LogFile = $probe
} catch {}
function Write-Log([string]$Msg) {
    $ts = (Get-Date).ToString("yyyy-MM-dd HH:mm:ss")
    "[$ts] [discord] $Msg" | Out-File -FilePath $LogFile -Append -Encoding utf8
}

# 1. Close any running Discord processes
Get-Process -Name "Discord", "DiscordSetup", "Update" -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -like "Discord*" -or ($_.Path -like "*\Discord\*") } |
    Stop-Process -Force -ErrorAction SilentlyContinue

# 2. Clean SquirrelTemp to prevent InconsistentInstallerState
$squirrelTemp = Join-Path $env:LOCALAPPDATA "Discord\SquirrelTemp"
if (Test-Path $squirrelTemp) {
    Remove-Item -Path $squirrelTemp -Recurse -Force -ErrorAction SilentlyContinue
}

# 3. Direct official download
$setupPath = Join-Path $env:TEMP "DiscordSetup.exe"
if (Test-Path $setupPath) { Remove-Item $setupPath -Force -ErrorAction SilentlyContinue }

$url = "https://discord.com/api/downloads/distributions/app/installers/latest?channel=stable&platform=win&arch=x64"
$curl = Join-Path $env:SystemRoot "System32\curl.exe"
$ok = $false
if (Test-Path $curl) {
    & $curl -L -s -S -f --retry 3 --max-time 600 -o $setupPath $url 2>$null
    $ok = ($LASTEXITCODE -eq 0 -and (Test-Path $setupPath) -and ((Get-Item $setupPath).Length -gt 1048576))
}
if (-not $ok) {
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        Invoke-WebRequest -Uri $url -OutFile $setupPath -UseBasicParsing -TimeoutSec 300
        $ok = ((Test-Path $setupPath) -and ((Get-Item $setupPath).Length -gt 1048576))
    } catch { $ok = $false }
}

if (-not $ok) {
    Write-Log "WARN: Failed to download DiscordSetup.exe"
    exit 0
}

# 4. Launch unelevated via explorer.exe (prevents Squirrel InconsistentInstallerState)
Start-Process -FilePath "explorer.exe" -ArgumentList "`"$setupPath`""
Write-Log "Launched DiscordSetup.exe unelevated via explorer.exe"

# Wait up to 90s for Discord Update.exe to appear, then let setup finish cleanly
$updateExe = Join-Path $env:LOCALAPPDATA "Discord\Update.exe"
for ($i = 0; $i -lt 30; $i++) {
    if (Test-Path $updateExe) { break }
    Start-Sleep -Seconds 3
}
