#Requires -Version 7.4
# Bot: Puts the third-party plugins the project needs in ue5/Plugins, and the libraries its own modules link in
# ue5/ThirdParty, where missing, from their makers' own downloads, checked against their SHA-256. Zips are kept for this
# machine's other checkouts. To upgrade one, change its entry and delete its folder.
$ErrorActionPreference = "Stop"
$ProgressPreference    = "SilentlyContinue"

# Bot: Folder is where the zip holds the plugins; each is named with the VersionName of its .uplugin. License is the
# plugins' license in the zip, where their own folders lack it.
$archives = @(
    @{
        Url     = "https://github.com/rdeioris/glTFRuntime/releases/download/20260826/glTFRuntime_20260826_ue58.zip"
        Sha256  = "6d13a5177d0eeb87145b4e5d14e1b68e54e3334d4b07fa36af120b9d8587feb1"
        Folder  = ""
        Plugins = @{ glTFRuntime = "20260826" }
    }
    @{
        Url     = "https://download.amd.com/gpuopen/UE-FSR-4_1_2.zip"
        Sha256  = "9d9b012cbd71cf72b2dd117b9f405cab149aa0701efd6d1d0b582abb51daefe0"
        Folder  = "UE-FSR-4_1_2/FSR-580/"
        License = "UE-FSR-4_1_2/FSR-580/LICENSE.txt"
        Plugins = @{ FSR = "4.1.2" }
    }
)
# Bot: Folder is where the zip holds the library; Files are the ones the project uses, as patterns within it.
$libraries = @(
    @{
        Name    = "SDL3"
        Version = "3.4.22"
        Url     = "https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip"
        Sha256  = "8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b"
        Folder  = "SDL3-3.4.22/"
        Files   = "include/*", "lib/x64/SDL3.dll", "lib/x64/SDL3.lib", "LICENSE.txt"
    }
)
$linked    = Join-Path $PSScriptRoot "..\ue5\ThirdParty"
$installed = Join-Path $PSScriptRoot "..\ue5\Plugins"
$downloads = Join-Path $env:LOCALAPPDATA "ffx-ue5-bridge\downloads"

function Test-Installed([string] $plugin, [string] $version) {
    $descriptor = Join-Path $installed "$plugin\$plugin.uplugin"
    if (-not (Test-Path -LiteralPath $descriptor)) { return $false }
    $found = (Get-Content -LiteralPath $descriptor -Raw | ConvertFrom-Json).VersionName
    if ($found -ne $version) { throw "$plugin in ue5\Plugins is version $found, not $version; delete its folder to replace it" }
    return $true
}

# Bot: A library carries no version of its own, so installing one writes it beside its files.
function Test-LibraryInstalled([string] $library, [string] $version) {
    $folder = Join-Path $linked $library
    if (-not (Test-Path -LiteralPath $folder)) { return $false }
    $found = Get-Content -LiteralPath (Join-Path $folder "VERSION") -ErrorAction Ignore
    if ($found -ne $version) { throw "$library in ue5\ThirdParty is version $($found ?? "unknown"), not $version; delete its folder to replace it" }
    return $true
}

function Get-Archive([string] $url, [string] $sha256) {
    $zip = Join-Path $downloads (Split-Path $url -Leaf)
    if (Test-Path -LiteralPath $zip) { return $zip }

    New-Item -ItemType Directory -Force $downloads | Out-Null
    $partial = "$zip.$([Guid]::NewGuid()).partial"
    try {
        Write-Host "downloading $url"
        Invoke-WebRequest $url -OutFile $partial -ConnectionTimeoutSeconds 30 -OperationTimeoutSeconds 30
        $actual = (Get-FileHash -LiteralPath $partial -Algorithm SHA256).Hash
        if ($actual -ne $sha256) { throw "$url has SHA-256 $actual, not $sha256; nothing was installed" }
        Move-Item -LiteralPath $partial $zip -Force
    }
    finally { Remove-Item -LiteralPath $partial -Force -ErrorAction Ignore }
    return $zip
}

function Expand-Library([string] $zip, $library) {
    $incoming = Join-Path $linked "$($library.Name).incoming"
    Remove-Item -LiteralPath $incoming -Recurse -Force -ErrorAction Ignore
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($entry in $archive.Entries) {
            if (-not $entry.Name -or -not $entry.FullName.StartsWith($library.Folder)) { continue }
            $path = $entry.FullName.Substring($library.Folder.Length)
            if (-not ($library.Files | Where-Object { $path -like $_ })) { continue }
            $file = Join-Path $incoming $path
            New-Item -ItemType Directory -Force (Split-Path $file) | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $file)
        }
    }
    finally { $archive.Dispose() }
    Set-Content -LiteralPath (Join-Path $incoming "VERSION") $library.Version
    Move-Item -LiteralPath $incoming (Join-Path $linked $library.Name)
}

# Bot: Intermediate stays behind: it's from the maker's own build, and ours makes its own.
function Expand-Plugin([string] $zip, [string] $folder, [string] $plugin, [string] $license) {
    $incoming = Join-Path $installed "$plugin.incoming"
    Remove-Item -LiteralPath $incoming -Recurse -Force -ErrorAction Ignore
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        $root = "$folder$plugin/"
        foreach ($entry in $archive.Entries) {
            if (-not $entry.Name -or -not $entry.FullName.StartsWith($root)) { continue }
            $path = $entry.FullName.Substring($root.Length)
            if ($path.StartsWith("Intermediate/")) { continue }
            $file = Join-Path $incoming $path
            New-Item -ItemType Directory -Force (Split-Path $file) | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $file)
        }
        if ($license) {
            [IO.Compression.ZipFileExtensions]::ExtractToFile($archive.GetEntry($license), (Join-Path $incoming (Split-Path $license -Leaf)))
        }
    }
    finally { $archive.Dispose() }
    Move-Item -LiteralPath $incoming (Join-Path $installed $plugin)
}

try {
    foreach ($archive in $archives) {
        $missing = @($archive.Plugins.GetEnumerator() | Where-Object { -not (Test-Installed $_.Key $_.Value) })
        if (-not $missing) { continue }
        $zip = Get-Archive $archive.Url $archive.Sha256
        foreach ($plugin in $missing) {
            Expand-Plugin $zip $archive.Folder $plugin.Key $archive.License
            Write-Host "installed $($plugin.Key) $($plugin.Value)"
        }
    }
    foreach ($library in $libraries) {
        if (Test-LibraryInstalled $library.Name $library.Version) { continue }
        Expand-Library (Get-Archive $library.Url $library.Sha256) $library
        Write-Host "installed $($library.Name) $($library.Version)"
    }
    exit 0
}
catch {
    [Console]::Error.WriteLine("error: $($_.Exception.Message)")
    exit 1
}
