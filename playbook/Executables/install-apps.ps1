<#
.SYNOPSIS
    Instala silenciosamente runtimes de jogos (VC++ 2015-2022 x64/x86 + DirectX),
    navegador ou aplicativo selecionado no AME Wizard via Winget oficial da Microsoft.
    Registra tudo em C:\ProgramData\slickOS\logs\apps-install.log e pula sem erro se offline.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("runtimes", "brave", "firefox", "chrome", "zen", "7zip", "discord", "steam", "obs", "afterburner")]
    [string]$App
)

$ErrorActionPreference = "SilentlyContinue"

$LogDir = "C:\ProgramData\slickOS\logs"
if (-not (Test-Path $LogDir)) { New-Item -ItemType Directory -Path $LogDir -Force | Out-Null }
$LogFile = Join-Path $LogDir "apps-install.log"

function Write-Log {
    param([string]$Msg)
    $ts = (Get-Date).ToString("yyyy-MM-dd HH:mm:ss")
    "[$ts] [$App] $Msg" | Out-File -FilePath $LogFile -Append -Encoding utf8
}

# Verifica conectividade basica (evita travar em VM offline)
$Online = Test-Connection -ComputerName "1.1.1.1" -Count 1 -Quiet -ErrorAction SilentlyContinue
if (-not $Online) {
    Write-Log "SKIP: Sem conexao com a internet."
    exit 0
}

$WingetPackages = @{
    runtimes    = @(
        "Microsoft.VCRedist.2015+.x64",
        "Microsoft.VCRedist.2015+.x86",
        "Microsoft.DirectX"
    )
    brave       = @("Brave.Brave")
    firefox     = @("Mozilla.Firefox")
    chrome      = @("Google.Chrome")
    zen         = @("Zen-Team.Zen-Browser")
    "7zip"      = @("7zip.7zip")
    discord     = @("Discord.Discord")
    steam       = @("Valve.Steam")
    obs         = @("OBSProject.OBSStudio")
    afterburner = @("Guru3D.Afterburner")
}

# Resolve caminho do winget.exe mesmo rodando como SYSTEM / TrustedInstaller
$WingetExe = Get-Command "winget.exe" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $WingetExe) {
    $WingetExe = Get-ChildItem "C:\Program Files\WindowsApps\Microsoft.DesktopAppInstaller_*_x64__8wekyb3d8bbwe\winget.exe" -ErrorAction SilentlyContinue |
        Select-Object -Last 1 -ExpandProperty FullName
}

if (-not $WingetExe -or -not (Test-Path $WingetExe)) {
    Write-Log "SKIP: Winget (App Installer) nao encontrado nesta build."
    exit 0
}

foreach ($PkgId in $WingetPackages[$App]) {
    Write-Log "Instalando via Winget: $PkgId"
    $p = Start-Process -FilePath $WingetExe -ArgumentList @(
        "install", "--id", $PkgId, "-e",
        "--silent", "--accept-package-agreements", "--accept-source-agreements", "--disable-interactivity"
    ) -Wait -PassThru -WindowStyle Hidden

    if ($p.ExitCode -eq 0) {
        Write-Log "OK: $PkgId instalado com sucesso."
    } else {
        Write-Log "WARN: Winget retornou codigo $($p.ExitCode) para $PkgId."
    }
}
