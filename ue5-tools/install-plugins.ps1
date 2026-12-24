#Requires -Version 7.4
# Bot: Puts the third-party plugins the project needs in ue5/Plugins, and the libraries its own modules link in
# ue5/ThirdParty, where missing, from their makers' own downloads, checked against their SHA-256. Zips are kept for this
# machine's other checkouts. To upgrade one, change its entry and delete its folder.
$ErrorActionPreference = "Stop"
$ProgressPreference    = "SilentlyContinue"

# Bot: Folder is the plugin's own in the zip, and Version the VersionName of its .uplugin. License is the plugin's license
# in the zip, where its folder lacks it. glTFRuntime has no download for Unreal 5.9 yet, so it's one commit of its source.
$plugins = @(
    @{
        Name    = "glTFRuntime"
        Version = "20260826"
        Url     = "https://github.com/rdeioris/glTFRuntime/archive/622006c68134c3aab1d022fa1a00483350d9f52c.zip"
        Sha256  = "0f7f01633365eeb9b664bf723524e8dcbec6601a8661ea4e1d4420022f923c91"
        Folder  = "glTFRuntime-622006c68134c3aab1d022fa1a00483350d9f52c/"
    }
    @{
        Name    = "FSR"
        Version = "4.1.2"
        Url     = "https://download.amd.com/gpuopen/UE-FSR-4_1_2.zip"
        Sha256  = "9d9b012cbd71cf72b2dd117b9f405cab149aa0701efd6d1d0b582abb51daefe0"
        Folder  = "UE-FSR-4_1_2/FSR-580/FSR/"
        License = "UE-FSR-4_1_2/FSR-580/LICENSE.txt"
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
. (Join-Path $PSScriptRoot "ue5-project.ps1")
. (Join-Path $PSScriptRoot "fsr-engine-classes.ps1")

function Test-Installed([string] $plugin, [string] $version, [string] $engineVersion) {
    $descriptor = Join-Path $installed "$plugin\$plugin.uplugin"
    if (-not (Test-Path -LiteralPath $descriptor)) { return $false }
    $found = Get-Content -LiteralPath $descriptor -Raw | ConvertFrom-Json
    if ($found.VersionName -ne $version -or $found.EngineVersion -ne $engineVersion) {
        throw "$plugin in ue5\Plugins is version $($found.VersionName) for Unreal $($found.EngineVersion), not $version for $engineVersion; delete its folder to replace it"
    }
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

function Set-EngineVersion([string] $descriptor, [string] $engineVersion) {
    $plugin = Get-Content -LiteralPath $descriptor -Raw | ConvertFrom-Json -AsHashtable
    $plugin.EngineVersion = $engineVersion
    $plugin | ConvertTo-Json -Depth 32 | Set-Content -LiteralPath $descriptor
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
function Expand-Plugin([string] $zip, $plugin, [string] $engine, [version] $engineVersion) {
    $incoming = Join-Path $installed "$($plugin.Name).incoming"
    Remove-Item -LiteralPath $incoming -Recurse -Force -ErrorAction Ignore
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($entry in $archive.Entries) {
            if (-not $entry.Name -or -not $entry.FullName.StartsWith($plugin.Folder)) { continue }
            $path = $entry.FullName.Substring($plugin.Folder.Length)
            if ($path.StartsWith("Intermediate/")) { continue }
            $file = Join-Path $incoming $path
            New-Item -ItemType Directory -Force (Split-Path $file) | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $file)
        }
        if ($plugin.License) {
            [IO.Compression.ZipFileExtensions]::ExtractToFile($archive.GetEntry($plugin.License), (Join-Path $incoming (Split-Path $plugin.License -Leaf)))
        }
    }
    finally { $archive.Dispose() }
    if ($plugin.Name -eq "FSR") { Add-FsrEngineClasses $incoming $engine $engineVersion }
    Set-EngineVersion (Join-Path $incoming "$($plugin.Name).uplugin") $engineVersion
    Move-Item -LiteralPath $incoming (Join-Path $installed $plugin.Name)
}

try {
    $engine = Get-Ue5Engine
    $build = Get-Content -LiteralPath (Join-Path $engine "Engine\Build\Build.version") -Raw | ConvertFrom-Json
    $engineVersion = [version] "$($build.MajorVersion).$($build.MinorVersion).0"
    foreach ($plugin in $plugins) {
        if (Test-Installed $plugin.Name $plugin.Version $engineVersion) { continue }
        Expand-Plugin (Get-Archive $plugin.Url $plugin.Sha256) $plugin $engine $engineVersion
        Write-Host "installed $($plugin.Name) $($plugin.Version) for Unreal $engineVersion"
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
