#include "CharacterSource/FFXSourceCatalog.h"

#if WITH_EDITOR

#include "Algo/Count.h"
#include "Algo/Find.h"
#include "CharacterAnimation/Motion/FFXMotionBankKey.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "CharacterSource/FFXSourceDefaultProfile.h"
#include "Engine/Engine.h"
#include "FFXBridgeSettings.h"
#include "HAL/FileManager.h"
#include "Replacement/FFXReplacementMap.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Replacement/FFXRuleEdits.h"
#include "UObject/UObjectHash.h"

namespace
{
    // Bot: Bank folders are named by bank key; clips are c<index>.fxmc inside them.
    TMap<uint16, int32> CountClipsByOwner()
    {
        const FString MotionDirectory = FFXExtractPaths::Motion();

        TArray<FString> Banks;
        IFileManager::Get().FindFiles(Banks, *(MotionDirectory / TEXT("m????_*")), false, true);

        TMap<uint16, int32> Clips;
        for (const FString& Bank : Banks)
        {
            TArray<FString> Files;
            IFileManager::Get().FindFiles(Files, *(MotionDirectory / Bank / TEXT("c*.fxmc")), true, false);
            Clips.FindOrAdd(FFXMotionBankKey::Owner(Bank)) += Files.Num();
        }
        return Clips;
    }

    // Bot: Its own clips and its related models'.
    int32 CountClipsPlayed(const FFFXSourceModel& Model, const TMap<uint16, int32>& ClipsByOwner)
    {
        FString Error;
        TArray<uint16> Owners;
        if (!FFFXSkeletonFile::ReadClipOwners(FFXExtractPaths::Skeleton(Model.Path), Owners, Error))
        {
            UE_LOG(LogTemp, Error, TEXT("[ffx-source] catalog: %s"), *Error);
            return ClipsByOwner.FindRef(Model.ModelId);
        }

        int32 Clips = 0;
        for (const uint16 Owner : Owners) Clips += ClipsByOwner.FindRef(Owner);
        return Clips;
    }

    const FFFXLibraryMount* FindMount(const FString& ModelPath)
    {
        return Algo::FindBy(GetDefault<UFFXBridgeSettings>()->LibraryMounts, ModelPath, &FFFXLibraryMount::Model);
    }

    // Bot: Edits the model's mount, adding one on its default profile, unmounted, when it has none.
    void EditMount(const FString& ModelPath, TFunctionRef<void(FFFXLibraryMount&)> Edit)
    {
        UFFXBridgeSettings* Settings = GetMutableDefault<UFFXBridgeSettings>();
        FProperty* Property = FindFProperty<FProperty>(UFFXBridgeSettings::StaticClass(), GET_MEMBER_NAME_CHECKED(UFFXBridgeSettings, LibraryMounts));

        Settings->PreEditChange(Property);
        FFFXLibraryMount* Mount = Algo::FindBy(Settings->LibraryMounts, ModelPath, &FFFXLibraryMount::Model);
        const bool bAdded = !Mount;
        if (bAdded)
        {
            Mount = &Settings->LibraryMounts.AddDefaulted_GetRef();
            Mount->Model    = ModelPath;
            Mount->Profile  = FFXSourceDefaultProfile::For(ModelPath);
            Mount->bMounted = false;
        }
        Edit(*Mount);
        Settings->SaveConfig();

        FPropertyChangedEvent Event(Property, bAdded ? EPropertyChangeType::ArrayAdd : EPropertyChangeType::ValueSet);
        Settings->PostEditChangeProperty(Event);
    }
}

TArray<FFFXCatalogEntry> FFXSourceCatalog::Scan()
{
    const TMap<uint16, int32> ClipsByOwner = CountClipsByOwner();

    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files, *(FFXExtractPaths::Skeletons() / TEXT("*.fxsk")), true, false);

    TArray<FString> Dumped;
    for (const FString& File : Files) Dumped.Add(FFXExtractPaths::ModelPathOfSkeleton(File));

    TArray<FString> Paths = Dumped;
    for (const FFFXLibraryMount& Mount : GetDefault<UFFXBridgeSettings>()->LibraryMounts) Paths.AddUnique(Mount.Model);

    TArray<FFFXCatalogEntry> Entries;
    for (const FString& Path : Paths)
    {
        FFFXCatalogEntry Entry;
        if (!FFFXSourceModel::FromPath(Path, Entry.Model)) continue;

        Entry.bDumped = Dumped.Contains(Path);
        Entry.Clips   = Entry.bDumped ? CountClipsPlayed(Entry.Model, ClipsByOwner) : 0;
        Entries.Add(MoveTemp(Entry));
    }

    Entries.Sort([](const FFFXCatalogEntry& A, const FFFXCatalogEntry& B) { return A.Model.Path < B.Model.Path; });
    return Entries;
}

