#pragma once

#include "CoreMinimal.h"

// Bot: Finds the player's FFX: -FFXGameDirectory= on the command line, else the configured game directory when FFX.exe
// is there, else wherever Steam installed FINAL FANTASY X/X-2 HD Remaster.
class FFXInstallLocator
{
public:
    static TOptional<FString> Locate(const FString& ConfiguredDirectory);

private:
    static TOptional<FString> FromSteam();
    static TOptional<FString> SteamPath();
    static TArray<FString> SteamLibraries(const FString& InSteamPath);
    static TOptional<FString> InstallIn(const FString& Library);
    static TOptional<FString> QuotedValueOf(const FString& Line, const TCHAR* Key);
};
