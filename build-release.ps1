#Requires -Version 7.4
# Bot: Builds what a player downloads, the Fahrenheit mod with the packaged UE5 game and INSTALL.md inside its folder,
# into release\FFX-UE5-Bridge-<version>.zip. The version is the mod's, in ffx\ffx-ue5.csproj. Needs the editor closed.
#
# Usage: .\build-release.ps1

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ue5-tools\ue5-project.ps1")

$version  = "$(([xml](Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot "ffx\ffx-ue5.csproj"))).Project.PropertyGroup.Version)".Trim()
$project  = Get-Ue5Project
$ue5      = Split-Path $project
$name     = "FFX-UE5-Bridge-$version"
$releases = Join-Path $PSScriptRoot "release"
$release  = Join-Path $releases $name
$zip      = "$release.zip"

function Invoke-Step([string] $what, [scriptblock] $step) {
    Write-Host "=== $what ===" -ForegroundColor Cyan
    $global:LASTEXITCODE = 0
    & $step
    if ($LASTEXITCODE -ne 0) { throw "$what failed ($LASTEXITCODE)" }
}

Remove-Item -LiteralPath $release, $zip -Recurse -Force -ErrorAction Ignore

Invoke-Step "Fahrenheit mod" { & (Join-Path $PSScriptRoot "ffx\build.ps1") -Clean }
Invoke-Step "UE5 plugins" { & (Join-Path $PSScriptRoot "ue5-tools\install-plugins.ps1") }
Invoke-Step "UE5 editor" {
    & "$(Get-Ue5Engine)\Engine\Build\BatchFiles\Build.bat" FFXUE5BridgeEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
}
Invoke-Step "UE5 content" { & (Join-Path $PSScriptRoot "ue5-tools\generate-content.ps1") -IfChanged }
Invoke-Step "UE5 game" { & (Join-Path $PSScriptRoot "ue5-tools\package.ps1") -Version $version -Configuration Shipping }

Write-Host "=== $name.zip ===" -ForegroundColor Cyan
$mod = New-Item -ItemType Directory -Force (Join-Path $release "ffx-ue5")
Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot "ffx\bin") -File |
    Where-Object { $_.Name -like "ffx-ue5.*" -or $_.Name -in "LICENSE", "EXCEPTIONS.md" } | Copy-Item -Destination $mod
Copy-Item (Join-Path $ue5 "Saved\Packaged\Windows\*") $mod -Recurse -Exclude "Manifest_*.txt"
Copy-Item -LiteralPath (Join-Path $PSScriptRoot "INSTALL.md"), (Join-Path $PSScriptRoot "README.md") $mod

[IO.Compression.ZipFile]::CreateFromDirectory($release, $zip)

# Bot: Players' crash dumps can only be read with the PDB of the very build they ran, which the next build overwrites.
Copy-Item -LiteralPath (Join-Path $ue5 "Binaries\Win64\FFXUE5Bridge-Win64-Shipping.pdb") (Join-Path $releases "$name.pdb")

Write-Host "$zip, $([Math]::Round((Get-Item -LiteralPath $zip).Length / 1MB)) MB" -ForegroundColor Green
Write-Host "SHA-256 $((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash)"
