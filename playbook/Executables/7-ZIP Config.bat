@echo off
setlocal
set "SZ_DIR=%ProgramFiles%\7-Zip"
set "SZ_FM=%SZ_DIR%\7zFM.exe"
set "SZ_DLL=%SZ_DIR%\7z.dll"

if not exist "%SZ_FM%" exit /b 0

REM Configure clean 7-Zip context menu (cascaded menu, essential extract/archive items)
reg add "HKCU\SOFTWARE\7-Zip\Options" /v "CascadedMenu" /t REG_DWORD /d 1 /f >nul 2>&1
reg add "HKCU\SOFTWARE\7-Zip\Options" /v "MenuIcons" /t REG_DWORD /d 1 /f >nul 2>&1
reg add "HKCU\SOFTWARE\7-Zip\Options" /v "ContextMenu" /t REG_DWORD /d 33287 /f >nul 2>&1
reg add "HKCU\SOFTWARE\7-Zip\FM" /v "ShowDots" /t REG_DWORD /d 1 /f >nul 2>&1
reg add "HKCU\SOFTWARE\7-Zip\FM" /v "ShowRealFileIcons" /t REG_DWORD /d 1 /f >nul 2>&1

REM Associate common archive formats cleanly with 7-Zip
for %%E in (7z zip rar tar gz bz2 xz tgz tbz2 txz iso cab) do (
    reg add "HKLM\SOFTWARE\Classes\.%%E" /ve /t REG_SZ /d "7-Zip.%%E" /f >nul 2>&1
    reg add "HKLM\SOFTWARE\Classes\7-Zip.%%E" /ve /t REG_SZ /d "%%E Archive" /f >nul 2>&1
    reg add "HKLM\SOFTWARE\Classes\7-Zip.%%E\DefaultIcon" /ve /t REG_SZ /d "\"%SZ_DLL%\",0" /f >nul 2>&1
    reg add "HKLM\SOFTWARE\Classes\7-Zip.%%E\shell\open\command" /ve /t REG_SZ /d "\"%SZ_FM%\" \"%%1\"" /f >nul 2>&1
)

exit /b 0
