# Bot: Builds ue5/Content, which git ignores, from ue5/ContentSource and the generators in ue5-tools/content. Needs the editor
# target built and the editor closed. With -IfChanged it does nothing when Content was last built from the same inputs
# and engine.
param([switch] $IfChanged)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ue5-project.ps1")
$project = Get-Ue5Project
$ue5 = Split-Path $project
$content = Join-Path $ue5 "Content"
$stamp = Join-Path $content ".generated-from"

function Get-InputsHash {
    $inputs = @(Get-ChildItem -LiteralPath (Join-Path $ue5 "ContentSource") -Recurse -File) +
              @(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot "content") -File -Filter *.py) +
              @(Get-Item -LiteralPath $PSCommandPath)
    $engine = (Get-Content -LiteralPath $project -Raw | ConvertFrom-Json).EngineAssociation
    $lines = @("engine=$engine") + @($inputs | ForEach-Object { "$([IO.Path]::GetRelativePath($ue5, $_.FullName))=$((Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash)" } | Sort-Object)
    $bytes = [Text.Encoding]::UTF8.GetBytes($lines -join "`n")
    return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
}

$inputsHash = Get-InputsHash
if ($IfChanged -and (Test-Path -LiteralPath $stamp) -and (Get-Content -LiteralPath $stamp -Raw).Trim() -eq $inputsHash) {
    Write-Host "the content is up to date"
    return
}

$editor = Join-Path (Get-Ue5Engine) "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$script = (Join-Path $PSScriptRoot "content\generate_content.py") -replace '\\', '/'
$log = Join-Path $ue5 "Saved\Logs\GenerateContent.log"
if (Test-Path -LiteralPath $stamp) { Remove-Item -LiteralPath $stamp }
& $editor $project -run=pythonscript "-script=$script" -unattended -nosplash -AllowCommandletRendering "-abslog=$log" *> $null
# Bot: The editor's exit code counts every error it logs, such as a class default looking for an asset not made yet.
$done = Select-String -LiteralPath $log -Pattern "FFXCONTENT done, (\d+) of (\d+) failed" | Select-Object -Last 1
if (-not $done -or $done.Matches[0].Groups[1].Value -ne "0") { throw "generating the content failed; see $log" }
$uncompiled = Select-String -LiteralPath $log -Pattern "LogBlueprint: Error: (.*)" | Select-Object -First 1
if ($uncompiled) { throw "a generated Blueprint doesn't compile: $($uncompiled.Matches[0].Groups[1].Value)" }
Set-Content -LiteralPath $stamp -Value $inputsHash -NoNewline
Write-Host "generated the content: $($done.Matches[0].Groups[2].Value) steps"
