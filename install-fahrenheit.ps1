#Requires -Version 7.4
# Bot: Makes the game folder's fahrenheit\bin the Fahrenheit release Directory.Build.props names, the one the mod is built
# against. Does nothing when its files already match. Releases are kept in fahrenheit\releases\<version>, downloaded from
# GitHub when missing; a bin put there by hand (a self-built Fahrenheit's, say) is used as it is.
#
# Usage: .\install-fahrenheit.ps1 [-GameFolder <path>]   (this checkout by default; a worktree's harness passes the game folder)

param([string]$GameFolder = $PSScriptRoot)

$ErrorActionPreference = "Stop"
$ProgressPreference    = "SilentlyContinue"

function Get-FileList([string]$folder) {
    Get-ChildItem -LiteralPath $folder -Recurse -File -Force |
        ForEach-Object { "{0}|{1}|{2}" -f [IO.Path]::GetRelativePath($folder, $_.FullName), $_.Length, $_.LastWriteTimeUtc.Ticks } |
        Sort-Object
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

try {
    $props   = ([xml](Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot "Directory.Build.props"))).Project.PropertyGroup
    $version = $props.FahrenheitVersion
    $bin     = Join-Path $GameFolder "fahrenheit\bin"
    $release = Join-Path $GameFolder "fahrenheit\releases\$version"

    if (-not (Test-Path -LiteralPath $release)) { Save-Release $version $props.FahrenheitZipSha256 $release }

    if ((Test-Path -LiteralPath $bin) -and -not (Compare-Object @(Get-FileList $release) @(Get-FileList $bin))) {
        Write-Host "Fahrenheit $version is in place"
        exit 0
    }
    Install-Release $release $bin
    Write-Host "Installed Fahrenheit $version in $bin"
}
catch {
    [Console]::Error.WriteLine("error: $($_.Exception.Message)")
    exit 1
}
