@echo off
rem Bot: launch-ffx.ps1 for a double click; pass "display" to show FFX's own window.
pwsh -NoProfile -ExecutionPolicy Bypass -File "%~dp0launch-ffx.ps1" %*
set "code=%errorlevel%"
rem Bot: Explorer closes a double click's window at once, so a failure waits there to be read; other callers get its code.
if not "%code%"=="0" pwsh -NoProfile -Command "exit [int]((Get-Process -Id $PID).Parent.Parent.Name -eq 'explorer')" || pause
exit /b %code%
