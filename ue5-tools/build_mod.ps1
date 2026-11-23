# Cooks a mod (a content-only plugin in <project>/Mods/<Mod>) as DLC against a framework release, and optionally
# installs it into a packaged game's Mods folder. -Generate first runs the mod's Tools/generate_content.py, then its
# Tools/generate_render_data.py if it has one, then builds the Mesh Partition sections of its World Partition room levels.
param(
    [Parameter(Mandatory)] [string] $Mod,
    [Parameter(Mandatory)] [string] $Release,
    [switch] $Generate,
    [string] $InstallTo,
    [string] $Project,
    [string] $Engine
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ue5-project.ps1")
if (-not $Project) { $Project = Get-Ue5Project }
if (-not $Engine) { $Engine = Get-Ue5Engine }

$projectDir = Split-Path $Project
$projectName = [IO.Path]::GetFileNameWithoutExtension($Project)
$modsDir = Join-Path $projectDir "Mods"
$modDir = Join-Path $modsDir $Mod
$descriptor = Join-Path $modDir "$Mod.uplugin"
if (-not (Test-Path $descriptor)) { throw "no mod at $descriptor" }
$logs = Join-Path $modDir "Saved"
New-Item -ItemType Directory -Force $logs | Out-Null

# Bot: Mods are off by default, so every editor run and the cook enable this one; the plugin manager enables the mods
# it depends on with it.
$enableMod = "-EnablePlugins=$Mod"

function Get-ModDependencies([string] $name, [System.Collections.Generic.HashSet[string]] $found) {
    $uplugin = Get-Content (Join-Path $modsDir "$name\$name.uplugin") -Raw | ConvertFrom-Json
    foreach ($dependency in @($uplugin.Plugins | ForEach-Object Name)) {
        if ((Test-Path (Join-Path $modsDir "$dependency\$dependency.uplugin")) -and $found.Add($dependency)) {
            Get-ModDependencies $dependency $found
        }
    }
}

$dependencies = [System.Collections.Generic.HashSet[string]]::new()
Get-ModDependencies $Mod $dependencies

# Bot: The project's own builds leave disabled mods' modules out, so a mod with code (or building on one) gets its
# modules built here before the editor loads them.
$modsWithCode = @(@($Mod) + @($dependencies) | Where-Object { Test-Path (Join-Path $modsDir "$_\Source") })
if ($modsWithCode) {
    $buildLog = Join-Path $logs "build.log"
    & "$Engine\Engine\Build\BatchFiles\Build.bat" "${projectName}Editor" Win64 Development "-Project=$Project" "-EnablePlugin=$Mod" `
        -WaitMutex *> $buildLog
    if ($LASTEXITCODE -ne 0) { throw "building $($modsWithCode -join ', ') failed ($LASTEXITCODE); see $buildLog" }
}

function Invoke-EditorPython([string] $script, [string] $log, [string] $rendering) {
    # Bot: The engine reads "\u" in a command-line path as an escape, so the script path goes with forward slashes.
    & "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project $enableMod -run=pythonscript "-script=$($script -replace '\\', '/')" `
        -unattended -nosplash $rendering -stdout *> $log
    # Bot: The editor's exit code also counts unrelated startup errors (e.g. a plugin's port held by an open editor).
    if (-not (Select-String -Path $log -Pattern "LogPythonScriptCommandlet: Display: Python script executed successfully" -Quiet)) {
        throw "$(Split-Path -Leaf $script) failed; see $log"
    }
}

if ($Generate) {
    Invoke-EditorPython (Join-Path $modDir "Tools\generate_content.py") (Join-Path $logs "generate.log") "-nullrhi"

    # Bot: Some render data (e.g. a Water body's water info mesh) only builds when the editor can render, which
    # generate_content.py can't (rebuilding static meshes with a live RHI crashes the commandlet), so it's a second pass.
    $renderScript = Join-Path $modDir "Tools\generate_render_data.py"
    if (Test-Path $renderScript) {
        Invoke-EditorPython $renderScript (Join-Path $logs "generate_render_data.log") "-AllowCommandletRendering"
    }

    # Bot: A Mesh Terrain draws from sections the Mesh Partition builder bakes into its World Partition level, whose
    # actors live in __ExternalActors__ beside the level's path; the builder skips levels without one.
    $content = Join-Path $modDir "Content"
    $levelsDir = Join-Path $content "FFX\Levels"
    $partitioned = @(Get-ChildItem -Recurse -File $levelsDir -Filter *.umap -ErrorAction SilentlyContinue | Where-Object {
        $relative = $_.FullName.Substring($content.Length + 1) -replace '\.umap$', ''
        Test-Path (Join-Path $content "__ExternalActors__\$relative")
    })
    foreach ($level in $partitioned) {
        $package = "/$Mod/" + ($level.FullName.Substring($content.Length + 1) -replace '\.umap$', '' -replace '\\', '/')
        $builderLog = Join-Path $logs "mesh_partition_$($level.BaseName).log"
        & "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project $package $enableMod -run=WorldPartitionBuilderCommandlet `
            -Builder=WorldPartitionMeshPartitionBuilder -SCCProvider=None -AllowCommandletRendering -unattended -nosplash -stdout *> $builderLog
        if (-not (Select-String -Path $builderLog -Pattern "LogInit: Display: Success - 0 error\(s\)" -Quiet)) {
            throw "Mesh Partition build of $package failed; see $builderLog"
        }
    }
}

$log = Join-Path $logs "cook-$Release.log"

# Bot: Mods this one builds on ship their own content, so the cook treats their packages as already released instead
# of copying them into this mod's pak. The list file lives in TEMP because its path can't hold spaces.
$cookerOptions = @($enableMod)
if ($dependencies.Count) {
    $dependencyAssets = Join-Path $env:TEMP "ffx-mod-$Mod-dependency-assets.txt"
    @($dependencies | ForEach-Object { Get-ChildItem -Recurse -File (Join-Path $modsDir "$_\Content") -Include *.uasset, *.umap } |
        ForEach-Object FullName) | Set-Content $dependencyAssets
    $cookerOptions += "-ExtraReleaseVersionAssets=$dependencyAssets"
    Write-Host "Building on: $($dependencies -join ', ')"
}

& "$Engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -platform=Win64 -clientconfig=Development `
    -cook -stage -pak "-DLCName=$descriptor" "-BasedOnReleaseVersion=$Release" -DLCIncludeEngineContent `
    "-additionalcookeroptions=$($cookerOptions -join ' ')" -nocompileeditor -skipbuild -nop4 -utf8output -unattended *> $log
if ($LASTEXITCODE -ne 0) { throw "mod cook failed ($LASTEXITCODE); see $log" }

$staged = Join-Path $modDir "Saved\StagedBuilds\Windows\$projectName\Mods\$Mod"
if (-not (Test-Path $staged)) { throw "no staged mod at $staged; see $log" }

# Bot: Off by default is for the project's Mods folder; in the packaged game an installed mod mounts, and the player's
# loadorder decides whether it applies.
$stagedDescriptor = Join-Path $staged "$Mod.uplugin"
$stagedText = Get-Content $stagedDescriptor -Raw
$enabledText = $stagedText -replace '("EnabledByDefault"\s*:\s*)false', '${1}true'
if ($enabledText -eq $stagedText) { throw "$stagedDescriptor has no `"EnabledByDefault`": false to turn on" }
Set-Content $stagedDescriptor $enabledText -NoNewline
Write-Host "Staged $Mod for release $Release at $staged"

if ($InstallTo) {
    $target = Join-Path $InstallTo "$projectName\Mods\$Mod"
    if (Test-Path $target) { Remove-Item -Recurse -Force $target }
    New-Item -ItemType Directory -Force $target | Out-Null
    Copy-Item -Recurse (Join-Path $staged "*") $target
    Write-Host "Installed $Mod to $target; list it in $InstallTo\$projectName\Mods\loadorder to enable it"
}
