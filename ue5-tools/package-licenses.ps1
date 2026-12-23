# Bot: The licenses of the third-party software in a packaged game, from the plugins and the engine it's built with.
# Every license in the engine's folder goes in, as nothing says which of its libraries a game links.
function Get-ThirdPartyLicenses([string] $projectDir, [string] $engine) {
    $plugins = Join-Path $projectDir "Plugins"
    $sdl = Join-Path $projectDir "ThirdParty\SDL3"
    $licenses = @(
        @{ Software = "glTFRuntime"; File = Join-Path $plugins "glTFRuntime\LICENSE" }
        @{ Software = "AMD FSR"; File = Join-Path $plugins "FSR\LICENSE.txt" }
        @{ Software = "AMD FSR SDK"; File = Join-Path $plugins "FSR\Source\fidelityfx-sdk\Kits\FidelityFX\docs\license.md" }
        @{ Software = "SDL"; File = Join-Path $sdl "LICENSE.txt" }
    )
    foreach ($license in $licenses) {
        if (-not (Test-Path -LiteralPath $license.File)) {
            throw "$($license.File) is missing; delete the folder it goes in, in $plugins or $sdl, and run install-plugins.ps1"
        }
    }

    $engineLicenses = Join-Path $engine "Engine\Source\ThirdParty\Licenses"
    # Bot: The PDF and Word ones are for software a game doesn't ship (FBX, Logitech G, GameWorks, Visual C++ 2010).
    $engineFiles = @(Get-ChildItem -LiteralPath $engineLicenses -File | Where-Object Extension -NotIn ".pdf", ".doc", ".docx")
    if (-not $engineFiles) { throw "no licenses in $engineLicenses" }
    return $licenses + @($engineFiles | ForEach-Object { @{ Software = "Unreal Engine"; File = $_.FullName } })
}

function Copy-ThirdPartyLicenses($licenses, [string] $destination) {
    foreach ($license in $licenses) {
        $folder = New-Item -ItemType Directory -Force (Join-Path $destination $license.Software)
        Copy-Item -LiteralPath $license.File $folder
    }
}
