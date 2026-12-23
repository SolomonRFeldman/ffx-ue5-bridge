# Bot: Builds a mod (a plugin in <project>/Mods/<Mod>) for a framework release: its C++, if it has any, linked against
# the release's code-mod SDK, and its content cooked as DLC; and optionally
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
# Bot: package.ps1 writes Configuration last, so a release without it didn't finish packaging.
$sdkDir = Join-Path $projectDir "Releases\$Release\CodeModSdk"
if (-not (Test-Path (Join-Path $sdkDir "Configuration"))) { throw "release $Release isn't packaged; run package.ps1 -Version $Release" }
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

# Bot: The project's own builds leave disabled mods' modules out, so the mod's and its dependencies' are built here before
# the editor loads them. A mod without code needs it too: the editor turns on the mod it was last built for, whose content
# would be packed into this one.
$buildLog = Join-Path $logs "build.log"
& "$Engine\Engine\Build\BatchFiles\Build.bat" "${projectName}Editor" Win64 Development "-Project=$Project" "-EnablePlugin=$Mod" `
    -WaitMutex -NoHotReloadFromIDE *> $buildLog
if ($LASTEXITCODE -ne 0) { throw "building the editor for $Mod failed ($LASTEXITCODE); see $buildLog" }
$modsWithCode = @(@($Mod) + @($dependencies) | Where-Object { Test-Path (Join-Path $modsDir "$_\Source") })

# Bot: The game DLLs: the game target linked modularly, against the release's SDK (ue5-tools/code-mods/README.md).
$editorOnlyModuleTypes = "Editor", "EditorNoCommandlet", "EditorAndProgram", "UncookedOnly", "Program"
$gameModules = @((Get-Content $descriptor -Raw | ConvertFrom-Json).Modules | Where-Object { $_ -and $_.Type -notin $editorOnlyModuleTypes })
if ($gameModules) {
    $gameConfiguration = (Get-Content (Join-Path $sdkDir "Configuration") -Raw).Trim()
    # Bot: A Shipping game builds no developer tools.
    if ($gameConfiguration -eq "Shipping") { $gameModules = @($gameModules | Where-Object { $_.Type -notin "Developer", "DeveloperTool" }) }
}
$hasGameCode = $gameModules.Count -gt 0
if ($hasGameCode) {
    $gameBuildLog = Join-Path $logs "build-game-$Release.log"
    . (Join-Path $PSScriptRoot "code-mods\sdk-drive.ps1")
    Invoke-WithSdkDrive $sdkDir {
        param($sdkDrive)
        # Bot: The linker looks for UBT's engine import libraries, which the Launcher engine lacks, under each LIB folder too.
        $callersLib = $env:LIB
        $env:LIB = Join-Path $sdkDrive "Source"
        try {
            & "$Engine\Engine\Build\BatchFiles\Build.bat" "${projectName}Mods" Win64 $gameConfiguration "-Project=$Project" `
                @($modsWithCode | ForEach-Object { "-BuildPlugin=$_" }) -WaitMutex -NoHotReloadFromIDE *> $gameBuildLog
            if ($LASTEXITCODE -ne 0) { throw "building $Mod for release $Release failed ($LASTEXITCODE); see $gameBuildLog" }
        }
        finally { $env:LIB = $callersLib }
    }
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
    Write-Host "Building on: $($dependencies -join ', ')"
    # Bot: A mod of C++ alone may have no Content folder, and the cooker fails on an empty list.
    $releasedAssets = @($dependencies | ForEach-Object { Join-Path $modsDir "$_\Content" } | Where-Object { Test-Path $_ } |
        ForEach-Object { Get-ChildItem -Recurse -File $_ -Include *.uasset, *.umap } | ForEach-Object FullName)
    if ($releasedAssets) {
        $dependencyAssets = Join-Path $env:TEMP "ffx-mod-$Mod-dependency-assets.txt"
        Set-Content $dependencyAssets $releasedAssets
        $cookerOptions += "-ExtraReleaseVersionAssets=$dependencyAssets"
    }
}

& "$Engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -platform=Win64 -clientconfig=Development `
    -cook -stage -pak "-DLCName=$descriptor" "-BasedOnReleaseVersion=$Release" -DLCIncludeEngineContent `
    "-additionalcookeroptions=$($cookerOptions -join ' ')" -nocompileeditor -skipbuild -nop4 -utf8output -unattended *> $log
if ($LASTEXITCODE -ne 0) { throw "mod cook failed ($LASTEXITCODE); see $log" }

$staged = Join-Path $modDir "Saved\StagedBuilds\Windows\$projectName\Mods\$Mod"
if (-not (Test-Path $staged)) { throw "no staged mod at $staged; see $log" }

# Bot: Off by default is for the project's Mods folder; in the packaged game an installed mod's plugin is on, and the
# player's loadorder decides whether its C++ runs and its content applies.
$stagedDescriptor = Join-Path $staged "$Mod.uplugin"
$stagedText = Get-Content $stagedDescriptor -Raw
$enabledText = $stagedText -replace '("EnabledByDefault"\s*:\s*)false', '${1}true'
if ($enabledText -eq $stagedText) { throw "$stagedDescriptor has no `"EnabledByDefault`": false to turn on" }
Set-Content $stagedDescriptor $enabledText -NoNewline

if ($hasGameCode) {
    # Bot: UBT's module manifest beside the DLLs lists the ones the game build made, which are the ones the game loads.
    $modBinaries = Join-Path $modDir "Binaries\Win64"
    $manifestName = if ($gameConfiguration -eq "Development") { "UnrealGame.modules" } else { "UnrealGame-Win64-$gameConfiguration.modules" }
    $builtDlls = @((Get-Content (Join-Path $modBinaries $manifestName) -Raw | ConvertFrom-Json).Modules.PSObject.Properties.Value)
    $stagedBinaries = Join-Path $staged "Binaries\Win64"
    New-Item -ItemType Directory -Force $stagedBinaries | Out-Null
    foreach ($dll in $builtDlls) { Copy-Item (Join-Path $modBinaries $dll) $stagedBinaries }

    # Bot: Only the staged copies are edited, so the linker's own outputs stay as UBT left them.
    & "$Engine\Engine\Binaries\ThirdParty\Python3\Win64\python.exe" (Join-Path $PSScriptRoot "code-mods\hide_game_imports.py") `
        --game-dlls (Join-Path $sdkDir "GameDlls.txt") @($builtDlls | ForEach-Object { Join-Path $stagedBinaries $_ })
    if ($LASTEXITCODE -ne 0) { throw "hiding $Mod's links into the game from Windows failed ($LASTEXITCODE)" }
}
Write-Host "Staged $Mod for release $Release at $staged"

if ($InstallTo) {
    $target = Join-Path $InstallTo "$projectName\Mods\$Mod"
    if (Test-Path $target) { Remove-Item -Recurse -Force $target }
    New-Item -ItemType Directory -Force $target | Out-Null
    Copy-Item -Recurse (Join-Path $staged "*") $target
    Write-Host "Installed $Mod to $target; list it in $InstallTo\$projectName\Mods\loadorder to turn on its C++ and content"
}
