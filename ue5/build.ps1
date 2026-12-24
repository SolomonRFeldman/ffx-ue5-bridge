#Requires -Version 7.4
# Bot: Makes the UE5 project ready to open: downloads plugins it lacks or has outdated, builds its editor target and generates its
# Content when that's out of date. Needs the project's editor closed.
#
# Usage: .\build.ps1

$ErrorActionPreference = "Stop"
$tools = Join-Path $PSScriptRoot "..\ue5-tools"
. (Join-Path $tools "ue5-project.ps1")
$project = Get-Ue5Project
$engine  = Get-Ue5Engine

Write-Host "=== UE5 plugins ===" -ForegroundColor Cyan
& (Join-Path $tools "install-plugins.ps1")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "=== UE5 editor, with $engine ===" -ForegroundColor Cyan
& "$engine\Engine\Build\BatchFiles\Build.bat" FFXUE5BridgeEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "=== UE5 content ===" -ForegroundColor Cyan
& (Join-Path $tools "generate-content.ps1") -IfChanged

Write-Host "Ready: $project" -ForegroundColor Green
exit 0
