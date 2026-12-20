#pragma once

#include "CoreMinimal.h"
#include "Mods/FFXModLoadOrder.h"

#include <string>

class FCodeModLog;

/** Bot: Loads the C++ modules of the mods listed in Mods/loadorder and hands them to the module manager as if they were
 *  linked into this monolithic game, so the plugin manager starts each at its own loading phase. An installed mod the
 *  player hasn't listed is still an enabled plugin, so its modules are taken off the plugin manager's list: to every
 *  lookup they are as absent as an uninstalled mod's. */
class FCodeModLoader
{
public:
    FCodeModLoader(FString InCodeModsDirectory, FFXModLoadOrder InLoadOrder, const FCodeModLog& InLog);

    void LoadListedMods();

private:
    struct FModModule
    {
        FString PluginName;
        FName ModuleName;
        FString DllPath;
        TArray<std::string> GameImports;
    };

    TArray<FModModule> FindModModules() const;
    void SwitchOff(const FString& PluginName) const;
    TSet<FString> RefuseModsBuildingOn(const TSet<FString>& UnlistedPlugins) const;
    TSet<FString> FindStandInNames() const;
    bool ReadGameImports(FModModule& Module, const TSet<FString>& StandInNames) const;
    void RegisterWithModuleManager(const FModModule& Module) const;

    FString CodeModsDirectory;
    FFXModLoadOrder LoadOrder;
    const FCodeModLog& Log;
};
