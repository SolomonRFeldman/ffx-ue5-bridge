#pragma once

#include "CoreMinimal.h"
#include "Mods/FFXModLoadOrder.h"
#include "PluginDescriptor.h"

class FFFXLogFile;

/** Bot: Gives the plugin manager the Unreal plugin of each Fahrenheit mod the player listed, <Mod>/<Mod>.uplugin, before it
 *  settles which plugins are on. A listed mod without one is Fahrenheit's alone. One whose required plugins are missing, or
 *  whose C++ was built for another release, is left out with an error, as the game would stop as it starts with it. */
class FInstalledModPlugins
{
public:
    FInstalledModPlugins(FFXModLoadOrder InLoadOrder, const FString& CodeModsDirectory, const FFFXLogFile& InLog);

    void AddToPluginManager() const;

private:
    struct FModPlugin
    {
        FString Name;
        FString Directory;
        FPluginDescriptor Descriptor;
    };

    TArray<FModPlugin> FindListed() const;
    // Bot: A mod's calls into the game bind by name alone, so one through a class changed since would reach the wrong function.
    bool IsForThisRelease(const FModPlugin& Mod) const;
    void RemoveModsMissingPlugins(TArray<FModPlugin>& Mods) const;
    bool MountPluginFiles(const FModPlugin& Mod) const;
    static TOptional<FString> MissingPlugin(const FModPlugin& Mod, const TArray<FModPlugin>& Mods);

    FFXModLoadOrder LoadOrder;
    FString GameRelease;
    const FFFXLogFile& Log;
};
