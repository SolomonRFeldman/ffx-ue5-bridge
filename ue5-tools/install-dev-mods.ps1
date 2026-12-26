#Requires -Version 7.4
# Bot: Puts the Fahrenheit half of each mod in this checkout's ue5/Mods/loadorder that has one in the Fahrenheit folder, so
# FFX runs it while the editor runs the UE5 half from source. Takes out those another checkout, or an earlier load order,
# put there. A mod someone installed there themselves is never replaced. install-fahrenheit.ps1 runs this.
#
# Usage: .\ue5-tools\install-dev-mods.ps1 -Fahrenheit <folder>

param([Parameter(Mandatory)] [string] $Fahrenheit)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "fahrenheit-half.ps1")

$installed = Join-Path $Fahrenheit "mods"
$sources   = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\ue5\Mods"))
$devOrder  = Join-Path $sources "loadorder"
$marker    = ".dev-copy"

$mods = @(if (Test-Path $devOrder) {
    Get-Content $devOrder | ForEach-Object Trim | Where-Object { $_ -and (Test-Path (Join-Path $sources "$_\Fahrenheit")) }
})
foreach ($mod in $mods) {
    $target = Join-Path $installed $mod
    if ((Test-Path $target) -and -not (Test-Path (Join-Path $target $marker))) {
        throw "$target is a copy of $mod that was installed there; remove it to run the one in $sources"
    }
}

$copies = @(Get-ChildItem -Directory $installed | Where-Object { Test-Path (Join-Path $_.FullName $marker) })
if (-not $mods -and -not $copies) { return }

# Bot: Built aside first, so a mod that doesn't build leaves everything as it was.
$incoming = Join-Path $Fahrenheit "dev-mods.incoming"
if (Test-Path $incoming) { Remove-Item -Recurse -Force $incoming }
foreach ($mod in $mods) {
    $built = New-Item -ItemType Directory (Join-Path $incoming $mod)
    Set-Content (Join-Path $built $marker) $sources
    Write-FahrenheitHalf (Join-Path $sources $mod) $built.FullName
}

if (Get-Process FFX -ErrorAction Ignore) { throw "FFX is running, so this checkout's mods can't be installed; close it and launch again" }

# Bot: Fahrenheit loads each line as a mod, a blank one included, so the other mods' lines stay exactly as they are.
$order  = Join-Path $installed "loadorder"
$others = @(Get-Content $order | Where-Object { $_ -notin $copies.Name -and $_ -notin $mods })
[IO.File]::WriteAllText($order, $others -join "`r`n")
$copies | Remove-Item -Recurse -Force
foreach ($mod in $mods) {
    Move-Item (Join-Path $incoming $mod) $installed
    Write-Host "Installed $mod's Fahrenheit half in $(Join-Path $installed $mod)"
}
[IO.File]::WriteAllText($order, ($others + $mods) -join "`r`n")
if ($mods) { Remove-Item $incoming }
