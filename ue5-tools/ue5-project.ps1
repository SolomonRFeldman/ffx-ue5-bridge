# Bot: The UE5 project the framework is built from and the engine that builds it: the ones the harness opens
# (ffx-game-harness/harness.local.json).
function Get-HarnessSetting([string] $name) {
    # Bot: The config is machine-local and untracked, so it lives only in the main checkout, never in a worktree.
    $mainCheckout = Split-Path (git -C $PSScriptRoot rev-parse --path-format=absolute --git-common-dir)
    $config = Join-Path $mainCheckout "ffx-game-harness\harness.local.json"
    if (-not (Test-Path $config)) { throw "no $config; pass the setting as a parameter" }
    $value = (Get-Content $config -Raw | ConvertFrom-Json).$name
    if (-not $value) { throw "$config has no $name; pass it as a parameter" }
    return $value
}

function Get-Ue5Project { return Get-HarnessSetting "ue5_project" }

# Bot: ue5_editor is <engine>\Engine\Binaries\Win64\UnrealEditor.exe.
function Get-Ue5Engine { return (Get-Item (Get-HarnessSetting "ue5_editor")).Directory.Parent.Parent.Parent.FullName }