TArray<TSubclassOf<UFFXSkeletonProfile>> FFXSourceCatalog::Profiles()
{
    TArray<UClass*> Classes;
    GetDerivedClasses(UFFXSkeletonProfile::StaticClass(), Classes);

    TArray<TSubclassOf<UFFXSkeletonProfile>> Concrete;
    for (UClass* Class : Classes)
    {
        if (!Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists)) Concrete.Add(Class);
    }
    Concrete.Sort([](const TSubclassOf<UFFXSkeletonProfile>& A, const TSubclassOf<UFFXSkeletonProfile>& B)
    {
        return A.GetDefaultObject()->GetProfileName() < B.GetDefaultObject()->GetProfileName();
    });
    return Concrete;
}

TSubclassOf<UFFXSkeletonProfile> FFXSourceCatalog::MountedProfile(const FString& ModelPath)
{
    const FFFXLibraryMount* Mount = FindMount(ModelPath);
    return Mount && Mount->bMounted ? Mount->Profile : TSubclassOf<UFFXSkeletonProfile>();
}

TSubclassOf<UFFXSkeletonProfile> FFXSourceCatalog::ChosenProfile(const FString& ModelPath)
{
    const FFFXLibraryMount* Mount = FindMount(ModelPath);
    return Mount ? Mount->Profile : FFXSourceDefaultProfile::For(ModelPath);
}

int32 FFXSourceCatalog::MountedCount()
{
    return Algo::CountIf(GetDefault<UFFXBridgeSettings>()->LibraryMounts, [](const FFFXLibraryMount& Mount) { return Mount.bMounted; });
}

void FFXSourceCatalog::SetMounted(const FString& ModelPath, bool bMounted)
{
    if ((MountedProfile(ModelPath) != nullptr) == bMounted) return;

    EditMount(ModelPath, [bMounted](FFFXLibraryMount& Mount) { Mount.bMounted = bMounted; });
}

void FFXSourceCatalog::SetProfile(const FString& ModelPath, TSubclassOf<UFFXSkeletonProfile> Profile)
{
    if (ChosenProfile(ModelPath) == Profile) return;

    EditMount(ModelPath, [Profile](FFFXLibraryMount& Mount) { Mount.Profile = Profile; });
}

void FFFXCatalogReplacements::Update()
{
    UFFXReplacementSubsystem* Subsystem = GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>();
    if (Revision.IsSet() && *Revision == Subsystem->GetRevision()) return;

    Revision = Subsystem->GetRevision();
    States.Reset();

    const UFFXReplacementMap* Map = Subsystem->GetMap();
    if (!Map) return;

    for (const FFFXActorReplacement& Replacement : Map->ActorReplacements)
    {
        FState& State = States.FindOrAdd(Replacement.Model);
        State.ReplacedBy.Add(Replacement.ReplacedBy);
        State.bEnabled |= Replacement.bEnabled;
    }
}

bool FFFXCatalogReplacements::IsEnabled(const FString& ModelPath) const
{
    const FState* State = States.Find(ModelPath);
    return State && State->bEnabled;
}

int32 FFFXCatalogReplacements::NumEnabled() const
{
    int32 Enabled = 0;
    for (const TPair<FString, FState>& State : States) Enabled += State.Value.bEnabled ? 1 : 0;
    return Enabled;
}

void FFFXCatalogReplacements::SetEnabled(const FString& ModelPath, bool bEnabled)
{
    GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->EditMap([&](UFFXReplacementMap& Map) { return FFXActorRuleEdits::SetEnabled(Map, ModelPath, bEnabled); });
    Update();
}

bool FFFXCatalogReplacements::IsReplacedBy(const FString& ModelPath, const TSoftClassPtr<AActor>& ReplacedBy) const
{
    const FState* State = States.Find(ModelPath);
    return State && State->ReplacedBy.Contains(ReplacedBy);
}

bool FFFXCatalogReplacements::IsReplacedByMatching(const FString& ModelPath, const FString& Text) const
{
    const FState* State = States.Find(ModelPath);
    return State && State->ReplacedBy.ContainsByPredicate([&Text](const TSoftClassPtr<AActor>& Class) { return Class.ToString().Contains(Text); });
}

void FFFXCatalogReplacements::SetReplacedBy(const FString& ModelPath, const TSoftClassPtr<AActor>& ReplacedBy, bool bReplacing)
{
    GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->EditMap([&](UFFXReplacementMap& Map)
    {
        return bReplacing ? FFXActorRuleEdits::AddStandIn(Map, ModelPath, ReplacedBy) : FFXActorRuleEdits::RemoveStandIn(Map, ModelPath, ReplacedBy);
    });
    Update();
}

#endif
