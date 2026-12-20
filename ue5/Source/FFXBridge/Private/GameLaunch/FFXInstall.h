#pragma once

#include "CoreMinimal.h"
#include "Misc/Paths.h"

// Bot: The files of a player's FFX install that a launch needs, Fahrenheit and the ffx-ue5 mod included.
class FFXInstall
{
public:
    static constexpr const TCHAR* ModName = TEXT("ffx-ue5");

    explicit FFXInstall(FString InGameDirectory) : GameDirectory(MoveTemp(InGameDirectory)) {}

    const FString& Directory() const { return GameDirectory; }

    static FText Shown(FString Path) { FPaths::MakePlatformFilename(Path); return FText::FromString(Path); }

    FString FfxExe() const             { return FPaths::Combine(GameDirectory, TEXT("FFX.exe")); }
    FString FahrenheitBin() const      { return FPaths::Combine(GameDirectory, TEXT("fahrenheit/bin")); }
    FString Stage0() const             { return FPaths::Combine(FahrenheitBin(), TEXT("fhstage0.exe")); }
    FString ModsDirectory() const      { return FPaths::Combine(GameDirectory, TEXT("fahrenheit/mods")); }
    FString ModDll() const             { return FPaths::Combine(ModsDirectory(), ModName, TEXT("ffx-ue5.dll")); }
    FString LoadOrder() const          { return FPaths::Combine(ModsDirectory(), TEXT("loadorder")); }
    FString LogsDirectory() const      { return FPaths::Combine(GameDirectory, TEXT("fahrenheit/logs")); }

private:
    FString GameDirectory;
};
