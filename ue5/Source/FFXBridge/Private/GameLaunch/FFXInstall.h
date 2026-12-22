#pragma once

#include "CoreMinimal.h"
#include "Misc/Paths.h"

// Bot: The files a launch needs: the player's FFX, and Fahrenheit with the ffx-ue5 mod. A release ships the game inside the
// mod's folder, so it runs from <Fahrenheit>/mods/ffx-ue5; run from anywhere else, Fahrenheit is the FFX folder's.
class FFXInstall
{
public:
    static constexpr const TCHAR* ModName = TEXT("ffx-ue5");

    explicit FFXInstall(FString InGameDirectory)
        : GameDirectory(MoveTemp(InGameDirectory))
        , FahrenheitDirectory(FahrenheitAround().Get(FPaths::Combine(GameDirectory, TEXT("fahrenheit"))))
    {}

    const FString& Directory() const { return GameDirectory; }

    static FText Shown(FString Path) { FPaths::MakePlatformFilename(Path); return FText::FromString(Path); }

    FString FfxExe() const             { return FPaths::Combine(GameDirectory, TEXT("FFX.exe")); }
    FString FahrenheitBin() const      { return FPaths::Combine(FahrenheitDirectory, TEXT("bin")); }
    FString Stage0() const             { return Stage0In(FahrenheitDirectory); }
    FString ModsDirectory() const      { return FPaths::Combine(FahrenheitDirectory, TEXT("mods")); }
    FString ModDll() const             { return FPaths::Combine(ModsDirectory(), ModName, TEXT("ffx-ue5.dll")); }
    FString LoadOrder() const          { return FPaths::Combine(ModsDirectory(), TEXT("loadorder")); }
    FString LogsDirectory() const      { return FPaths::Combine(FahrenheitDirectory, TEXT("logs")); }

private:
    static TOptional<FString> FahrenheitAround()
    {
        FString Directory = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("../../..")));
        return FPaths::FileExists(Stage0In(Directory)) ? TOptional<FString>(MoveTemp(Directory)) : TOptional<FString>();
    }

    static FString Stage0In(const FString& Fahrenheit) { return FPaths::Combine(Fahrenheit, TEXT("bin/fhstage0.exe")); }

    FString GameDirectory;
    FString FahrenheitDirectory;
};
