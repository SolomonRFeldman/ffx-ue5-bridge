#include "CodeModLoader.h"

#if IS_MONOLITHIC && PLATFORM_WINDOWS

#include "CodeModLog.h"
#include "GameSymbolTable.h"
#include "HAL/FileManager.h"
#include "ImageImports.h"
#include "ImportRebinder.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

namespace
{
    FString FullPath(const FString& Path)
    {
        FString Full = FPaths::ConvertRelativePathToFull(Path);
        FPaths::NormalizeFilename(Full);
        return Full;
    }

    // Bot: The file name UBT gives a module of a modular game in this configuration.
    FString ModuleDllName(FName Module)
    {
        const EBuildConfiguration Configuration = FApp::GetBuildConfiguration();
        return Configuration == EBuildConfiguration::Development
            ? FString::Printf(TEXT("UnrealGame-%s.dll"), *Module.ToString())
            : FString::Printf(TEXT("UnrealGame-%s-Win64-%s.dll"), *Module.ToString(), LexToString(Configuration));
    }
}

FCodeModLoader::FCodeModLoader(FString InCodeModsDirectory, const FCodeModLog& InLog)
    : CodeModsDirectory(MoveTemp(InCodeModsDirectory))
    , Log(InLog)
{
}

void FCodeModLoader::LoadEnabledMods()
{
    TArray<FModModule> Modules = FindModModules();
    if (Modules.IsEmpty())
    {
        Log.Info(TEXT("No enabled mod has C++ modules."));
        return;
    }

    const double Start = FPlatformTime::Seconds();
    const int32 NumModules = Modules.Num();
    const TSet<FString> StandInNames = FindStandInNames();
    TSet<FString> RefusedPlugins;
    FGameSymbolTable::FNameSet Wanted;
    for (FModModule& Module : Modules)
    {
        if (!ReadGameImports(Module, StandInNames))
        {
            RefusedPlugins.Add(Module.PluginName);
            continue;
        }
        for (const std::string& Import : Module.GameImports)
        {
            Wanted.insert(Import);
        }
    }

    FGameSymbolTable Symbols;
    const FString TablePath = CodeModsDirectory / TEXT("Symbols.tsv");
    if (!Symbols.Load(TablePath, Wanted))
    {
        Log.Error(FString::Printf(TEXT("No symbol table at %s, so no mod's C++ can load."), *TablePath));
        return;
    }

    for (const FModModule& Module : Modules)
    {
        for (const std::string& Import : Module.GameImports)
        {
            if (!Symbols.Find(Import))
            {
                Log.Error(FString::Printf(TEXT("%s: %s calls %hs, which this game doesn't contain."), *Module.PluginName, *Module.ModuleName.ToString(), Import.c_str()));
                RefusedPlugins.Add(Module.PluginName);
            }
        }
    }
    for (const FString& Plugin : RefusedPlugins)
    {
        Log.Error(FString::Printf(TEXT("%s: not loading its C++; the game will report the plugin as failed."), *Plugin));
    }
    Modules.RemoveAll([&RefusedPlugins](const FModModule& Module) { return RefusedPlugins.Contains(Module.PluginName); });

    AddDllDirectory(*FPaths::ConvertRelativePathToFull(CodeModsDirectory));
    TSet<FString> ModDllPaths;
    for (const FModModule& Module : Modules)
    {
        ModDllPaths.Add(Module.DllPath);
        AddDllDirectory(*FPaths::GetPath(Module.DllPath).Replace(TEXT("/"), TEXT("\\")));
    }

    FImportRebinder Rebinder(Symbols, StandInNames, ModDllPaths, Log);
    TArray<const FModModule*> Loaded;
    Rebinder.During([this, &Modules, &Loaded, &Rebinder]()
    {
        for (const FModModule& Module : Modules)
        {
            if (!LoadLibraryExW(*Module.DllPath.Replace(TEXT("/"), TEXT("\\")), nullptr, LOAD_LIBRARY_SEARCH_DEFAULT_DIRS | LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR))
            {
                Log.Error(FString::Printf(TEXT("%s: Windows couldn't load %s (error %u)."), *Module.PluginName, *Module.DllPath, GetLastError()));
            }
            else if (!Rebinder.FullyBound(Module.DllPath))
            {
                Log.Error(FString::Printf(TEXT("%s: not starting %s, as its calls into the game weren't all bound; the game will report the plugin as failed."), *Module.PluginName, *Module.ModuleName.ToString()));
            }
            else
            {
                Loaded.Add(&Module);
            }
        }
    });

    for (const FModModule* Module : Loaded)
    {
        RegisterWithModuleManager(*Module);
    }
    Log.Info(FString::Printf(TEXT("Loaded %d of %d mod modules, %d calls into the game bound, in %.0f ms."),
        Loaded.Num(), NumModules, Rebinder.NumRebound(), (FPlatformTime::Seconds() - Start) * 1000.0));
}

