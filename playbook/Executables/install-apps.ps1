<#
.SYNOPSIS
    Installs official runtimes, 7-Zip 24.04 (+ 7-ZIP Config.bat), and selected browsers
    using direct official vendor downloads via curl.exe (ZERO Winget, ZERO Chocolatey).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("runtimes", "7zip", "chrome", "brave", "firefox")]
    [string]$App
)

$ErrorActionPreference = "SilentlyContinue"

$LogDir = "C:\ProgramData\slickOS\logs"
if (-not (Test-Path $LogDir)) { New-Item -ItemType Directory -Path $LogDir -Force | Out-Null }
$LogFile = Join-Path $LogDir "apps-install.log"
$TempDir = Join-Path $env:TEMP "slickOS-dl"
if (-not (Test-Path $TempDir)) { New-Item -ItemType Directory -Path $TempDir -Force | Out-Null }

function Write-Log([string]$Msg) {
    $ts = (Get-Date).ToString("yyyy-MM-dd HH:mm:ss")
    "[$ts] [$App] $Msg" | Out-File -FilePath $LogFile -Append -Encoding utf8
}

function Download-Official([string]$Url, [string]$OutFile) {
    if (Test-Path $OutFile) { Remove-Item $OutFile -Force -ErrorAction SilentlyContinue }
    $curl = Join-Path $env:SystemRoot "System32\curl.exe"
    if (Test-Path $curl) {
        & $curl -L -s -S -f --retry 3 --max-time 600 -o $OutFile $Url 2>$null
        if ($LASTEXITCODE -eq 0 -and (Test-Path $OutFile) -and ((Get-Item $OutFile).Length -gt 10240)) {
            return $true
        }
    }
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        Invoke-WebRequest -Uri $Url -OutFile $OutFile -UseBasicParsing -TimeoutSec 300
        return ((Test-Path $OutFile) -and ((Get-Item $OutFile).Length -gt 10240))
    } catch {
        return $false
    }
}

function Run-Silent([string]$File, [string]$Arguments, [int]$TimeoutMinutes = 10) {
    $p = Start-Process -FilePath $File -ArgumentList $Arguments -PassThru -WindowStyle Hidden
    if ($p -and -not $p.WaitForExit($TimeoutMinutes * 60000)) {
        & taskkill.exe /T /F /PID $p.Id 2>$null | Out-Null
        return -1
    }
    if ($p) { return $p.ExitCode }
    return -1
}

switch ($App) {
    "runtimes" {
        $vc64 = Join-Path $TempDir "vc_redist.x64.exe"
        if (Download-Official "https://aka.ms/vs/17/release/vc_redist.x64.exe" $vc64) {
            $ec = Run-Silent $vc64 "/install /quiet /norestart"
            Write-Log "VC++ 2015-2022 x64 exit=$ec"
            Remove-Item $vc64 -Force
        } else { Write-Log "WARN: Failed to download VC++ x64" }

        $vc86 = Join-Path $TempDir "vc_redist.x86.exe"
        if (Download-Official "https://aka.ms/vs/17/release/vc_redist.x86.exe" $vc86) {
            $ec = Run-Silent $vc86 "/install /quiet /norestart"
            Write-Log "VC++ 2015-2022 x86 exit=$ec"
            Remove-Item $vc86 -Force
        } else { Write-Log "WARN: Failed to download VC++ x86" }

        $dx = Join-Path $TempDir "dxwebsetup.exe"
        if (Download-Official "https://download.microsoft.com/download/1/7/1/1718CCC4-6315-4D8E-9543-8E28A4E18C4C/dxwebsetup.exe" $dx) {
            $ec = Run-Silent $dx "/Q"
            Write-Log "DirectX Runtime exit=$ec"
            Remove-Item $dx -Force
        } else { Write-Log "WARN: Failed to download DirectX Runtime" }
    }

    "7zip" {
        $sz = Join-Path $TempDir "7z2409-x64.exe"
        $szOk = Download-Official "https://www.7-zip.org/a/7z2409-x64.exe" $sz
        if (-not $szOk) {
            $szOk = Download-Official "https://github.com/ip7z/7zip/releases/download/24.09/7z2409-x64.exe" $sz
        }
        if ($szOk) {
            $ec = Run-Silent $sz "/S"
            Write-Log "7-Zip 24.09 x64 exit=$ec"
            Remove-Item $sz -Force
        } else { Write-Log "WARN: Failed to download 7-Zip 24.09" }

        $cfgBat = Join-Path $PSScriptRoot "7-ZIP Config.bat"
        if (Test-Path $cfgBat) {
            $ecCfg = Run-Silent "cmd.exe" "/c `"$cfgBat`"" 2
            Write-Log "7-ZIP Config.bat exit=$ecCfg"
        }
    }

    "chrome" {
        $msi = Join-Path $TempDir "googlechromestandaloneenterprise64.msi"
        if (Download-Official "https://dl.google.com/dl/chrome/install/googlechromestandaloneenterprise64.msi" $msi) {
            $ec = Run-Silent "msiexec.exe" "/i `"$msi`" /qn /norestart"
            Write-Log "Google Chrome exit=$ec"
            Remove-Item $msi -Force
        } else { Write-Log "WARN: Failed to download Google Chrome" }
    }

    "brave" {
        $brave = Join-Path $TempDir "BraveBrowserSetup.exe"
        if (Download-Official "https://laptop-updates.brave.com/latest/winx64" $brave) {
            $ec = Run-Silent $brave "/silent /install"
            Write-Log "Brave Browser exit=$ec"
            Remove-Item $brave -Force
        } else { Write-Log "WARN: Failed to download Brave" }

        # Prevent Brave from nagging to become the default browser on every launch
        $bravePol = "HKLM:\SOFTWARE\Policies\BraveSoftware\Brave"
        if (-not (Test-Path $bravePol)) { New-Item -Path $bravePol -Force | Out-Null }
        Set-ItemProperty -Path $bravePol -Name "DefaultBrowserSettingEnabled" -Value 0 -Type DWord -Force
        Write-Log "Applied Brave policy DefaultBrowserSettingEnabled = 0"
    }

    "firefox" {
        $ff = Join-Path $TempDir "FirefoxSetup.exe"
        if (Download-Official "https://download.mozilla.org/?product=firefox-latest-ssl&os=win64&lang=en-US" $ff) {
            $ec = Run-Silent $ff "/S"
            Write-Log "Mozilla Firefox exit=$ec"
            Remove-Item $ff -Force
        } else { Write-Log "WARN: Failed to download Firefox" }
    }
}
