@echo off
rem Bot: Launches without Fahrenheit's debugger, whose debug events stall FFX's scene loads.
rem Bot: Pass "debug" to attach it, for crash handling and core dumps.
rem Bot: Pass "display" to show FFX's own window, which stays hidden otherwise.
setlocal
set "debugger=--extdbg"
:args
if "%~1"=="" goto args_done
if /i "%~1"=="debug" set "debugger="
if /i "%~1"=="display" set "FFX_UE5_NATIVE_DISPLAY=1"
shift /1
goto args
:args_done
rem Bot: The mod builds into its bin; copy it out to where Fahrenheit loads it, as the harness's start_ffx does.
if not exist "%~dp0fahrenheit\mods\ffx-ue5\bin\ffx-ue5.dll" (echo No mod build in fahrenheit\mods\ffx-ue5\bin: run fahrenheit\mods\ffx-ue5\build.ps1 first.& exit /b 1)
copy /y "%~dp0fahrenheit\mods\ffx-ue5\bin\ffx-ue5.*" "%~dp0fahrenheit\mods\ffx-ue5\" >nul || exit /b 1
cd /d "%~dp0fahrenheit\bin"
.\fhstage0.exe ..\..\FFX.exe %debugger%
