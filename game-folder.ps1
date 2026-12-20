#Requires -Version 7.4
# Bot: Outputs the FINAL FANTASY X/X-2 HD Remaster folder, the one of FFX.exe, where Fahrenheit and the mod run: game_folder
# in the local settings if it's there, for an install Steam doesn't know, else the one Steam installed.

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "local-settings.ps1")

$steamAppId = "359870"

function Test-GameFolder([string] $folder) { Test-Path -LiteralPath (Join-Path $folder "FFX.exe") }

# Bot: Steam's .vdf and .acf files hold one "key"<tabs>"value" pair per line, backslashes doubled.
function Get-SteamValues([string] $file, [string] $key) {
    if (-not (Test-Path -LiteralPath $file)) { return }
    Select-String -LiteralPath $file -Pattern "^\s*`"$key`"\s+`"(.*)`"" |
        ForEach-Object { $_.Matches[0].Groups[1].Value.Replace("\\", "\") }
}

function Find-SteamGameFolder {
    $steam = (Get-ItemProperty "HKCU:\Software\Valve\Steam" -ErrorAction Ignore).SteamPath ??
             (Get-ItemProperty "HKLM:\SOFTWARE\WOW6432Node\Valve\Steam" -ErrorAction Ignore).InstallPath
    if (-not $steam) { return }

    $libraries = @($steam) + @(Get-SteamValues (Join-Path $steam "steamapps\libraryfolders.vdf") "path")
    foreach ($library in $libraries) {
        foreach ($name in Get-SteamValues (Join-Path $library "steamapps\appmanifest_$steamAppId.acf") "installdir") {
            $folder = Join-Path $library "steamapps\common\$name"
            if (Test-GameFolder $folder) { return (Get-Item -LiteralPath $folder).FullName }
        }
    }
}

if ($folder = Find-LocalSetting "game_folder") {
    if (-not (Test-GameFolder $folder)) { throw "no FFX.exe in $folder, the game_folder in $(Get-LocalSettingsFile)" }
    return (Get-Item -LiteralPath $folder).FullName
}
$folder = Find-SteamGameFolder
if (-not $folder) { throw "Steam has no FINAL FANTASY X/X-2 HD Remaster installed; install it, or set game_folder to the folder of FFX.exe in $(Get-LocalSettingsFile)" }
return $folder
