#Requires -Version 7
# Builds ffx-game-harness into bin\Release\net10.0-windows while its daemon and MCP servers run from there.
#
# Usage: .\build.ps1
#
# Bot: It targets .NET 11; the folder keeps its net10.0 name, which every session's .mcp.json and the running daemon use.
#
# Bot: Windows lets a running exe or loaded dll be renamed but not overwritten, so the build goes to obj\staging and each
# changed file is swapped in, the one it replaces moved to .retired (emptied by the next build once nothing holds it).
# build-id is written last: the daemon restarts onto the new build when it sees it change and no call runs.

$ErrorActionPreference = "Stop"

$harnessDir = $PSScriptRoot
$project    = Join-Path $harnessDir "FfxGameHarness.csproj"
$staging    = Join-Path $harnessDir "obj\staging"
$output     = Join-Path $harnessDir "bin\Release\net10.0-windows"
$retired    = Join-Path $output ".retired"

Write-Host "=== Building ffx-game-harness ===" -ForegroundColor Cyan
if (Test-Path $staging) { Remove-Item $staging -Recurse -Force }
dotnet build $project -c Release -o $staging --nologo -v quiet
if ($LASTEXITCODE -ne 0) { throw "ffx-game-harness build failed" }

New-Item -ItemType Directory -Force $output, $retired | Out-Null
Get-ChildItem $retired -File -Recurse | ForEach-Object {
    try { Remove-Item $_.FullName -Force } catch { }
}

function Get-Hash($path) { (Get-FileHash $path -Algorithm SHA256).Hash }

$swapped = 0
$fingerprint = [System.Text.StringBuilder]::new()
foreach ($file in Get-ChildItem $staging -File -Recurse | Sort-Object FullName) {
    $relative = [System.IO.Path]::GetRelativePath($staging, $file.FullName)
    $hash     = Get-Hash $file.FullName
    [void]$fingerprint.Append("$relative $hash`n")

    $target = Join-Path $output $relative
    if ((Test-Path $target) -and (Get-Hash $target) -eq $hash) { continue }

    New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
    if (Test-Path $target) {
        $aside = Join-Path $retired ("{0}.{1}" -f ($relative -replace '[\\/]', '_'), [guid]::NewGuid().ToString("N"))
        Move-Item $target $aside
    }
    Copy-Item $file.FullName $target
    $swapped++
}

$sha     = [System.Security.Cryptography.SHA256]::Create()
$buildId = ([System.BitConverter]::ToString($sha.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($fingerprint.ToString()))) -replace '-', '').Substring(0, 16).ToLowerInvariant()
$idFile  = Join-Path $output "build-id"
Set-Content -Path "$idFile.new" -Value $buildId -NoNewline
Move-Item "$idFile.new" $idFile -Force

Write-Host "  build $buildId, $swapped file(s) swapped in" -ForegroundColor Green
Write-Host "  The daemon restarts onto it once no call runs; open MCP sessions follow its tools by themselves."
Write-Host "  A change under Mcp\ or Protocol\ reaches a session only after /mcp reconnect."
