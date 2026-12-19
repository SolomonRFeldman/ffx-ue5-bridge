# Bot: Builds the ffx-ue5 mod DLL.
#
# Usage: .\build.ps1           (Release build)
#        .\build.ps1 -Debug    (Debug build)
#        .\build.ps1 -Clean    (clean and rebuild)

param(
    [switch]$Debug,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"

$modDir   = $PSScriptRoot
$gameDir  = (Resolve-Path "$modDir\..\..\..").Path  # FINAL FANTASY FFX&FFX-2 HD Remaster/
$modCs   = Join-Path $modDir "ffx-ue5.csproj"
$modName = "ffx-ue5"

$config = if ($Debug) { "Debug" } else { "Release" }

# --- Clean if requested ---
if ($Clean) {
    Write-Host "=== Cleaning Mod ===" -ForegroundColor Yellow
    $objDir = Join-Path $modDir "obj"
    if (Test-Path $objDir) {
        Write-Host "  removing $objDir"
        Remove-Item $objDir -Recurse -Force
    }
}

# ============================================================
# Build mod DLL
# ============================================================
Write-Host ""
Write-Host "=== Building mod ($config, x86) ===" -ForegroundColor Cyan
Write-Host "  Project:  $modCs"
Write-Host "  Output:   $modDir\bin\$modName.dll"

$logDir  = Join-Path $modDir "build-logs"
if (-not (Test-Path $logDir)) { New-Item -ItemType Directory -Path $logDir | Out-Null }
$buildLog = Join-Path $logDir "build-$config.log"

& dotnet build $modCs -c $config -p:Platform=x86 -nologo 2>&1 | Tee-Object -FilePath $buildLog
if ($LASTEXITCODE -ne 0) {
    Write-Host "MOD BUILD FAILED (exit $LASTEXITCODE). See $buildLog" -ForegroundColor Red
    exit $LASTEXITCODE
}

# Verify mod DLL
$dllPath = Join-Path $modDir "bin\$modName.dll"
if (-not (Test-Path $dllPath)) {
    Write-Host "BUILD FAILED: $dllPath not found" -ForegroundColor Red
    exit 1
}

# Verify x86
$bytes = [System.IO.File]::ReadAllBytes($dllPath)
$peOffset = [BitConverter]::ToInt32($bytes, 0x3C)
$machine = [BitConverter]::ToUInt16($bytes, $peOffset + 4)
$machineName = switch ($machine) {
    0x014c { "x86" }
    0x8664 { "x64" }
    default { "0x$($machine.ToString('X4'))" }
}
if ($machineName -ne "x86") {
    Write-Host "WARNING: DLL is $machineName, expected x86 (FFX is 32-bit)" -ForegroundColor Yellow
}

# ============================================================
# Summary
# ============================================================
Write-Host ""
Write-Host "=== Done ===" -ForegroundColor Green
Write-Host "  Mod:   $dllPath ($machineName, $((Get-Item $dllPath).Length / 1KB) KB)"
Write-Host ""
Write-Host "launch_fh.bat copies it out to where Fahrenheit loads it and launches FFX. Logs:"
Write-Host "  fahrenheit\logs\<timestamp>\FfxUe5.UiMirrorModule.log"
