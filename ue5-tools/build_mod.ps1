#Requires -Version 7.4
# Bot: Builds a mod (a plugin in <project>/Mods/<Mod>) for a framework release: its C++, if it has any, linked against
# the release's code-mod SDK, and its content cooked as DLC. The result is a Fahrenheit mod, a folder and its zip in the
# mod's Saved/Fahrenheit: the plugin, a manifest made from its .uplugin, and whatever the mod's Fahrenheit folder holds (a
# C# half, efl, a manifest of its own). -InstallTo names a Fahrenheit folder to install it into. -Generate first runs the
# mod's Tools/generate_content.py, then its Tools/generate_render_data.py if it has one, then builds the Mesh Partition
# sections of its World Partition room levels.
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
$mods = $InstallTo ? (Join-Path $InstallTo "mods") : $null
if ($mods -and -not (Test-Path $mods)) { throw "$InstallTo isn't a Fahrenheit folder: it has no mods folder" }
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

$plugin = Get-Content $descriptor -Raw | ConvertFrom-Json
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
$gameModules = @($plugin.Modules | Where-Object { $_ -and $_.Type -notin $editorOnlyModuleTypes })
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

function Invoke-EditorPython([string] $script, [string] $log) {
    # Bot: The engine reads "\u" in a command-line path as an escape, so the script path goes with forward slashes.
    & "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project $enableMod -run=pythonscript "-script=$($script -replace '\\', '/')" `
        -unattended -nosplash -AllowCommandletRendering -stdout *> $log
    # Bot: The editor's exit code also counts unrelated startup errors (e.g. a plugin's port held by an open editor).
    if (-not (Select-String -Path $log -Pattern "LogPythonScriptCommandlet: Display: Python script executed successfully" -Quiet)) {
        throw "$(Split-Path -Leaf $script) failed; see $log"
    }
}

if ($Generate) {
    Invoke-EditorPython (Join-Path $modDir "Tools\generate_content.py") (Join-Path $logs "generate.log")

    # Bot: For render data that builds from the saved content, such as a Water body's water info mesh.
    $renderScript = Join-Path $modDir "Tools\generate_render_data.py"
    if (Test-Path $renderScript) {
        Invoke-EditorPython $renderScript (Join-Path $logs "generate_render_data.log")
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

# Bot: Off by default is for the project's Mods folder; the packaged game loads only the plugins of the mods Fahrenheit's
# load order lists, and those are on.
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
    & (Get-Ue5Python $Engine) (Join-Path $PSScriptRoot "code-mods\hide_game_imports.py") `
        --game-dlls (Join-Path $sdkDir "GameDlls.txt") @($builtDlls | ForEach-Object { Join-Path $stagedBinaries $_ })
    if ($LASTEXITCODE -ne 0) { throw "hiding $Mod's links into the game from Windows failed ($LASTEXITCODE)" }
}

$output = Join-Path $modDir "Saved\Fahrenheit"
$built = Join-Path $output $Mod
if (Test-Path $output) { Remove-Item -Recurse -Force $output }
New-Item -ItemType Directory -Force $built | Out-Null
Copy-Item -Recurse (Join-Path $staged "*") $built

# Bot: The cooked pak names its files, such as the asset registry that lists the mod's content, by the project's Mods
# folder. The game looks for them beside the .uplugin, wherever Fahrenheit is, and for a registry only in paks. So they are
# packed again by their place in the mod, into a pak the game mounts at the mod's folder (InstalledModPlugins.cpp). Assets
# are in the .ucas, which is read by package name.
$unpacked = Join-Path $output "unpacked"
function Invoke-UnrealPak([string] $pak, [string[]] $arguments) {
    $pakLog = Join-Path $logs "pak-$([IO.Path]::GetFileNameWithoutExtension($pak)).log"
    & "$Engine\Engine\Binaries\Win64\UnrealPak.exe" $pak @arguments *> $pakLog
    if ($LASTEXITCODE -ne 0) { throw "UnrealPak failed on $pak ($LASTEXITCODE); see $pakLog" }
}
foreach ($pak in Get-ChildItem -Recurse -File (Join-Path $built "Content\Paks") -Filter *.pak) {
    Invoke-UnrealPak $pak.FullName "-Extract", $unpacked
}
$pluginFiles = Join-Path $unpacked "$projectName\Mods\$Mod"
# Bot: A pak's paths start at its files' deepest common folder, which this file makes the mod's own.
if (-not (Test-Path (Join-Path $pluginFiles "AssetRegistry.bin"))) { throw "the cook made no asset registry for $Mod; see $log" }
$fileList = Join-Path $unpacked "files.txt"
Get-ChildItem -Recurse -File $pluginFiles | ForEach-Object {
    "`"$($_.FullName)`" `"../../../$([IO.Path]::GetRelativePath($pluginFiles, $_.FullName) -replace '\\', '/')`""
} | Set-Content $fileList
Invoke-UnrealPak (Join-Path $built "Content\Paks\$Mod.pak") "-Create=$fileList", "-compress"
Remove-Item -Recurse -Force $unpacked

$requiredMods = @($plugin.Plugins | Where-Object {
    $_.Enabled -and -not $_.Optional -and $dependencies.Contains($_.Name) -and
    (-not $_.TargetAllowList -or "Game" -in $_.TargetAllowList) -and "Game" -notin $_.TargetDenyList
} | ForEach-Object Name)
$manifestPath = Join-Path $built "$Mod.manifest.json"
[ordered]@{
    Id           = $Mod
    Name         = $plugin.FriendlyName ? $plugin.FriendlyName : $Mod
    Desc         = "$($plugin.Description)"
    Authors      = "$($plugin.CreatedBy)"
    Version      = "$($plugin.VersionName)"
    Link         = "$($plugin.CreatedByURL)"
    Dependencies = $requiredMods
    Flags        = "NONE"
} | ConvertTo-Json | Set-Content $manifestPath

$fahrenheitHalf = Join-Path $modDir "Fahrenheit"
if (Test-Path $fahrenheitHalf) { Copy-Item -Recurse -Force (Join-Path $fahrenheitHalf "*") $built }
$manifest = Get-Content $manifestPath -Raw | ConvertFrom-Json
if ($manifest.Id -cne $Mod) { throw "the Id in $fahrenheitHalf\$Mod.manifest.json is '$($manifest.Id)'; Fahrenheit needs it to be $Mod" }

$zip = Join-Path $output "$Mod-$($manifest.Version).zip"
[IO.Compression.ZipFile]::CreateFromDirectory($built, $zip, [IO.Compression.CompressionLevel]::Optimal, $true)
Write-Host "Built $Mod for release ${Release}: $zip"

if ($InstallTo) {
    $target = Join-Path $mods $Mod
    if (Test-Path $target) { Remove-Item -Recurse -Force $target }
    Copy-Item -Recurse $built $target
    Write-Host "Installed $Mod to $target; enable it in Fahrenheit's launcher"
}
