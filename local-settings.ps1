# Bot: This machine's settings, ffx-game-harness/harness.local.json, which the harness reads too. Untracked, so it lives
# only in the main checkout, never in a worktree.
function Get-LocalSettingsFile {
    # Bot: Git prints paths in UTF-8, which PowerShell reads in the console's encoding.
    $encoding = [Console]::OutputEncoding
    try {
        [Console]::OutputEncoding = [Text.Encoding]::UTF8
        $gitDir = git -C $PSScriptRoot rev-parse --path-format=absolute --git-common-dir
    }
    finally { [Console]::OutputEncoding = $encoding }
    if (-not $gitDir) { throw "$PSScriptRoot isn't a git checkout" }
    return Join-Path (Split-Path $gitDir) "ffx-game-harness\harness.local.json"
}

function Find-LocalSetting([string] $name) {
    $file = Get-LocalSettingsFile
    if (Test-Path -LiteralPath $file) { return (Get-Content -LiteralPath $file -Raw | ConvertFrom-Json).$name }
}

function Get-LocalSetting([string] $name, [string] $fix) {
    return (Find-LocalSetting $name) ?? $(throw "no $name in $(Get-LocalSettingsFile); $fix")
}
