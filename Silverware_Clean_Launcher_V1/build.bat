@echo off
setlocal EnableExtensions
cd /d "%~dp0"
echo ===========================================
echo    SILVERWARE LAUNCHER - C++ / Win32 x64
echo ===========================================
where cl >nul 2>&1
if errorlevel 1 (
    echo ERROR: cl.exe was not found.
    echo Run this from the x64 Native Tools Command Prompt for Visual Studio 2022.
    exit /b 1
)
cl /nologo /std:c++17 /EHsc /W4 /O2 /MT /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /DNOMINMAX /Fe:"Silverware_Launcher.exe" "main.cpp" /link /SUBSYSTEM:WINDOWS /MACHINE:X64 user32.lib gdi32.lib gdiplus.lib shell32.lib comctl32.lib winhttp.lib advapi32.lib
if errorlevel 1 (
    echo BUILD FAILED.
    exit /b 1
)
echo.
echo BUILD COMPLETE: Silverware_Launcher.exe
endlocal
