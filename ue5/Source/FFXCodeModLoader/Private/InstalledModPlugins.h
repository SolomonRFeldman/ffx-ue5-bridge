#pragma once

#include "CoreMinimal.h"
#include "Mods/FFXModLoadOrder.h"
#include "PluginDescriptor.h"

class FCodeModLog;

/** Bot: Gives the plugin manager the Unreal plugin of each Fahrenheit mod the player listed, <Mod>/<Mod>.uplugin, before it
 *  settles which plugins are on. A listed mod without one is Fahrenheit's alone. One whose required plugins are missing is
 *  left out with an error, as an enabled plugin with a missing dependency stops the game from starting. */
class FInstalledModPlugins
{
public:
    FInstalledModPlugins(FFXModLoadOrder InLoadOrder, const FCodeModLog& InLog);

    void AddToPluginManager() const;

private:
    struct FModPlugin
    {
        FString Name;
        FString Directory;
        FPluginDescriptor Descriptor;
    };

    TArray<FModPlugin> FindListed() const;
    void RemoveModsMissingPlugins(TArray<FModPlugin>& Mods) const;
    bool MountPluginFiles(const FModPlugin& Mod) const;
    static TOptional<FString> MissingPlugin(const FModPlugin& Mod, const TArray<FModPlugin>& Mods);

    FFXModLoadOrder LoadOrder;
    const FCodeModLog& Log;
};
