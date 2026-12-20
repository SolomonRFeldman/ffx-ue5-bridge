#include "GameLaunch/FFXInstallLocator.h"

#include "FFXBridgeSettings.h"
#include "GameLaunch/FFXInstall.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsPlatformMisc.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
    // Bot: FINAL FANTASY X/X-2 HD Remaster's Steam app id.
    constexpr const TCHAR* FfxAppId = TEXT("359870");

    bool HoldsFfx(const FString& Directory)
    {
        return !Directory.IsEmpty() && FPaths::FileExists(FFXInstall(Directory).FfxExe());
    }
}

TOptional<FString> FFXInstallLocator::Locate()
{
    FString Override;
    if (FParse::Value(FCommandLine::Get(), TEXT("FFXGameDirectory="), Override)) return Override;

    const FString& Configured = GetDefault<UFFXBridgeSettings>()->GameDirectory.Path;
    if (HoldsFfx(Configured)) return Configured;
    return FromSteam();
}

TOptional<FString> FFXInstallLocator::FromSteam()
{
    TOptional<FString> Steam = SteamPath();
    if (!Steam) return {};

    for (const FString& Library : SteamLibraries(*Steam))
    {
        if (TOptional<FString> Install = InstallIn(Library)) return Install;
    }
    return {};
}

TOptional<FString> FFXInstallLocator::SteamPath()
{
#if PLATFORM_WINDOWS
    FString Path;
    if (FWindowsPlatformMisc::QueryRegKey(HKEY_CURRENT_USER, TEXT("Software\\Valve\\Steam"), TEXT("SteamPath"), Path)) return Path;
    if (FWindowsPlatformMisc::QueryRegKey(HKEY_LOCAL_MACHINE, TEXT("SOFTWARE\\WOW6432Node\\Valve\\Steam"), TEXT("InstallPath"), Path)) return Path;
#endif
    return {};
}

TArray<FString> FFXInstallLocator::SteamLibraries(const FString& InSteamPath)
{
    TArray<FString> Libraries = { InSteamPath };

    TArray<FString> Lines;
    if (!FFileHelper::LoadFileToStringArray(Lines, *FPaths::Combine(InSteamPath, TEXT("steamapps/libraryfolders.vdf")))) return Libraries;

    for (const FString& Line : Lines)
    {
        if (TOptional<FString> Library = QuotedValueOf(Line, TEXT("path"))) Libraries.AddUnique(Library->Replace(TEXT("\\\\"), TEXT("\\")));
    }
    return Libraries;
}

TOptional<FString> FFXInstallLocator::InstallIn(const FString& Library)
{
    const FString Manifest = FPaths::Combine(Library, TEXT("steamapps"), FString::Printf(TEXT("appmanifest_%s.acf"), FfxAppId));

    TArray<FString> Lines;
    if (!FFileHelper::LoadFileToStringArray(Lines, *Manifest)) return {};

    for (const FString& Line : Lines)
    {
        TOptional<FString> InstallDir = QuotedValueOf(Line, TEXT("installdir"));
        if (!InstallDir) continue;

        const FString Directory = FPaths::Combine(Library, TEXT("steamapps/common"), *InstallDir);
        return HoldsFfx(Directory) ? TOptional<FString>(Directory) : TOptional<FString>();
    }
    return {};
}

// Bot: Steam's .vdf and .acf files hold one "key"<tabs>"value" pair per line.
TOptional<FString> FFXInstallLocator::QuotedValueOf(const FString& Line, const TCHAR* Key)
{
    TArray<FString> Parts;
    Line.ParseIntoArray(Parts, TEXT("\""), true);

    TArray<FString> Tokens;
    for (const FString& Part : Parts)
    {
        if (!Part.TrimStartAndEnd().IsEmpty()) Tokens.Add(Part);
    }

    if (Tokens.Num() != 2 || !Tokens[0].Equals(Key, ESearchCase::IgnoreCase)) return {};
    return Tokens[1];
}
