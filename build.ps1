#Requires -Version 7.4
# Bot: Makes a clone ready to use: builds the mod, installs it and its Fahrenheit in the Fahrenheit folder, and builds the
# UE5 project. Needs FFX and the project's editor closed.
#
# Usage: .\build.ps1

$ErrorActionPreference = "Stop"

foreach ($step in "ffx\build.ps1", "install-mod.ps1", "ue5\build.ps1") {
    & (Join-Path $PSScriptRoot $step)
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
exit 0