TArray<FCodeModLoader::FModModule> FCodeModLoader::FindModModules() const
{
    TArray<FModModule> Modules;
    for (const TSharedRef<IPlugin>& Plugin : IPluginManager::Get().GetEnabledPlugins())
    {
        if (Plugin->GetType() != EPluginType::Mod)
        {
            continue;
        }
        for (const FModuleDescriptor& Descriptor : Plugin->GetDescriptor().Modules)
        {
            if (Descriptor.IsLoadedInCurrentConfiguration())
            {
                const FString DllPath = FullPath(Plugin->GetBaseDir() / TEXT("Binaries/Win64") / ModuleDllName(Descriptor.Name));
                Modules.Add({ Plugin->GetName(), Descriptor.Name, DllPath });
                Log.Info(FString::Printf(TEXT("%s: module %s from %s"), *Plugin->GetName(), *Descriptor.Name.ToString(), *DllPath));
            }
        }
    }
    return Modules;
}

TSet<FString> FCodeModLoader::FindStandInNames() const
{
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files, *(CodeModsDirectory / TEXT("*.dll")), true, false);
    return TSet<FString>(Files);
}

bool FCodeModLoader::ReadGameImports(FModModule& Module, const TSet<FString>& StandInNames) const
{
    const HMODULE Image = LoadLibraryExW(*Module.DllPath, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_AS_DATAFILE);
    if (!Image)
    {
        Log.Error(FString::Printf(TEXT("%s: no %s for this game's configuration."), *Module.PluginName, *Module.DllPath));
        return false;
    }
    // Bot: An image-resource handle is the mapping's address with flag bits set in its low two bits.
    const FImageImports Imports(reinterpret_cast<void*>(reinterpret_cast<UPTRINT>(Image) & ~UPTRINT(3)));
    Imports.ForEach([&Module, &StandInNames](const char* DllName, const char* FunctionName, ULONGLONG&)
    {
        if (StandInNames.Contains(ANSI_TO_TCHAR(DllName)))
        {
            Module.GameImports.Emplace(FunctionName);
        }
    });
    FreeLibrary(Image);
    return true;
}

void FCodeModLoader::RegisterWithModuleManager(const FModModule& Module) const
{
    // Bot: A module built for a modular game registers its initializer in this list from the DLL's static initialization.
    if (FInitializeModuleFunctionPtr Initializer = FModuleInitializerEntry::FindModule(*Module.ModuleName.ToString()))
    {
        FModuleManager::RegisterStaticallyLinkedModule(FLazyName(Module.ModuleName), Initializer);
        Log.Info(FString::Printf(TEXT("%s: %s registered"), *Module.PluginName, *Module.ModuleName.ToString()));
    }
    else
    {
        Log.Error(FString::Printf(TEXT("%s: %s loaded but registered no module; was it built with IMPLEMENT_MODULE?"), *Module.PluginName, *Module.ModuleName.ToString()));
    }
}

#endif
