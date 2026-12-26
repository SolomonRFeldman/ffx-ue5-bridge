# Bot: The half of a UE5 mod that Fahrenheit loads: a manifest made from the mod's .uplugin and what its Fahrenheit folder
# holds. With a .csproj in it that folder is a Fahrenheit mod project, built by Fahrenheit's own SDK, whose manifest then
# replaces that one; without, its files, such as efl, are taken as they are.

# Bot: The other mods in the project's Mods folder that the packaged game needs to load this one.
function Get-RequiredMods([string] $modDir, $plugin) {
    return @($plugin.Plugins | Where-Object {
        $_ -and $_.Enabled -and -not $_.Optional -and (Test-Path (Join-Path (Split-Path $modDir) "$($_.Name)\$($_.Name).uplugin")) -and
        (-not $_.TargetAllowList -or "Game" -in $_.TargetAllowList) -and "Game" -notin $_.TargetDenyList
    } | ForEach-Object Name)
}

function Write-FahrenheitHalf([string] $modDir, [string] $target) {
    $mod = Split-Path $modDir -Leaf
    $plugin = Get-Content (Join-Path $modDir "$mod.uplugin") -Raw | ConvertFrom-Json
    $manifestPath = Join-Path $target "$mod.manifest.json"
    [ordered]@{
        Id           = $mod
        Name         = $plugin.FriendlyName ? $plugin.FriendlyName : $mod
        Desc         = "$($plugin.Description)"
        Authors      = "$($plugin.CreatedBy)"
        Version      = "$($plugin.VersionName)"
        Link         = "$($plugin.CreatedByURL)"
        Dependencies = @(Get-RequiredMods $modDir $plugin)
        Flags        = "NONE"
    } | ConvertTo-Json | Set-Content $manifestPath

    $half = Join-Path $modDir "Fahrenheit"
    if (Test-Path (Join-Path $half "*.csproj")) {
        $project = Join-Path $half "$mod.csproj"
        if (-not (Test-Path $project)) { throw "the C# project in $half must be $mod.csproj, as Fahrenheit names the mod by it" }
        $log = Join-Path (New-Item -ItemType Directory -Force (Join-Path $modDir "Saved")) "build-fahrenheit.log"
        & dotnet build $project -c Release "-p:PublishDir=$target\" -nologo --disable-build-servers *> $log
        if ($LASTEXITCODE -ne 0) {
            $errors = Select-String -Path $log -Pattern ": error " | ForEach-Object { $_.Line.Trim() } | Select-Object -Unique -First 5
            throw "building $project failed ($LASTEXITCODE); see $log`n$($errors -join "`n")"
        }
    }
    elseif (Test-Path $half) { Copy-Item -Recurse -Force (Join-Path $half "*") $target }

    $id = (Get-Content $manifestPath -Raw | ConvertFrom-Json).Id
    if ($id -cne $mod) { throw "the Id in the manifest of $half is '$id'; Fahrenheit needs it to be $mod" }
}
