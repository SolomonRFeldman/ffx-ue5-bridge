#include "InstalledModPlugins.h"

#include "Logs/FFXLogFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformMisc.h"
#include "IPlatformFilePak.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
    // Bot: As package.ps1 and build_mod.ps1 write it. Empty when there is none.
    FString ReadRelease(const FString& Directory)
    {
        FString Release;
        FFileHelper::LoadFileToString(Release, *(Directory / TEXT("Release.txt")));
        return Release.TrimStartAndEnd();
    }
}

FInstalledModPlugins::FInstalledModPlugins(FFXModLoadOrder InLoadOrder, const FString& CodeModsDirectory, const FFFXLogFile& InLog)
    : LoadOrder(MoveTemp(InLoadOrder))
    , GameRelease(ReadRelease(CodeModsDirectory))
    , Log(InLog)
{
}

void FInstalledModPlugins::AddToPluginManager() const
{
    TArray<FModPlugin> Mods = FindListed();
    RemoveModsMissingPlugins(Mods);
    if (Mods.IsEmpty())
    {
        Log.Info(FString::Printf(TEXT("No mod listed in %s has a UE5 plugin to load."), *FFXModLoadOrder::FilePath()));
        return;
    }

    for (const FModPlugin& Mod : Mods)
    {
        if (!MountPluginFiles(Mod))
        {
            Log.Error(FString::Printf(TEXT("%s: its Content/Paks/%s.pak couldn't be mounted, so its content won't be found; build it again with build_mod.ps1."), *Mod.Name, *Mod.Name));
        }
        IPluginManager::Get().AddPluginSearchPath(Mod.Directory, false);
        Log.Info(FString::Printf(TEXT("%s: plugin from %s"), *Mod.Name, *Mod.Directory));
    }
    IPluginManager::Get().RefreshPluginsList();
}

// Bot: The files the engine looks for by their place in the plugin, such as its asset registry. The cooked paks, which the
// plugin manager mounts, name them by the project's Mods folder instead; build_mod.ps1 packs them again by that place.
bool FInstalledModPlugins::MountPluginFiles(const FModPlugin& Mod) const
{
    FPakPlatformFile* Paks = static_cast<FPakPlatformFile*>(FPlatformFileManager::Get().FindPlatformFile(FPakPlatformFile::GetTypeName()));
    const FString PakPath = FPaths::Combine(Mod.Directory, TEXT("Content/Paks"), Mod.Name + TEXT(".pak"));
    const FString MountPoint = Mod.Directory + TEXT("/");
    FPakMountArgs Mount;
    Mount.PakFilename = *PakPath;
    Mount.Path = *MountPoint;
    Mount.MountOptions.MountFlags = FPakMountOptions::EMountFlags::SkipContainerFile;
    return Paks && Paks->Mount(Mount);
}

TArray<FInstalledModPlugins::FModPlugin> FInstalledModPlugins::FindListed() const
{
    TArray<FModPlugin> Mods;
    for (const FString& Name : LoadOrder.GetMods())
    {
        FModPlugin Mod{ Name, FPaths::Combine(FFXModLoadOrder::ModsDirectory(), Name) };
        const FString DescriptorPath = FPaths::Combine(Mod.Directory, Name + TEXT(".uplugin"));
        if (!IFileManager::Get().FileExists(*DescriptorPath))
        {
            continue;
        }

        FText Reason;
        if (!Mod.Descriptor.Load(DescriptorPath, Reason))
        {
            Log.Error(FString::Printf(TEXT("%s: %s"), *Name, *Reason.ToString()));
            continue;
        }
        if (IsForThisRelease(Mod)) Mods.Add(MoveTemp(Mod));
    }
    return Mods;
}

bool FInstalledModPlugins::IsForThisRelease(const FModPlugin& Mod) const
{
    const bool bHasCode = Mod.Descriptor.Modules.ContainsByPredicate([](const FModuleDescriptor& Module) { return Module.IsLoadedInCurrentConfiguration(); });
    if (!bHasCode) return true;

    const FString ModRelease = ReadRelease(Mod.Directory / TEXT("Binaries/Win64"));
    if (!GameRelease.IsEmpty() && ModRelease == GameRelease) return true;

    Log.Error(FString::Printf(TEXT("%s: not loading it, as its C++ was built for release %s and this game is %s; it needs a build for this one."), *Mod.Name,
        ModRelease.IsEmpty() ? TEXT("(unknown)") : *ModRelease, GameRelease.IsEmpty() ? TEXT("(unknown)") : *GameRelease));
    return false;
}

// Bot: Again after each round, as a mod left out can be what another builds on.
void FInstalledModPlugins::RemoveModsMissingPlugins(TArray<FModPlugin>& Mods) const
{
    TSet<FString> Refused;
    do
    {
        Refused.Reset();
        for (const FModPlugin& Mod : Mods)
        {
            if (const TOptional<FString> Missing = MissingPlugin(Mod, Mods))
            {
                Log.Error(FString::Printf(TEXT("%s: not loading it, as it builds on %s, which isn't a mod loaded from %s or part of the game."),
                    *Mod.Name, **Missing, *FFXModLoadOrder::FilePath()));
                Refused.Add(Mod.Name);
            }
        }
        Mods.RemoveAll([&Refused](const FModPlugin& Mod) { return Refused.Contains(Mod.Name); });
    }
    while (!Refused.IsEmpty());
}

TOptional<FString> FInstalledModPlugins::MissingPlugin(const FModPlugin& Mod, const TArray<FModPlugin>& Mods)
{
    for (const FPluginReferenceDescriptor& Dependency : Mod.Descriptor.Plugins)
    {
        const bool bRequired = !Dependency.bOptional
            && Dependency.IsEnabledForPlatform(FPlatformMisc::GetUBTPlatform())
            && Dependency.IsEnabledForTargetConfiguration(FApp::GetBuildConfiguration())
            && Dependency.IsEnabledForTarget(FApp::GetBuildTargetType());
        const bool bListed = Mods.ContainsByPredicate([&Dependency](const FModPlugin& Other) { return Other.Name.Equals(Dependency.Name, ESearchCase::IgnoreCase); });
        if (bRequired && !bListed && !IPluginManager::Get().FindPlugin(Dependency.Name))
        {
            return Dependency.Name;
        }
    }
    return {};
}
