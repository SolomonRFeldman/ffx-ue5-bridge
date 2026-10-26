@echo off
rem Bot: Launches without Fahrenheit's debugger, whose debug events stall FFX's scene loads.
rem Bot: Pass "debug" to attach it, for crash handling and core dumps.
setlocal
set "debugger=--extdbg"
if /i "%~1"=="debug" set "debugger="
cd /d "%~dp0fahrenheit\bin"
.\fhstage0.exe ..\..\FFX.exe %debugger%
