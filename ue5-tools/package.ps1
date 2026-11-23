# Packages the framework game into <project>/Saved/Packaged and records it as a release mods can be cooked against.
# It packages the FFXBridge deployed in the project, so deploy the checkout you mean to release first (start_ue5).
param(
    [Parameter(Mandatory)] [string] $Version,
    [ValidateSet("Development", "Shipping")] [string] $Configuration = "Development",
    [string] $Project,
    [string] $Engine
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ue5-project.ps1")
if (-not $Project) { $Project = Get-Ue5Project }
if (-not $Engine) { $Engine = Get-Ue5Engine }

$projectDir = Split-Path $Project
$packaged = Join-Path $projectDir "Saved\Packaged"
$log = Join-Path $projectDir "Saved\package-$Version.log"

# Bot: UBT enables every plugin in <project>/Mods for the game target and the cooker cooks every enabled plugin's
# content, so the release would ship the mods being made; they are moved out of the project while it packages.
$mods = Join-Path $projectDir "Mods"
$modsAside = Join-Path $projectDir "Saved\ModsAsideWhilePackaging"
if (Test-Path $modsAside) { throw "$modsAside exists: a previous packaging run didn't restore it; move it back to $mods" }
if (Test-Path $mods) { Move-Item $mods $modsAside }
try {
    # Bot: UBT refuses to build while any editor of this engine install has Live Coding up (its mutex names the
    # engine's UnrealEditor.exe, not the project), e.g. the harness's editor.
    & "$Engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -platform=Win64 "-clientconfig=$Configuration" `
        "-ubtargs=-NoHotReloadFromIDE" -build -cook -stage -pak -archive "-archivedirectory=$packaged" "-createreleaseversion=$Version" -nop4 -utf8output -unattended *> $log
    if ($LASTEXITCODE -ne 0) { throw "packaging failed ($LASTEXITCODE); see $log" }
}
finally {
    if (Test-Path $modsAside) { Move-Item $modsAside $mods }
}

$projectName = [IO.Path]::GetFileNameWithoutExtension($Project)
New-Item -ItemType Directory -Force (Join-Path $packaged "Windows\$projectName\Mods") | Out-Null
Write-Host "Packaged $Version to $packaged\Windows; release metadata in $projectDir\Releases\$Version"
