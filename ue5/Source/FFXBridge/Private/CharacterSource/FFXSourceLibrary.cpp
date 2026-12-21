#include "CharacterSource/FFXSourceLibrary.h"

#if WITH_EDITOR

#include "AssetToolsModule.h"
#include "CharacterAnimation/Motion/FFXMotionNameTable.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "CharacterSource/FFXSourceCharacter.h"
#include "CharacterSource/FFXSourceNaming.h"
#include "Containers/Ticker.h"
#include "DirectoryWatcherModule.h"
#include "Engine/AssetManager.h"
#include "FFXBridgeSettings.h"
#include "FFXEditorNotify.h"
#include "HAL/FileManager.h"
#include "IDirectoryWatcher.h"
#include "Misc/CoreDelegates.h"

namespace
{
    const FName SourceLibraryOwner(TEXT("FFXSourceLibrary"));

    // Bot: The mod writes a bank's clips in a burst; refresh once it settles.
    constexpr float RefreshDelaySeconds = 2.0f;

    using FMountKey = TPair<FString, const UClass*>;

    FMountKey SourceKeyOf(const FFFXLibraryMount& Mount) { return FMountKey(Mount.Model, Mount.Profile.Get()); }

    class FSourceLibrary
    {
    public:
        void Start()
        {
            FAssetToolsModule::GetModule().Get().GetWritableFolderPermissionList()->AddDenyListItem(SourceLibraryOwner, FFXSourceNaming::Root);
            SettingsHandle = GetMutableDefault<UFFXBridgeSettings>()->OnSettingChanged().AddLambda(
                [this](UObject*, FPropertyChangedEvent&) { Refresh(); });
            Refresh();
        }

        void Stop()
        {
            FTSTicker::RemoveTicker(PendingRefresh);
            Unwatch();
            if (UFFXBridgeSettings* Settings = GetMutableDefault<UFFXBridgeSettings>()) Settings->OnSettingChanged().Remove(SettingsHandle);
            if (FAssetToolsModule::IsModuleLoaded()) FAssetToolsModule::GetModule().Get().GetWritableFolderPermissionList()->UnregisterOwner(SourceLibraryOwner);
        }

    private:
        void Refresh()
        {
            const double StartSeconds = FPlatformTime::Seconds();
            FFFXSourceReport Report;

            const TArray<FFFXLibraryMount>& Mounts = GetDefault<UFFXBridgeSettings>()->LibraryMounts;
            for (auto It = Characters.CreateIterator(); It; ++It)
            {
                if (Mounts.ContainsByPredicate([&It](const FFFXLibraryMount& Mount) { return Mount.bMounted && SourceKeyOf(Mount) == It.Key(); })) continue;
                It.Value()->Unmount();
                It.RemoveCurrent();
            }

            FString Error;
            FFFXMotionNameTable Names;
            const bool bHaveNames = Names.Load(FFXExtractPaths::MotionNames(), Error);
            if (!bHaveNames) Report.Errors.Add(Error);

            TArray<FString> Undumped;
            for (const FFFXLibraryMount& Mount : Mounts)
            {
                if (!Mount.bMounted) continue;

                FFFXSourceModel Model;
                FFFXSourceModel::FromPath(Mount.Model, Model);
                if (!IFileManager::Get().FileExists(*FFXExtractPaths::Skeleton(Mount.Model)))
                {
                    Undumped.AddUnique(Mount.Model);
                    continue;
                }

                TUniquePtr<FFFXSourceCharacter>& Character = Characters.FindOrAdd(SourceKeyOf(Mount));
                if (!Character) Character = MakeUnique<FFFXSourceCharacter>(MoveTemp(Model), *Mount.Profile.GetDefaultObject());
                if (!Character->HasMesh() && !Character->BuildMesh(Report)) continue;

                ++Report.Characters;
                if (bHaveNames) Character->RefreshAnimations(Names, Report);
            }
            if (!Undumped.IsEmpty())
            {
                Report.Errors.Add(FString::Printf(TEXT("mounted but not dumped yet; run Dump FFX: %s"), *FString::Join(Undumped, TEXT(", "))));
            }

            Watch(Report);
            Announce(Report, FPlatformTime::Seconds() - StartSeconds);
            FFXSourceLibrary::OnRefreshed().Broadcast();
        }

