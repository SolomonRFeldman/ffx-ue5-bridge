#Requires -Version 7.4
# Bot: Puts this checkout's built mod, building it if it never was, and its Fahrenheit release in the Fahrenheit folder and
# launches FFX through them, leaving UE5 to the editor.
#
# Usage: .\launch-ffx.ps1 [display]   ("display" shows FFX's own window, which stays hidden otherwise)

param([ValidateSet("display")] [string] $Show)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot "ffx\bin\ffx-ue5-bridge.dll"))) {
    & (Join-Path $PSScriptRoot "ffx\build.ps1")
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

& (Join-Path $PSScriptRoot "install-mod.ps1")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$gameFolder = & (Join-Path $PSScriptRoot "game-folder.ps1")
$fahrenheit = & (Join-Path $PSScriptRoot "fahrenheit-folder.ps1")
$env:FFX_UE5_NO_GAME_LAUNCH = "1"
if ($Show) { $env:FFX_UE5_NATIVE_DISPLAY = "1" }
Set-Location -LiteralPath (Join-Path $fahrenheit "bin")
& .\fhstage0.exe (Join-Path $gameFolder "FFX.exe")
exit $LASTEXITCODE
