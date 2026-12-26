#include "Replacement/FFXReplacementSubsystem.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Blueprint.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameDelegates.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "MotionReplacement/FFXMotionSet.h"
#include "Replacement/FFXSuppressionSubsystem.h"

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
    FGameDelegates::Get().GetEndPlayMapDelegate().AddUObject(this, &UFFXReplacementSubsystem::ForgetClaiming);

    Publish();
}

void UFFXReplacementSubsystem::Deinitialize()
{
    FGameDelegates::Get().GetEndPlayMapDelegate().RemoveAll(this);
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
    RoomLevels = FFXRoomLevelDiscovery::FindAll();

    PublishedSummaries.Reset();
    CheckedStandIns.Reset();
    for (const FFXStandInAsset& StandIn : StandIns) PublishedSummaries.Add(StandIn.Class.ToSoftObjectPath(), StandIn.Summary);

    MotionReplacements.Gather();
    PublishClaiming();
}

void UFFXReplacementSubsystem::PublishClaiming()
{
    Effective = FFXEffectiveReplacements::Merge(
        StandIns.FilterByPredicate([this](const FFXStandInAsset& StandIn) { return IsClaiming(StandIn.Class.ToSoftObjectPath(), StandIn.Summary); }), RoomLevels);

    TArray<FSoftObjectPath> StandInClasses = Effective.FieldEffectRules.SpawnedClasses();
    for (const FSoftObjectPath& Class : Effective.SpellRules.SpawnedClasses()) StandInClasses.AddUnique(Class);
    for (const FSoftObjectPath& Class : Effective.BattleEffectRules.SpawnedClasses()) StandInClasses.AddUnique(Class);
    StandInPreloader.Preload(StandInClasses);

    OnSuppressionChanged.Broadcast();
    ++Revision;

#if WITH_EDITOR
    GatherAuthoring();
#endif
}

FFFXSuppression UFFXReplacementSubsystem::GetSuppression() const
{
    FFFXSuppression Suppression;
    for (const TPair<FString, FString>& Claimed : Effective.Suppression) Suppression.Shapes.Add({ Claimed.Key, Claimed.Value });
    for (const FString& Model : ShownRealizedModels) Suppression.Shapes.Add({ Model, FString() });

    for (const FFFXFieldEffectEntry& Entry : Effective.FieldEffectRules.HiddenKeys())
    {
        FFFXSuppressedFieldEffects* Room = Suppression.FieldEffects.FindByPredicate([&Entry](const FFFXSuppressedFieldEffects& Each) { return Each.Level == Entry.LevelName; });
        if (!Room) Room = &Suppression.FieldEffects.Add_GetRef({ Entry.LevelName });
        Room->Entries.Add(static_cast<uint16>(Entry.Entry));
    }
    Suppression.Spells = Effective.SpellRules.HiddenKeys();
    Suppression.BattleEffects = Effective.BattleEffectRules.HiddenKeys();
    return Suppression;
}

void UFFXReplacementSubsystem::SetShownRealizedModels(const TSet<FString>& Models)
{
    if (Models.Num() == ShownRealizedModels.Num() && ShownRealizedModels.Includes(Models)) return;

    ShownRealizedModels = Models;
    OnSuppressionChanged.Broadcast();
}

void UFFXReplacementSubsystem::SetStandInClaiming(TSubclassOf<AActor> StandIn, bool bClaiming)
{
    if (!IsStandIn(StandIn) || IsStandInClaiming(StandIn) == bClaiming) return;

    ClaimingSet.Add(FSoftObjectPath(StandIn), bClaiming);
    PublishClaimingNextFrame();
}

bool UFFXReplacementSubsystem::IsStandInClaiming(TSubclassOf<AActor> StandIn) const
{
    const FSoftObjectPath Path(StandIn);
    return IsStandIn(StandIn) && IsClaiming(Path, PublishedSummaries.FindChecked(Path));
}

bool UFFXReplacementSubsystem::IsClaiming(const FSoftObjectPath& StandIn, const FFXStandInSummary& Summary) const
{
    const bool* Set = ClaimingSet.Find(StandIn);
    return Set ? *Set : Summary.Claims.bClaimsAtStart;
}

bool UFFXReplacementSubsystem::IsStandIn(const UClass* Class) const
{
    if (PublishedSummaries.Contains(FSoftObjectPath(Class))) return true;

    UE_LOG(LogTemp, Error, TEXT("FFXBridge: [stand-ins] %s isn't a stand-in of the project or a listed mod, so it can't be turned on or off"),
           *GetPathNameSafe(Class));
    return false;
}

void UFFXReplacementSubsystem::PublishClaimingNextFrame()
{
    // Bot: A stand-in can call this as it spawns, while a hub still reads the rules a publish replaces.
    if (PendingPublish.IsValid()) return;
    PendingPublish = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
    {
        PendingPublish.Reset();
        PublishClaiming();
        return false;
    }));
}

void UFFXReplacementSubsystem::ForgetClaiming()
{
    if (ClaimingSet.IsEmpty()) return;

    ClaimingSet.Reset();
    PublishClaiming();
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
