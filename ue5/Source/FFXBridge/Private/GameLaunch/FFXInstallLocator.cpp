#include "GameLaunch/FFXInstallLocator.h"

#include "Dom/JsonObject.h"
#include "FFXBridgeSettings.h"
#include "GameLaunch/FFXDataArchive.h"
#include "GameLaunch/FFXInstall.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    FString FromProject(const TCHAR* Relative) { return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), Relative)); }

    bool HoldsFahrenheit(const FString& Directory) { return FPaths::FileExists(FFXInstall(Directory, FString()).Stage0()); }
}

FFXInstall FFXInstallLocator::Locate()
{
    const FString Fahrenheit = LocateFahrenheit();
    return FFXInstall(Fahrenheit, PathToGame(FFXInstall(Fahrenheit, FString())));
}

TUniquePtr<FFXDataArchive> FFXInstallLocator::OpenDataArchive()
{
    return FFXDataArchive::Open(Locate().DataArchive());
}

// Bot: The one the command line names, else the editor's settings, else the one around a release, which ships the game inside the
// mod's folder, else the one install-fahrenheit.ps1 put in the checkout.
FString FFXInstallLocator::LocateFahrenheit()
{
    FString Named;
    if (FParse::Value(FCommandLine::Get(), TEXT("FahrenheitDirectory="), Named)) return Named;

#if WITH_EDITOR
    const FString& Configured = GetDefault<UFFXBridgeSettings>()->FahrenheitDirectory.Path;
    if (!Configured.IsEmpty()) return Configured;
#endif

    const FString Around = FromProject(TEXT("../../.."));
    if (HoldsFahrenheit(Around)) return Around;

    return FahrenheitInCheckout();
}

// Bot: Upwards from the project, as a worktree's is in its main checkout, folders above the worktree's own.
FString FFXInstallLocator::FahrenheitInCheckout()
{
    FString Directory = FromProject(TEXT(".."));
    while (!Directory.IsEmpty())
    {
        const FString Candidate = FPaths::Combine(Directory, TEXT("fahrenheit"));
        if (HoldsFahrenheit(Candidate)) return Candidate;
        Directory = FPaths::GetPath(Directory);
    }
    return FString();
}

FString FFXInstallLocator::PathToGame(const FFXInstall& Install)
{
    FString Text, Path;
    TSharedPtr<FJsonObject> Config;
    if (FFileHelper::LoadFileToString(Text, *Install.ManagerConfig()) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Config) && Config)
        Config->TryGetStringField(TEXT("path_game"), Path);
    return Path;
}
