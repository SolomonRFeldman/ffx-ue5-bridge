#pragma once

#include "CoreMinimal.h"

#include <string>

class FCodeModLog;

/** Bot: Loads the C++ modules of the enabled mod plugins and hands them to the module manager as if they were
 *  linked into this monolithic game, so the plugin manager starts each at its own loading phase. */
class FCodeModLoader
{
public:
    FCodeModLoader(FString InCodeModsDirectory, const FCodeModLog& InLog);

    void LoadEnabledMods();

private:
    struct FModModule
    {
        FString PluginName;
        FName ModuleName;
        FString DllPath;
        TArray<std::string> GameImports;
    };

    TArray<FModModule> FindModModules() const;
    TSet<FString> FindStandInNames() const;
    bool ReadGameImports(FModModule& Module, const TSet<FString>& StandInNames) const;
    void RegisterWithModuleManager(const FModModule& Module) const;

    FString CodeModsDirectory;
    const FCodeModLog& Log;
};
