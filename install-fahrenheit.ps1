#Requires -Version 7.4
# Bot: Makes the bin of the Fahrenheit folder (fahrenheit-folder.ps1) the release Directory.Build.props names, the one the mod
# is built against, and puts the release's launcher beside it. Lists ffx-ue5-bridge in its load order, and installs this
# checkout's own mods with a Fahrenheit half (ue5-tools/install-dev-mods.ps1). Leaves a bin that is already so, and fails on a bin that is none of the releases in its releases
# folder, as someone put it there themselves. Releases are downloaded from GitHub when missing; one put there by hand (a
# self-built Fahrenheit's bin, say) is used as it is.
#
# Usage: .\install-fahrenheit.ps1

$ErrorActionPreference = "Stop"
$ProgressPreference    = "SilentlyContinue"

function Get-FileList([string]$folder) {
    Get-ChildItem -LiteralPath $folder -Recurse -File -Force |
        ForEach-Object { "{0}|{1}|{2}" -f [IO.Path]::GetRelativePath($folder, $_.FullName), $_.Length, $_.LastWriteTimeUtc.Ticks } |
        Sort-Object
}

function Get-FileHashes([string]$folder) {
    Get-ChildItem -LiteralPath $folder -Recurse -File -Force |
        ForEach-Object { "{0}|{1}" -f [IO.Path]::GetRelativePath($folder, $_.FullName), (Get-FileHash -LiteralPath $_.FullName).Hash } |
        Sort-Object
}

# Bot: By content, as a release unpacked by hand can have other file dates.
function Test-IsARelease([string]$bin, [string]$releases) {
    $files = @(Get-FileHashes $bin)
    return [bool](Get-ChildItem -LiteralPath $releases -Directory | Where-Object { -not (Compare-Object $files @(Get-FileHashes $_.FullName)) })
}

function Save-Release([string]$version, [string]$sha256, [string]$release) {
    $url      = "https://github.com/fahrenheit-crew/fahrenheit/releases/download/v$version/fahrenheit_release_windows_v$version.zip"
    $zip      = "$release.zip"
    $unpacked = "$release.unpacked"
    try {
        New-Item -ItemType Directory -Force (Split-Path $release) | Out-Null
        Write-Host "Downloading Fahrenheit $version from $url"
        Invoke-WebRequest $url -OutFile $zip -ConnectionTimeoutSeconds 30 -OperationTimeoutSeconds 30

        $actual = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
        if ($actual -ne $sha256) { throw "its checksum is $actual, not the $sha256 in Directory.Build.props" }

        Expand-Archive -LiteralPath $zip -DestinationPath $unpacked -Force
        New-Item -ItemType Directory -Force "$release.launcher" | Out-Null
        Get-ChildItem -LiteralPath $unpacked -File | Move-Item -Destination "$release.launcher" -Force
        Move-Item -LiteralPath (Join-Path $unpacked "bin") $release
    }
    catch {
        throw "couldn't get Fahrenheit $version ($($_.Exception.Message.TrimEnd('.'))). Download $url yourself, or build Fahrenheit $version from source, and put its bin folder's contents in $release"
    }
    finally {
        Remove-Item -LiteralPath $zip, $unpacked -Recurse -Force -ErrorAction SilentlyContinue
    }
}

function Install-Release([string]$release, [string]$bin) {
    $incoming = "$bin.incoming"
    $outgoing = "$bin.outgoing"
    Remove-Item -LiteralPath $incoming, $outgoing -Recurse -Force -ErrorAction SilentlyContinue
    Copy-Item -LiteralPath $release $incoming -Recurse

    # Bot: Windows won't rename a folder whose programs run, so a running FFX stops this before anything changes.
    if (Test-Path -LiteralPath $bin) {
        try { [IO.Directory]::Move($bin, $outgoing) }
        catch {
            Remove-Item -LiteralPath $incoming -Recurse -Force
            throw "$bin is in use, so it can't be replaced; close FFX and try again"
        }
    }
    [IO.Directory]::Move($incoming, $bin)
    Remove-Item -LiteralPath $outgoing -Recurse -Force -ErrorAction SilentlyContinue
}

# Bot: fhstart.exe and what it needs, which a release has beside its bin. A bin put in the releases by hand has none.
function Install-Launcher([string]$launcher, [string]$fahrenheit) {
    if (-not (Test-Path -LiteralPath $launcher)) { return }
    foreach ($file in Get-ChildItem -LiteralPath $launcher -File) {
        $installed = Get-Item -LiteralPath (Join-Path $fahrenheit $file.Name) -ErrorAction Ignore
        if ($installed.Length -ne $file.Length -or $installed.LastWriteTimeUtc -ne $file.LastWriteTimeUtc) {
            Copy-Item -LiteralPath $file.FullName $fahrenheit
        }
    }
}

# Bot: Fahrenheit loads each line as a mod, a blank one included, so the other mods' lines stay exactly as they are.
function Add-ToLoadOrder([string]$mod, [string]$fahrenheit) {
    $mods = New-Item -ItemType Directory -Force (Join-Path $fahrenheit "mods")
    $file = Join-Path $mods "loadorder"
    $text = if (Test-Path -LiteralPath $file) { [IO.File]::ReadAllText($file) } else { "" }
    if (($text -split "\r?\n") -contains $mod) { return }
    $separator = if ($text -and -not $text.EndsWith("`n")) { "`r`n" } else { "" }
    [IO.File]::AppendAllText($file, "$separator$mod")
}

try {
    $fahrenheit = & (Join-Path $PSScriptRoot "fahrenheit-folder.ps1")

    $props    = ([xml](Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot "Directory.Build.props"))).Project.PropertyGroup
    $version  = $props.FahrenheitVersion
    $bin      = Join-Path $fahrenheit "bin"
    $releases = Join-Path $fahrenheit "releases"
    $release  = Join-Path $releases $version

    if (-not (Test-Path -LiteralPath $release)) { Save-Release $version $props.FahrenheitZipSha256 $release }

    $hasFiles = (Test-Path -LiteralPath $bin) -and (Get-ChildItem -LiteralPath $bin -Recurse -File -Force)
    if ($hasFiles -and -not (Compare-Object @(Get-FileList $release) @(Get-FileList $bin))) {
        Write-Host "Fahrenheit $version is in place"
    }
    elseif ($hasFiles -and -not (Test-IsARelease $bin $releases)) {
        throw "the mod needs Fahrenheit $version, and $bin holds another Fahrenheit that this script didn't install, so it won't replace it. Move that folder away, then launch again"
    }
    else {
        Install-Release $release $bin
        Write-Host "Installed Fahrenheit $version in $bin"
    }
    Install-Launcher "$release.launcher" $fahrenheit
    Add-ToLoadOrder "ffx-ue5-bridge" $fahrenheit
    & (Join-Path $PSScriptRoot "ue5-tools\install-dev-mods.ps1") -Fahrenheit $fahrenheit
    exit 0
}
catch {
    [Console]::Error.WriteLine("error: $($_.Exception.Message)")
    exit 1
}
