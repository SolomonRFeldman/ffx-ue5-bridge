#Requires -Version 7.4
# Bot: Outputs the FINAL FANTASY X/X-2 HD Remaster folder, the one of FFX.exe: Path to Game in Fahrenheit's launcher, as UE5 uses.

$ErrorActionPreference = "Stop"

$fahrenheit = & (Join-Path $PSScriptRoot "fahrenheit-folder.ps1")
$settings   = Join-Path $fahrenheit "config\fhmodmgr.config.json"
$folder     = if (Test-Path -LiteralPath $settings) { (Get-Content -Raw -LiteralPath $settings | ConvertFrom-Json).path_game }

# Bot: Not Join-Path, which fails on a drive that is gone.
if (-not $folder -or -not [IO.File]::Exists([IO.Path]::Combine($folder, "FFX.exe"))) {
    throw "Fahrenheit's Path to Game $(if ($folder) { "has no FFX.exe: $folder" } else { "isn't set" }). Run fhstart.exe in $fahrenheit and set it to your FINAL FANTASY X/X-2 HD Remaster folder"
}
return (Get-Item -LiteralPath $folder).FullName
