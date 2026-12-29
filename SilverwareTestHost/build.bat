@echo off
setlocal
cd /d "%~dp0"

where cl >nul 2>nul
if errorlevel 1 (
  echo ERROR: cl.exe not found.
  echo Open "x64 Native Tools Command Prompt for VS 2022" and run this file again.
  pause
  exit /b 1
)

cl /nologo /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE SilverwareTestHost.cpp /Fe:SilverwareTestHost.exe
if errorlevel 1 (
  echo BUILD FAILED.
  pause
  exit /b 1
)

echo.
echo BUILD SUCCESS: %CD%\SilverwareTestHost.exe
echo Place your authorized test DLL beside the EXE, or pass its full path as an argument.
pause
