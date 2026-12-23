#pragma once

#include "CoreMinimal.h"
#include "Misc/Paths.h"

// Bot: The files a launch needs: the player's FFX, and Fahrenheit with the ffx-ue5-bridge mod.
class FFXInstall
{
public:
    static constexpr const TCHAR* ModName = TEXT("ffx-ue5-bridge");

    FFXInstall(FString InFahrenheitDirectory, FString InGameDirectory)
        : FahrenheitDirectory(MoveTemp(InFahrenheitDirectory))
        , GameDirectory(MoveTemp(InGameDirectory))
    {}

    // Bot: Either is empty when it wasn't found.
    const FString& Fahrenheit() const { return FahrenheitDirectory; }
    const FString& Directory() const { return GameDirectory; }

    static FText Shown(FString Path) { FPaths::MakePlatformFilename(Path); return FText::FromString(Path); }

    FString FfxExe() const             { return FPaths::Combine(GameDirectory, TEXT("FFX.exe")); }
    FString DataArchive() const        { return FPaths::Combine(GameDirectory, TEXT("data/FFX_Data.vbf")); }
    FString FahrenheitBin() const      { return FPaths::Combine(FahrenheitDirectory, TEXT("bin")); }
    FString Stage0() const             { return FPaths::Combine(FahrenheitBin(), TEXT("fhstage0.exe")); }
    FString ManagerConfig() const      { return FPaths::Combine(FahrenheitDirectory, TEXT("config/fhmodmgr.config.json")); }
    FString ModsDirectory() const      { return FPaths::Combine(FahrenheitDirectory, TEXT("mods")); }
    FString ModDll() const             { return FPaths::Combine(ModsDirectory(), ModName, TEXT("ffx-ue5-bridge.dll")); }
    FString LoadOrder() const          { return FPaths::Combine(ModsDirectory(), TEXT("loadorder")); }
    FString ExtractDirectory() const   { return FPaths::Combine(ModsDirectory(), ModName, TEXT("extract")); }
    FString LogsDirectory() const      { return FPaths::Combine(FahrenheitDirectory, TEXT("logs")); }

private:
    FString FahrenheitDirectory;
    FString GameDirectory;
};
