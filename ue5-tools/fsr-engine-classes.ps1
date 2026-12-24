# Bot: AMD's FSR plugin reads private members of two engine classes through copies of them, which it ships for engines up
# to 5.8. This writes the copies for a newer engine from that engine's own headers, as AMD does: SwitchedOff are the
# functions a copy can't compile, from the line matching First to the one matching Last. The plugin checks their sizes.
$fsrEngineClasses = @(
    @{
        Name        = "FRDGBuilder"
        Base        = "FFXRDGBuilderBase.h"
        Header      = "RenderCore\Public\RenderGraphBuilder.h"
        SwitchedOff = @(
            @{ First = "^\tFRDGPassHandle GetEpilogueBarrierPassHandle\("; Last = "^\tFRDGSubresourceState\* AllocSubresource\(\);" }
            @{ First = "^\tFRDGBufferReservedCommitHandle AcquireReservedCommitHandle\("; Last = "^\t\}" }
        )
    }
    @{
        Name        = "FSlateApplication"
        Base        = "FFXSlateApplicationBase.h"
        Header      = "Slate\Public\Framework\Application\SlateApplication.h"
        SwitchedOff = @()
    }
)

function Find-Line([string[]] $lines, [string] $pattern, [int] $from, [string] $header) {
    for ($i = $from; $i -lt $lines.Count; $i++) { if ($lines[$i] -cmatch $pattern) { return $i } }
    throw "$header has no line matching '$pattern'; the FSR plugin needs another way to support this engine"
}

function Get-EngineClass($class, [string] $header) {
    $lines = [IO.File]::ReadAllLines($header)
    $first = Find-Line $lines "^class $($class.Name)$" 0 $header
    $last  = Find-Line $lines "^\};" $first $header
    $copy  = [Collections.Generic.List[string]]::new([string[]] $lines[$first..$last])
    foreach ($functions in $class.SwitchedOff) {
        $start = Find-Line $copy $functions.First 0 $header
        $end   = Find-Line $copy $functions.Last $start $header
        $copy.Insert($end + 1, "#endif")
        $copy.Insert($start, "#if 0")
    }
    return $copy
}

function Add-FsrEngineClasses([string] $plugin, [string] $engine, [version] $version) {
    $public = Join-Path $plugin "Source\FFXShared\Public"
    $name   = "$($version.Major)_$($version.Minor)_0"
    $limit  = "UE_VERSION_AT_LEAST($($version.Major), $($version.Minor), 0)"
    foreach ($class in $fsrEngineClasses) {
        $copy = Join-Path $public "$($class.Name)Versions\$($class.Name)_$name.h"
        if (Test-Path -LiteralPath $copy) { continue }
        [IO.File]::WriteAllLines($copy, [string[]] (Get-EngineClass $class (Join-Path $engine "Engine\Source\Runtime\$($class.Header)")))

        $base = Join-Path $public $class.Base
        $text = [IO.File]::ReadAllText($base)
        if (-not $text.Contains($limit)) { throw "$base doesn't stop at $limit" }
        [IO.File]::WriteAllText($base, $text.Replace($limit, "UE_VERSION_AT_LEAST($($version.Major), $($version.Minor + 1), 0)"))
    }
}
