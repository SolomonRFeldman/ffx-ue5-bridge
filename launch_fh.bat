@echo off
rem Bot: Fahrenheit 1.0.0 attaches its crash handler as a debugger, and Windows gives a debugged FFX its slow debug heap
rem Bot: unless _NO_DEBUG_HEAP is set. A crash leaves a dump in fahrenheit\crash.
rem Bot: Pass "display" to show FFX's own window, which stays hidden otherwise.
setlocal
set "_NO_DEBUG_HEAP=1"
:args
if "%~1"=="" goto args_done
if /i "%~1"=="display" set "FFX_UE5_NATIVE_DISPLAY=1"
shift /1
goto args
:args_done
rem Bot: The mod builds into its bin; copy it out to where Fahrenheit loads it, as the harness's start_ffx does.
if not exist "%~dp0fahrenheit\mods\ffx-ue5\bin\ffx-ue5.dll" (echo No mod build in fahrenheit\mods\ffx-ue5\bin: run fahrenheit\mods\ffx-ue5\build.ps1 first.& exit /b 1)
copy /y "%~dp0fahrenheit\mods\ffx-ue5\bin\ffx-ue5.*" "%~dp0fahrenheit\mods\ffx-ue5\" >nul || exit /b 1
pwsh -NoProfile -ExecutionPolicy Bypass -File "%~dp0install-fahrenheit.ps1" || exit /b 1
cd /d "%~dp0fahrenheit\bin"
.\fhstage0.exe ..\..\FFX.exe
