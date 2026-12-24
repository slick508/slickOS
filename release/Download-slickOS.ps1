<#
.SYNOPSIS
    Baixa automaticamente o AME Beta oficial e a versao mais recente do playbook slickOS.apbx
    para a pasta release\, deixando tudo pronto para aplicar no Windows.
#>
[CmdletBinding()]
param(
    [switch]$NoPrompt
)

$ErrorActionPreference = "Stop"

$ReleaseDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$AmeDir     = Join-Path $ReleaseDir "AME Beta"
$AmeZip     = Join-Path $ReleaseDir "AME Beta.zip"
$PlaybookOut = Join-Path $ReleaseDir "slickOS.apbx"

function Download-File {
    param([string[]]$Urls, [string]$Dest)
    $curl = Join-Path $env:SystemRoot "System32\curl.exe"
    foreach ($url in $Urls) {
        Write-Host "  Baixando: $url" -ForegroundColor DarkGray
        if (Test-Path $Dest) { Remove-Item $Dest -Force -ErrorAction SilentlyContinue }
        if (Test-Path $curl) {
            & $curl -L -s -S -f --retry 3 --max-time 300 -o $Dest $url
            if ($LASTEXITCODE -eq 0 -and (Test-Path $Dest) -and ((Get-Item $Dest).Length -gt 10000)) {
                return $true
            }
        }
        try {
            [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
            Invoke-WebRequest -Uri $url -OutFile $Dest -UseBasicParsing -TimeoutSec 300
            if ((Test-Path $Dest) -and ((Get-Item $Dest).Length -gt 10000)) { return $true }
        } catch {}
    }
    return $false
}

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "       slickOS v2.0.0 Downloader        " -ForegroundColor White
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

# 1. Baixar AME Beta oficial
Write-Host "[1/2] Baixando AME Beta oficial..." -ForegroundColor Cyan
$ameUrls = @(
    "https://download.ameliorated.io/AME%20Beta.zip",
    "https://download.amelabs.net/AME%20Beta.zip"
)
if (-not (Download-File -Urls $ameUrls -Dest $AmeZip)) {
    throw "Falha ao baixar o AME Beta. Verifique sua conexao com a internet."
}

if (Test-Path $AmeDir) { Remove-Item $AmeDir -Recurse -Force -ErrorAction SilentlyContinue }
New-Item -ItemType Directory -Path $AmeDir -Force | Out-Null
Expand-Archive -Path $AmeZip -DestinationPath $AmeDir -Force
Remove-Item $AmeZip -Force -ErrorAction SilentlyContinue
Write-Host "  OK: AME Beta extraido em $AmeDir" -ForegroundColor Green

# 2. Baixar slickOS.apbx mais recente do GitHub (com fallback local do repositorio)
Write-Host ""
Write-Host "[2/2] Baixando slickOS.apbx..." -ForegroundColor Cyan
$apbxUrls = @(
    "https://github.com/slick508/slickOS/raw/main/dist/slickOS.apbx"
)
$apbxOk = Download-File -Urls $apbxUrls -Dest $PlaybookOut
if (-not $apbxOk) {
    $localApbx = Join-Path (Split-Path -Parent $ReleaseDir) "dist\slickOS.apbx"
    if (Test-Path $localApbx) {
        Copy-Item -Path $localApbx -Destination $PlaybookOut -Force
        $apbxOk = $true
        Write-Host "  OK: copiado de $localApbx" -ForegroundColor Green
    }
}
if (-not $apbxOk) {
    throw "Falha ao baixar slickOS.apbx."
}

$apbxSizeKB = [math]::Round((Get-Item $PlaybookOut).Length / 1KB, 1)
Write-Host "  OK: slickOS.apbx pronto ($apbxSizeKB KB)" -ForegroundColor Green

# Localizar executavel do AME Beta
$AmeExe = Get-ChildItem -Path $AmeDir -Recurse -Filter "*.exe" -ErrorAction SilentlyContinue | Select-Object -First 1

Write-Host ""
Write-Host "========================================" -ForegroundColor Green
Write-Host "  Tudo pronto na pasta release\!        " -ForegroundColor Green
Write-Host "========================================" -ForegroundColor Green
Write-Host "1. Desative temporariamente a Protecao em Tempo Real e Adulteracao do Defender."
if ($AmeExe) {
    Write-Host "2. Abra: $($AmeExe.FullName)"
} else {
    Write-Host "2. Abra o executavel dentro de: $AmeDir"
}
Write-Host "3. Arraste/selecione: $PlaybookOut"
Write-Host "4. Escolha seu preset (Daily Use / Competitive / Extreme) e aguarde reiniciar."
Write-Host "5. Apos reiniciar, o atalho 'slick toolbox' estara pronto na Area de Trabalho."
Write-Host ""

if (-not $NoPrompt) {
    Read-Host "Pressione Enter para sair"
}
