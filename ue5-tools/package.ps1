# Bot: Packages the framework game into <project>/Saved/Packaged and records it as a release mods can be built against,
# with the code-mod table and stand-ins beside its exe and the code-mod SDK in its release folder.
param(
    [Parameter(Mandatory)] [string] $Version,
    [ValidateSet("Development", "Shipping")] [string] $Configuration = "Development",
    [string] $Project,
    [string] $Engine
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ue5-project.ps1")
. (Join-Path $PSScriptRoot "package-licenses.ps1")
if (-not $Project) { $Project = Get-Ue5Project }
if (-not $Engine) { $Engine = Get-Ue5Engine }

$projectDir = Split-Path $Project
$thirdPartyLicenses = Get-ThirdPartyLicenses $projectDir $Engine
$packaged = Join-Path $projectDir "Saved\Packaged"
$log = Join-Path $projectDir "Saved\package-$Version.log"
$sdkDir = Join-Path $projectDir "Releases\$Version\CodeModSdk"

# Bot: build_mod.ps1 takes an SDK with a Configuration file as complete, so the old one goes before anything can fail.
if (Test-Path $sdkDir) { Remove-Item -Recurse -Force $sdkDir }
# Bot: Archiving copies over the last package and keeps whatever this one doesn't replace (e.g. another configuration's exe).
$archivedPlatform = Join-Path $packaged "Windows"
if (Test-Path $archivedPlatform) { Remove-Item -Recurse -Force $archivedPlatform }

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
        "-ubtargs=-NoHotReloadFromIDE" -build -cook -stage -nodebuginfo -pak -archive "-archivedirectory=$packaged" "-createreleaseversion=$Version" -nop4 -utf8output -unattended *> $log
    if ($LASTEXITCODE -ne 0) { throw "packaging failed ($LASTEXITCODE); see $log" }
}
finally {
    if (Test-Path $modsAside) { Move-Item $modsAside $mods }
}

$projectName = [IO.Path]::GetFileNameWithoutExtension($Project)
$installedGame = Join-Path $packaged "Windows\$projectName"
New-Item -ItemType Directory -Force (Join-Path $installedGame "Mods") | Out-Null

$repoRoot = Split-Path $PSScriptRoot
Copy-Item (Join-Path $repoRoot "LICENSE"), (Join-Path $repoRoot "EXCEPTIONS.md"), (Join-Path $repoRoot "README.md") $archivedPlatform
Copy-ThirdPartyLicenses $thirdPartyLicenses (Join-Path $archivedPlatform "Licenses")

# Bot: Code mods (ue5-tools/code-mods/README.md): the symbol table and stand-in DLLs ship beside the exe, and the SDK
# that mods link against stays with the release metadata, for build_mod.ps1.
$exeName = if ($Configuration -eq "Development") { $projectName } else { "$projectName-Win64-$Configuration" }
$codeModsDir = Join-Path $installedGame "Binaries\Win64\$exeName.CodeMods"
$codeModTools = Join-Path $PSScriptRoot "code-mods"
$engineModules = Join-Path $sdkDir "EngineModules.tsv"
function Invoke-CodeModStep([string] $step, [scriptblock] $command) {
    $stepLog = Join-Path $projectDir "Saved\package-$Version-$step.log"
    & $command *> $stepLog
    if ($LASTEXITCODE -ne 0) { throw "$step failed ($LASTEXITCODE); see $stepLog" }
}
if (Test-Path $codeModsDir) { Remove-Item -Recurse -Force $codeModsDir }
# Bot: The table names what the engine's and project's modules export in a modular build, read from the editor DLLs.
Invoke-CodeModStep "editor" {
    & "$Engine\Engine\Build\BatchFiles\Build.bat" "${projectName}Editor" Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE
}
Invoke-CodeModStep "symbol-table" {
    python (Join-Path $codeModTools "write_symbol_table.py") --pdb (Join-Path $projectDir "Binaries\Win64\$exeName.pdb") --engine-dir "$Engine\Engine" `
        --exports-from "$Engine\Engine\Binaries\Win64" "$Engine\Engine\Plugins" (Join-Path $projectDir "Binaries") (Join-Path $projectDir "Plugins") `
        --out (Join-Path $codeModsDir "Symbols.tsv") --engine-modules-out $engineModules
}
Invoke-CodeModStep "stand-ins" {
    python (Join-Path $codeModTools "make_stand_ins.py") --table (Join-Path $codeModsDir "Symbols.tsv") --engine-modules $engineModules `
        --configuration $Configuration --out-dir $codeModsDir
}
. (Join-Path $codeModTools "sdk-drive.ps1")
Invoke-WithSdkDrive $sdkDir {
    param($sdkDrive)
    Invoke-CodeModStep "code-mod-sdk" {
        python (Join-Path $codeModTools "make_import_libs.py") --table (Join-Path $codeModsDir "Symbols.tsv") --engine-modules $engineModules `
            --configuration $Configuration --sdk-dir $sdkDrive
    }
}
Set-Content (Join-Path $sdkDir "Configuration") $Configuration
Write-Host "Packaged $Version to $packaged\Windows; release metadata and code-mod SDK in $projectDir\Releases\$Version"
