#include "FFXBridgeSettings.h"

#include "GameLaunch/FFXInstall.h"
#include "GameLaunch/FFXInstallLocator.h"

UFFXBridgeSettings::UFFXBridgeSettings()
{
    PlaySessionConsoleCommands = { TEXT("stat fps"), TEXT("stat unit") };
}

FString UFFXBridgeSettings::ExtractDirectory() const
{
    return FFXInstallLocator::Locate().ExtractDirectory();
}
