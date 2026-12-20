#Requires -Version 7.4
# Bot: Puts the third-party plugins the project needs in ue5/Plugins, where missing, from their makers' own downloads,
# checked against their SHA-256. Zips are kept for this machine's other checkouts. To upgrade a plugin, change its entry
# and delete its folder.
$ErrorActionPreference = "Stop"
$ProgressPreference    = "SilentlyContinue"

# Bot: Folder is where the zip holds the plugins; each is named with the VersionName of its .uplugin.
$archives = @(
    @{
        Url     = "https://github.com/rdeioris/glTFRuntime/releases/download/20260826/glTFRuntime_20260826_ue58.zip"
        Sha256  = "6d13a5177d0eeb87145b4e5d14e1b68e54e3334d4b07fa36af120b9d8587feb1"
        Folder  = ""
        Plugins = @{ glTFRuntime = "20260826" }
    }
    @{
        Url     = "https://developer.nvidia.com/downloads/assets/gameworks/downloads/secure/dlss/UE-DLSS-5.8/8.7.2/2026.07.21_UE5.8_DLSS4.5Plugin_v8.7.2.zip"
        Sha256  = "caec541ce620ca60e455151e905e0e17cf01bd7337708ff5d3cae24fc9038bef"
        Folder  = "Plugins/"
        Plugins = @{ DLSS = "8.7.2-NGX310.6.0"; StreamlineNGXCommon = "8.7.2" }
    }
)
$installed = Join-Path $PSScriptRoot "..\ue5\Plugins"
$downloads = Join-Path $env:LOCALAPPDATA "ffx-ue5\downloads"

function Test-Installed([string] $plugin, [string] $version) {
    $descriptor = Join-Path $installed "$plugin\$plugin.uplugin"
    if (-not (Test-Path -LiteralPath $descriptor)) { return $false }
    $found = (Get-Content -LiteralPath $descriptor -Raw | ConvertFrom-Json).VersionName
    if ($found -ne $version) { throw "$plugin in ue5\Plugins is version $found, not $version; delete its folder to replace it" }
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

# Bot: Intermediate stays behind: it's from the maker's own build, and ours makes its own.
function Expand-Plugin([string] $zip, [string] $folder, [string] $plugin) {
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
            Expand-Plugin $zip $archive.Folder $plugin.Key
            Write-Host "installed $($plugin.Key) $($plugin.Value)"
        }
    }
    exit 0
}
catch {
    [Console]::Error.WriteLine("error: $($_.Exception.Message)")
    exit 1
}
