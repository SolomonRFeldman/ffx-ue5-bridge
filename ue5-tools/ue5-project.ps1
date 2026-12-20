# Bot: This checkout's UE5 project, and the engine that builds it: the one the harness runs.
. (Join-Path $PSScriptRoot "..\local-settings.ps1")

function Get-Ue5Project { return (Resolve-Path (Join-Path $PSScriptRoot "..\ue5\FinalFantasyX.uproject")).Path }

# Bot: ue5_editor is <engine>\Engine\Binaries\Win64\UnrealEditor.exe.
function Get-Ue5Engine { return (Get-Item (Get-LocalSetting "ue5_editor" "add it, or pass -Engine")).Directory.Parent.Parent.Parent.FullName }
