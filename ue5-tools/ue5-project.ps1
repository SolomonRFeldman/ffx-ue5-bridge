# Bot: This checkout's UE5 project, and the engine that builds and runs it, for the scripts and the harness alike.

function Get-Ue5Project { return (Resolve-Path (Join-Path $PSScriptRoot "..\ue5\FFXUE5Bridge.uproject")).Path }

# Bot: The Epic Games Launcher's list of what it installed. The registry's engine list isn't one: it can lack an engine.
function Find-LauncherEngine([string] $version) {
    $list = Join-Path $env:ProgramData "Epic\UnrealEngineLauncher\LauncherInstalled.dat"
    if (-not (Test-Path -LiteralPath $list)) { return }
    return (Get-Content -LiteralPath $list -Raw | ConvertFrom-Json).InstallationList |
        Where-Object AppName -EQ "UE_$version" | Select-Object -First 1 -ExpandProperty InstallLocation
}

# Bot: Where Unreal lists the engines the launcher didn't install, such as source builds.
function Find-RegisteredEngine([string] $id) {
    return (Get-Item "HKCU:\Software\Epic Games\Unreal Engine\Builds" -ErrorAction Ignore)?.GetValue($id)
}

# Bot: The engine a .uproject names: a version for the launcher's, an id for a registered one.
function Get-Ue5Engine([string] $project = (Get-Ue5Project)) {
    $association = (Get-Content -LiteralPath $project -Raw | ConvertFrom-Json).EngineAssociation
    $engine = (Find-LauncherEngine $association) ?? (Find-RegisteredEngine $association)
    if (-not $engine -or -not (Test-Path -LiteralPath (Join-Path $engine "Engine\Binaries\Win64\UnrealEditor.exe"))) {
        throw "Unreal Engine $association isn't installed; install it from the Epic Games Launcher"
    }
    return (Get-Item -LiteralPath $engine).FullName
}

# Bot: The Python an engine ships, in a folder named for its version.
function Get-Ue5Python([string] $engine) {
    $python = Get-Item (Join-Path $engine "Engine\Binaries\ThirdParty\Python3\*\Win64\python.exe") | Select-Object -First 1
    if (-not $python) { throw "$engine has no Python in Engine\Binaries\ThirdParty\Python3" }
    return $python.FullName
}
