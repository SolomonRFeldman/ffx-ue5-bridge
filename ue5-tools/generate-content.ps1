# Bot: Builds ue5/Content, which git ignores, from the repo's text and scripts (ue5-tools/content). Needs the editor
# target built and the editor closed.
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ue5-project.ps1")
$project = Get-Ue5Project
$editor = Join-Path (Get-Ue5Engine) "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$script = (Join-Path $PSScriptRoot "content\generate_content.py") -replace '\\', '/'
$log = Join-Path (Split-Path $project) "Saved\Logs\GenerateContent.log"
& $editor $project -run=pythonscript "-script=$script" -unattended -nosplash -nullrhi "-abslog=$log" *> $null
# Bot: The editor's exit code counts every error it logs, such as a class default looking for an asset not made yet.
$done = Select-String -LiteralPath $log -Pattern "FFXCONTENT done, (\d+) of (\d+) failed" | Select-Object -Last 1
if (-not $done -or $done.Matches[0].Groups[1].Value -ne "0") { throw "generating the content failed; see $log" }
Write-Host "generated the content: $($done.Matches[0].Groups[2].Value) steps"
