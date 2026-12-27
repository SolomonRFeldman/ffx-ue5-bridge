#pragma once

#include "CoreMinimal.h"

#include <string>

class FFFXLogFile;

/** Bot: Loads the C++ modules of the mods FInstalledModPlugins added and hands them to the module manager as if they were
 *  linked into this monolithic game, so the plugin manager starts each at its own loading phase. */
class FCodeModLoader
{
public:
    FCodeModLoader(FString InCodeModsDirectory, const FFFXLogFile& InLog);

    void LoadMods();

private:
    struct FModModule
    {
        FString PluginName;
        FName ModuleName;
        FString DllPath;
        TArray<std::string> GameImports;
    };

    TArray<FModModule> FindModModules() const;
    // Bot: False, with an error in the log, for a mod built for another release: its calls bind by name alone, and one
    // through a changed class would reach the wrong function.
    bool IsForThisRelease(const FModModule& Module) const;
    bool ReadGameImports(FModModule& Module) const;
    void RegisterWithModuleManager(const FModModule& Module) const;

    FString CodeModsDirectory;
    const FFFXLogFile& Log;
};
