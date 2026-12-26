#Requires -Version 7.4
# Bot: Puts this checkout's Fahrenheit release and its built mod, building it if it never was, in the Fahrenheit folder.
#
# Usage: .\install-mod.ps1   (after ffx\build.ps1, to install a change)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot "ffx\bin\ffx-ue5-bridge.dll"))) {
    & (Join-Path $PSScriptRoot "ffx\build.ps1")
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

& (Join-Path $PSScriptRoot "install-fahrenheit.ps1")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$deployed = New-Item -ItemType Directory -Force (Join-Path (& (Join-Path $PSScriptRoot "fahrenheit-folder.ps1")) "mods\ffx-ue5-bridge")
Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot "ffx\bin") -Filter "ffx-ue5-bridge.*" -File | Copy-Item -Destination $deployed
exit 0
