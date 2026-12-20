#include "FFXBridgeSettings.h"

#include "GameLaunch/FFXInstallLocator.h"
#include "Misc/Paths.h"

UFFXBridgeSettings::UFFXBridgeSettings()
{
    PlaySessionConsoleCommands = { TEXT("stat fps"), TEXT("stat unit") };
}

FString UFFXBridgeSettings::ExtractDirectory() const
{
    const FString Install = FFXInstallLocator::Locate().Get(GameDirectory.Path);
    return FPaths::Combine(Install, TEXT("fahrenheit/mods/ffx-ue5/extract"));
}
