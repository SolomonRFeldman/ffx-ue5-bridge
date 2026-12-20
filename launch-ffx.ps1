#Requires -Version 7.4
# Bot: Puts this checkout's built mod, building it if it never was, and its Fahrenheit release in the game folder and
# launches FFX through them.
#
# Usage: .\launch-ffx.ps1 [display]   ("display" shows FFX's own window, which stays hidden otherwise)

param([ValidateSet("display")] [string] $Show)

$ErrorActionPreference = "Stop"

$gameFolder = & (Join-Path $PSScriptRoot "game-folder.ps1")
$mod        = Join-Path $PSScriptRoot "fahrenheit\mods\ffx-ue5"
$built      = Join-Path $mod "bin"
if (-not (Test-Path -LiteralPath (Join-Path $built "ffx-ue5.dll"))) {
    & (Join-Path $mod "build.ps1")
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

& (Join-Path $PSScriptRoot "install-fahrenheit.ps1") -GameFolder $gameFolder
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$deployed = New-Item -ItemType Directory -Force (Join-Path $gameFolder "fahrenheit\mods\ffx-ue5")
Get-ChildItem -LiteralPath $built -Filter "ffx-ue5.*" -File | Copy-Item -Destination $deployed

# Bot: Fahrenheit 1.0.0 attaches its crash handler as a debugger, and Windows gives a debugged FFX its slow debug heap
# unless _NO_DEBUG_HEAP is set. A crash leaves a dump in the game folder's fahrenheit\crash.
$env:_NO_DEBUG_HEAP = "1"
if ($Show) { $env:FFX_UE5_NATIVE_DISPLAY = "1" }
Set-Location -LiteralPath (Join-Path $gameFolder "fahrenheit\bin")
& .\fhstage0.exe ..\..\FFX.exe
exit $LASTEXITCODE