        void Watch(FFFXSourceReport& Report)
        {
            const FString Directory = FFXExtractPaths::Directory();
            if (Directory == WatchedDirectory) return;

            Unwatch();
            if (!IFileManager::Get().DirectoryExists(*Directory))
            {
                Report.Errors.Add(FString::Printf(TEXT("%s doesn't exist; set Game Directory in Editor Preferences > Plugins > FFX Bridge"), *Directory));
                return;
            }

            IDirectoryWatcher* Watcher = FModuleManager::LoadModuleChecked<FDirectoryWatcherModule>(TEXT("DirectoryWatcher")).Get();
            const IDirectoryWatcher::FDirectoryChanged OnChanged = IDirectoryWatcher::FDirectoryChanged::CreateLambda(
                [this](const TArray<FFileChangeData>&) { ScheduleRefresh(); });
            if (Watcher->RegisterDirectoryChangedCallback_Handle(Directory, OnChanged, WatchHandle, IDirectoryWatcher::WatchOptions::IncludeDirectoryChanges))
            {
                WatchedDirectory = Directory;
            }
        }

        void Unwatch()
        {
            if (WatchedDirectory.IsEmpty()) return;

            if (FDirectoryWatcherModule* Module = FModuleManager::GetModulePtr<FDirectoryWatcherModule>(TEXT("DirectoryWatcher")))
            {
                Module->Get()->UnregisterDirectoryChangedCallback_Handle(WatchedDirectory, WatchHandle);
            }
            WatchedDirectory.Reset();
        }

        void ScheduleRefresh()
        {
            FTSTicker::RemoveTicker(PendingRefresh);
            PendingRefresh = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float)
            {
                PendingRefresh.Reset();
                Refresh();
                return false;
            }), RefreshDelaySeconds);
        }

        static void Announce(const FFFXSourceReport& Report, double Seconds)
        {
            for (const FString& Error : Report.Errors) UE_LOG(LogTemp, Error, TEXT("[ffx-source] %s"), *Error);

            UE_LOG(LogTemp, Display, TEXT("[ffx-source] %d characters, %d clips, %d written in %.2fs"),
                   Report.Characters, Report.Clips, Report.Written.Num(), Seconds);

            if (!Report.Errors.IsEmpty())
            {
                FFXEditorNotify::Show(FString::Printf(TEXT("Mounted FFX actors: %d problems; see [ffx-source] in the Output Log."), Report.Errors.Num()), false);
            }
            else if (!Report.Written.IsEmpty())
            {
                FFXEditorNotify::Show(FString::Printf(TEXT("Mounted FFX actors: %d animations updated across %d models."), Report.Written.Num(), Report.Characters), true);
            }
        }

        TMap<FMountKey, TUniquePtr<FFFXSourceCharacter>> Characters;

        FString WatchedDirectory;
        FDelegateHandle WatchHandle;
        FDelegateHandle SettingsHandle;
        FTSTicker::FDelegateHandle PendingRefresh;
    };

    TUniquePtr<FSourceLibrary> ActiveLibrary;
    FDelegateHandle PostEngineInitHandle;
    FDelegateHandle EnginePreExitHandle;
    FTSTicker::FDelegateHandle StartTicker;

    // Bot: The initial-scan callback cannot be unregistered; it starts nothing once this is gone.
    TSharedPtr<bool> RegisteredToken;

    void StopLibrary()
    {
        FTSTicker::RemoveTicker(StartTicker);
        if (ActiveLibrary) ActiveLibrary->Stop();
        ActiveLibrary.Reset();
    }
}

// Bot: Starts a tick after the asset registry's initial scan, so the editor's uncontrolled-changelist
// discovery (which begins on that scan) does not see the generated packages and warn that their files
// are missing.
void FFXSourceLibrary::Register()
{
    if (IsRunningCommandlet()) return;

    RegisteredToken = MakeShared<bool>(true);
    PostEngineInitHandle = FCoreDelegates::GetOnPostEngineInit().AddLambda([Token = TWeakPtr<bool>(RegisteredToken)]()
    {
        UAssetManager::CallOrRegister_OnCompletedInitialScan(FSimpleMulticastDelegate::FDelegate::CreateLambda([Token]()
        {
            if (!Token.IsValid()) return;

            StartTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
            {
                StartTicker.Reset();
                ActiveLibrary = MakeUnique<FSourceLibrary>();
                ActiveLibrary->Start();
                return false;
            }));
        }));
    });

    // Bot: Stop touches the settings CDO, which is gone by the time modules shut down at editor exit.
    EnginePreExitHandle = FCoreDelegates::OnEnginePreExit.AddLambda([] { StopLibrary(); });
}

FSimpleMulticastDelegate& FFXSourceLibrary::OnRefreshed()
{
    static FSimpleMulticastDelegate Refreshed;
    return Refreshed;
}

void FFXSourceLibrary::Unregister()
{
    RegisteredToken.Reset();
    FCoreDelegates::GetOnPostEngineInit().Remove(PostEngineInitHandle);
    FCoreDelegates::OnEnginePreExit.Remove(EnginePreExitHandle);
    StopLibrary();
}

#endif
