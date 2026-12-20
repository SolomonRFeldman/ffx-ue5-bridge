# Bot: The UE5 project the framework is built from and the engine that builds it: the ones the harness opens.
. (Join-Path $PSScriptRoot "..\local-settings.ps1")

function Get-Ue5Project { return Get-LocalSetting "ue5_project" "add it, or pass -Project" }

# Bot: ue5_editor is <engine>\Engine\Binaries\Win64\UnrealEditor.exe.
function Get-Ue5Engine { return (Get-Item (Get-LocalSetting "ue5_editor" "add it, or pass -Engine")).Directory.Parent.Parent.Parent.FullName }
