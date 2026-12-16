#include "Replacement/FFXReplacementSubsystem.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Blueprint.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "MotionReplacement/FFXMotionSet.h"

UFFXReplacementSubsystem& UFFXReplacementSubsystem::Get()
{
    return *GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>();
}

void UFFXReplacementSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    IAssetRegistry& Registry = IAssetRegistry::GetChecked();
    Registry.WaitForPremadeAssetRegistry();
    Registry.OnFilesLoaded().AddUObject(this, &UFFXReplacementSubsystem::Publish);
    Registry.OnAssetAdded().AddUObject(this, &UFFXReplacementSubsystem::PublishIfReplacementSource);
    Registry.OnAssetRemoved().AddUObject(this, &UFFXReplacementSubsystem::PublishIfReplacementSource);
    Registry.OnAssetUpdated().AddUObject(this, &UFFXReplacementSubsystem::PublishIfReplacementSource);

    Publish();
}

void UFFXReplacementSubsystem::Deinitialize()
{
    if (IAssetRegistry* Registry = IAssetRegistry::Get())
    {
        Registry->OnFilesLoaded().RemoveAll(this);
        Registry->OnAssetAdded().RemoveAll(this);
        Registry->OnAssetRemoved().RemoveAll(this);
        Registry->OnAssetUpdated().RemoveAll(this);
    }
    Super::Deinitialize();
}

void UFFXReplacementSubsystem::Publish()
{
    StandIns = FFXStandInDiscovery::Gather();
    Effective = FFXEffectiveReplacements::Merge(StandIns, FFXRoomLevelDiscovery::FindAll());

    PublishedSummaries.Reset();
    CheckedStandIns.Reset();
    for (const FFXStandInAsset& StandIn : StandIns) PublishedSummaries.Add(StandIn.Class.ToSoftObjectPath(), StandIn.Summary);

    MotionReplacements.Gather();

    TArray<FSoftObjectPath> StandInClasses = Effective.FieldEffectRules.SpawnedClasses();
    for (const FSoftObjectPath& Class : Effective.SpellRules.SpawnedClasses()) StandInClasses.AddUnique(Class);
    for (const FSoftObjectPath& Class : Effective.BattleEffectRules.SpawnedClasses()) StandInClasses.AddUnique(Class);
    StandInPreloader.Preload(StandInClasses);

    TMap<FString, TArray<uint16>> FieldEffectEntriesByLevel;
    for (const FFFXFieldEffectEntry& Entry : Effective.FieldEffectRules.HiddenKeys())
    {
        FieldEffectEntriesByLevel.FindOrAdd(Entry.LevelName).Add(static_cast<uint16>(Entry.Entry));
    }
    Channel.Publish(Effective.Suppression, FieldEffectEntriesByLevel, Effective.SpellRules.HiddenKeys(), Effective.BattleEffectRules.HiddenKeys());
    ++Revision;

#if WITH_EDITOR
    GatherAuthoring();
#endif
}

void UFFXReplacementSubsystem::CheckLoadedStandIn(const UClass& Loaded)
{
    // Bot: Native classes (the realized weapon) are no saved Blueprint, so they have no summary to drift from.
    if (Loaded.HasAnyClassFlags(CLASS_Native)) return;

    const FSoftObjectPath Path(&Loaded);
    if (CheckedStandIns.Contains(Path)) return;
    CheckedStandIns.Add(Path);

    const FFXStandInSummary* Published = PublishedSummaries.Find(Path);
    if (Published && FFXStandInSummary::Of(Loaded) == *Published) return;

    UE_LOG(LogTemp, Error, TEXT("FFXBridge: [stand-ins] %s stands in for something other than it was saved with; save it"), *Path.ToString());
}

void UFFXReplacementSubsystem::PublishIfReplacementSource(const FAssetData& Asset)
{
    if (IAssetRegistry::GetChecked().IsLoadingAssets()) return;

    const bool bStandIn = Asset.FindTag(FFXStandInSummary::Tag) || Asset.IsInstanceOf(UBlueprint::StaticClass());
    const bool bMotionSet = Asset.IsInstanceOf(UFFXMotionSet::StaticClass());
    const bool bRoomLevel = Asset.AssetClassPath == UWorld::StaticClass()->GetClassPathName()
        && FFXRoomLevelDiscovery::IsRoomLevel(Asset.PackageName.ToString());
    if (bStandIn || bMotionSet || bRoomLevel) Publish();
}

#if WITH_EDITOR

void UFFXReplacementSubsystem::SetAuthoringRoot(const FString& Root)
{
    if (Root.Equals(AuthoringRoot, ESearchCase::IgnoreCase)) return;

    AuthoringRoot = Root;
    GatherAuthoring();
}

bool UFFXReplacementSubsystem::IsInAuthoringRoot(const FSoftObjectPath& Path) const
{
    return FFXModLoadOrder::IsInRoot(Path, AuthoringRoot);
}

void UFFXReplacementSubsystem::GatherAuthoring()
{
    AuthoringStandIns = StandIns.FilterByPredicate([this](const FFXStandInAsset& StandIn) { return IsInAuthoringRoot(StandIn.Class.ToSoftObjectPath()); });
    AuthoringFieldEffectRules  = {};
    AuthoringSpellRules        = {};
    AuthoringBattleEffectRules = {};
    for (int32 Index = 0; Index < AuthoringStandIns.Num(); ++Index)
    {
        FFXEffectRules::AddFieldEffects(AuthoringFieldEffectRules, AuthoringStandIns[Index], Index);
        FFXEffectRules::AddSpells(AuthoringSpellRules, AuthoringStandIns[Index], Index);
        FFXEffectRules::AddBattleEffects(AuthoringBattleEffectRules, AuthoringStandIns[Index], Index);
    }
    ++AuthoringRevision;
}

#endif
