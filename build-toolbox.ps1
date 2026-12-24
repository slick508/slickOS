<#
.SYNOPSIS
    Compiles slick toolbox (C++20 / Dear ImGui / DirectX 11 / Win32) directly with
    installed MSVC cl.exe into dist\slick toolbox.exe.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"

$RootDir    = Split-Path -Parent $MyInvocation.MyCommand.Path
$ToolboxDir = Join-Path $RootDir "toolbox"
$SrcDir     = Join-Path $ToolboxDir "src"
$ResDir     = Join-Path $ToolboxDir "res"
$ThirdParty = Join-Path $ToolboxDir "third_party"
$ImGuiDir   = Join-Path $ThirdParty "imgui"
$BuildDir   = Join-Path $ToolboxDir "build"
$DistDir    = Join-Path $RootDir "dist"
$OutExe     = Join-Path $DistDir "slick toolbox.exe"

# 1. Ensure dependencies exist
if (-not (Test-Path (Join-Path $ImGuiDir "imgui.h"))) {
    Write-Host "[slick toolbox] Cloning Dear ImGui..." -ForegroundColor Cyan
    New-Item -ItemType Directory -Force -Path $ThirdParty | Out-Null
    git clone --depth 1 https://github.com/ocornut/imgui.git "$ImGuiDir"
    if ($LASTEXITCODE -ne 0) { throw "Failed to clone Dear ImGui." }
}
$JsonHpp = Join-Path $ThirdParty "nlohmann\json.hpp"
if (-not (Test-Path $JsonHpp)) {
    Write-Host "[slick toolbox] Downloading nlohmann/json.hpp..." -ForegroundColor Cyan
    New-Item -ItemType Directory -Force -Path (Split-Path $JsonHpp) | Out-Null
    & "$env:SystemRoot\System32\curl.exe" -L -s -S -f -o "$JsonHpp" "https://github.com/nlohmann/json/releases/latest/download/json.hpp"
    if ($LASTEXITCODE -ne 0) { throw "Failed to download nlohmann/json.hpp." }
}

# 2. Locate vcvars64.bat
$VcVars = $null
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
    if ($vsPath) {
        $candidate = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
        if (Test-Path $candidate) { $VcVars = $candidate }
    }
}
if (-not $VcVars) {
    $fallback = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
    if (Test-Path $fallback) { $VcVars = $fallback }
}
if (-not $VcVars) {
    throw "MSVC vcvars64.bat not found. Install Visual Studio C++ build tools."
}

New-Item -ItemType Directory -Force -Path $BuildDir, $DistDir | Out-Null

# 3. Collect sources
$SrcFiles = Get-ChildItem -Path $SrcDir -Recurse -Filter "*.cpp" | Select-Object -ExpandProperty FullName
if (-not $SrcFiles -or $SrcFiles.Count -eq 0) {
    throw "No .cpp files found in $SrcDir"
}

$ImGuiFiles = @(
    (Join-Path $ImGuiDir "imgui.cpp"),
    (Join-Path $ImGuiDir "imgui_draw.cpp"),
    (Join-Path $ImGuiDir "imgui_tables.cpp"),
    (Join-Path $ImGuiDir "imgui_widgets.cpp"),
    (Join-Path $ImGuiDir "backends\imgui_impl_win32.cpp"),
    (Join-Path $ImGuiDir "backends\imgui_impl_dx11.cpp")
)

$AllSources = @($SrcFiles) + @($ImGuiFiles)
$QuotedSources = ($AllSources | ForEach-Object { "`"$_`"" }) -join " "

$RcFile  = Join-Path $ResDir "app.rc"
$ResFile = Join-Path $BuildDir "app.res"

$Libs = @(
    "d3d11.lib", "dxgi.lib", "dwmapi.lib", "pdh.lib", "winhttp.lib",
    "shell32.lib", "ole32.lib", "oleaut32.lib", "advapi32.lib",
    "user32.lib", "gdi32.lib", "comdlg32.lib", "shlwapi.lib",
    "wbemuuid.lib", "ntdll.lib", "iphlpapi.lib", "setupapi.lib",
    "powrprof.lib", "psapi.lib", "uuid.lib", "version.lib",
    "windowscodecs.lib"
) -join " "

$BatPath = Join-Path $BuildDir "_build.bat"
$BatContent = @"
@echo off
call "$VcVars" >nul
if errorlevel 1 exit /b 1
cd /d "$BuildDir"
echo [slick toolbox] Compiling resources (app.rc)...
rc.exe /nologo /fo "$ResFile" "$RcFile"
if errorlevel 1 exit /b 1
echo [slick toolbox] Compiling $($AllSources.Count) C++20 translation units...
cl.exe /nologo /MP /std:c++20 /O2 /MT /EHsc /utf-8 /W3 /DNDEBUG /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I"$SrcDir" /I"$ThirdParty" /I"$ImGuiDir" /I"$ImGuiDir\backends" /Fo"$BuildDir\\" /Fe"$OutExe" $QuotedSources "$ResFile" /link /SUBSYSTEM:WINDOWS /MANIFEST:NO /OPT:REF /OPT:ICF $Libs
if errorlevel 1 exit /b 1
exit /b 0
"@
$BatContent | Out-File -FilePath $BatPath -Encoding ascii -Force

Write-Host "[slick toolbox] Building with $VcVars..." -ForegroundColor Cyan
& cmd.exe /c "`"$BatPath`""
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE"
}

if (-not (Test-Path $OutExe)) {
    throw "Expected output executable not found: $OutExe"
}

$SizeMB = [math]::Round((Get-Item $OutExe).Length / 1MB, 2)
Write-Host "[slick toolbox] Build succeeded: $OutExe ($SizeMB MB)" -ForegroundColor Green
