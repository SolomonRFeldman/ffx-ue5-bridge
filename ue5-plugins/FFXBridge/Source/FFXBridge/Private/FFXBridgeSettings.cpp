#include "FFXBridgeSettings.h"

#include "Misc/Paths.h"

UFFXBridgeSettings::UFFXBridgeSettings()
{
    GameDirectory.Path = TEXT("C:/Program Files (x86)/Steam/steamapps/common/FINAL FANTASY FFX&FFX-2 HD Remaster");
    PlaySessionConsoleCommands = { TEXT("stat fps"), TEXT("stat unit") };
}

FString UFFXBridgeSettings::ExtractDirectory() const
{
    return FPaths::Combine(GameDirectory.Path, TEXT("fahrenheit/mods/ffx-ue5/extract"));
}
