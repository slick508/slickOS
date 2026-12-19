<#
.SYNOPSIS
    Valida o XML do playbook.conf, verifica todos os arquivos YAML referenciados em main.yml
    e empacota apenas os arquivos ativos do slickOS em dist/slickOS.apbx (7z com senha malte).
#>
[CmdletBinding()]
param(
    [string]$Version = "1.0.0",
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

# 1. Validar playbook.conf XML
Write-Host "[slickOS] Validando playbook.conf..." -ForegroundColor Cyan
$ConfPath = Join-Path $PlaybookDir "playbook.conf"
try {
    [xml]$XmlDoc = Get-Content -Path $ConfPath -Raw
    $PlaybookName = $XmlDoc.Playbook.Name
    $PlaybookVer = $XmlDoc.Playbook.Version
    Write-Host "  OK: $PlaybookName v$PlaybookVer ($($XmlDoc.Playbook.SupportedBuilds.string.Count) builds suportadas)" -ForegroundColor DarkGray
} catch {
    Write-Error "XML invalido em playbook.conf: $_"
    exit 1
}

# 2. Validar referencias de Tasks em Configuration/main.yml
Write-Host "[slickOS] Validando tarefas em Configuration\main.yml..." -ForegroundColor Cyan
$MainYmlPath = Join-Path $ConfigDir "main.yml"
$MainContent = Get-Content -Path $MainYmlPath -Raw
$TaskMatches = [regex]::Matches($MainContent, "path:\s*'([^']+)'")
$ActiveTasks = @()

foreach ($m in $TaskMatches) {
    $relTask = $m.Groups[1].Value
    $fullTask = Join-Path $ConfigDir $relTask
    if (-not (Test-Path $fullTask)) {
        Write-Error "Tarefa referenciada em main.yml nao encontrada: $fullTask"
        exit 1
    }
    $ActiveTasks += $relTask
    Write-Host "  OK: $relTask" -ForegroundColor DarkGray
}

# 3. Localizar 7-Zip
$SevenZip = @(
    "C:\Program Files\7-Zip\7z.exe",
    "C:\Program Files (x86)\7-Zip\7z.exe",
    (Get-Command "7z.exe" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source)
) | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1

if (-not $SevenZip) {
    Write-Error "7-Zip nao encontrado. Instale o 7-Zip em 'C:\Program Files\7-Zip\' e tente novamente."
    exit 1
}

# 4. Montar staging limpo apenas com arquivos ativos
if (-not (Test-Path $DistDir)) { New-Item -ItemType Directory -Path $DistDir | Out-Null }
if (Test-Path $StagingDir) { Remove-Item $StagingDir -Recurse -Force }
New-Item -ItemType Directory -Path (Join-Path $StagingDir "Configuration\Tasks") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $StagingDir "Executables") -Force | Out-Null

Copy-Item $ConfPath (Join-Path $StagingDir "playbook.conf")
Copy-Item $MainYmlPath (Join-Path $StagingDir "Configuration\main.yml")
foreach ($relTask in $ActiveTasks) {
    Copy-Item (Join-Path $ConfigDir $relTask) (Join-Path $StagingDir ("Configuration\" + $relTask))
}

# Copia scripts ativos de Executables
foreach ($scriptName in @("backup-defaults.ps1", "apply-power-plan.ps1", "install-apps.ps1")) {
    $src = Join-Path $ExecDir $scriptName
    if (Test-Path $src) {
        Copy-Item $src (Join-Path $StagingDir ("Executables\" + $scriptName))
    }
}

if (Test-Path $OutputPath) { Remove-Item $OutputPath -Force }

# 5. Empacotar em .apbx (7z com senha malte)
Write-Host "[slickOS] Empacotando $OutputName..." -ForegroundColor Cyan
Push-Location $StagingDir
try {
    & $SevenZip a -t7z -mx=7 -pmalte -mhe=off "$OutputPath" "*" | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "7-Zip retornou codigo de erro $LASTEXITCODE"
    }
} finally {
    Pop-Location
    Remove-Item $StagingDir -Recurse -Force -ErrorAction SilentlyContinue
}

$SizeKB = [math]::Round((Get-Item $OutputPath).Length / 1KB, 2)
Write-Host "[slickOS] Build concluido com sucesso: $OutputPath ($SizeKB KB)" -ForegroundColor Green
