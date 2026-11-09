#include "Replacement/FFXReplacementSubsystem.h"

#include "Replacement/FFXBattleEffectRules.h"
#include "Replacement/FFXFieldEffectDefinition.h"
#include "Replacement/FFXReplacementMap.h"

#if WITH_EDITOR
#include "Algo/Count.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    const TCHAR* MapPackagePath = TEXT("/Game/FFX/ReplacementMap");
    const TCHAR* MapObjectPath  = TEXT("/Game/FFX/ReplacementMap.ReplacementMap");
}

void UFFXReplacementSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Publish();
}

UFFXReplacementMap* UFFXReplacementSubsystem::GetMap()
{
    if (!Map)
    {
        Map = LoadObject<UFFXReplacementMap>(nullptr, MapObjectPath);
    }
    return Map;
}

void UFFXReplacementSubsystem::Publish()
{
    TArray<TPair<FString, FString>> Union;
    TArray<uint64> FieldEffectDefinitions;
    TArray<int32> SpellMagicIds;
    TArray<int32> BattleEffectKeys;

    if (const UFFXReplacementMap* Current = GetMap())
    {
        for (const FFFXReplacement& Replacement : Current->Replacements)
        {
            for (const FString& ShapeName : Replacement.ShapeNames)
            {
                Union.AddUnique(TPair<FString, FString>(Replacement.LevelName, ShapeName));
            }
        }

        // Bot: An empty shape name tells the mod to match every shape in the model.
        for (const FFFXActorReplacement& Replacement : Current->ActorReplacements)
        {
            if (Replacement.bEnabled) Union.AddUnique(TPair<FString, FString>(Replacement.Model, FString()));
        }

        for (const FFFXFieldEffectReplacement& Replacement : Current->FieldEffectReplacements)
        {
            if (!Replacement.bEnabled) continue;

            uint64 Definition;
            if (!FFXFieldEffectDefinition::TryParse(Replacement.Definition, Definition))
            {
                UE_LOG(LogTemp, Error,
                       TEXT("FFXBridge: [replacement] field effect replacement '%s' has definition '%s', not 16 hex digits; skipped."),
                       *Replacement.Name, *Replacement.Definition);
                continue;
            }
            FieldEffectDefinitions.AddUnique(Definition);
        }

        for (const FFFXSpellReplacement& Replacement : Current->SpellReplacements)
        {
            if (!Replacement.bEnabled) continue;

            if (Replacement.MagicId <= 0)
            {
                UE_LOG(LogTemp, Error, TEXT("FFXBridge: [replacement] spell replacement '%s' has no magic id; skipped."), *Replacement.Name);
                continue;
            }
            SpellMagicIds.AddUnique(Replacement.MagicId);
        }

        const FFFXBattleEffectRules BattleEffectRules = FFFXBattleEffectRules::Of(*Current);
        for (const FString& Problem : BattleEffectRules.Problems) UE_LOG(LogTemp, Error, TEXT("FFXBridge: [replacement] %s"), *Problem);
        BattleEffectRules.RulesByKey.GetKeys(BattleEffectKeys);
    }

    Channel.Publish(Union, FieldEffectDefinitions, SpellMagicIds, BattleEffectKeys);
    ++Revision;
}

#if WITH_EDITOR

bool UFFXReplacementSubsystem::AddToReplacement(
    const FString& Name, const FString& LevelName,
    const TArray<FString>& ShapeNames, const TArray<FSoftObjectPath>& ReplacedBy)
{
    UFFXReplacementMap* Target = GetOrCreateMap();
    if (!Target) return false;

    // Bot: A replacement's identity is (level, name) - every room may have its own "Skybox". A
    // selection of placed art alone carries no level, so it names a group by Name across rooms
    // and must be unambiguous.
    TArray<FFFXReplacement*> Candidates;
    for (FFFXReplacement& Candidate : Target->Replacements)
    {
        if (Candidate.Name != Name) continue;
        if (LevelName.IsEmpty() || Candidate.LevelName == LevelName) Candidates.Add(&Candidate);
    }

    if (LevelName.IsEmpty() && Candidates.Num() > 1)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("FFXBridge: [replacement] '%s' exists in %d rooms; select a proxy to say which."),
               *Name, Candidates.Num());
        return false;
    }

    FFFXReplacement* Replacement = Candidates.IsEmpty() ? nullptr : Candidates[0];

    if (!Replacement)
    {
        Replacement = &Target->Replacements.AddDefaulted_GetRef();
        Replacement->Name = Name;
        Replacement->LevelName = LevelName;
    }

    for (const FString& ShapeName : ShapeNames)
    {
        Replacement->ShapeNames.AddUnique(ShapeName);
    }
    for (const FSoftObjectPath& Actor : ReplacedBy)
    {
        Replacement->ReplacedBy.AddUnique(Actor);
    }

    SaveMap();
    Publish();
    return true;
}

void UFFXReplacementSubsystem::RemoveShapes(const FString& LevelName, const TArray<FString>& ShapeNames)
{
    UFFXReplacementMap* Target = GetMap();
    if (!Target) return;

    bool bChanged = false;
    for (FFFXReplacement& Replacement : Target->Replacements)
    {
        if (Replacement.LevelName != LevelName) continue;

        bChanged |= Replacement.ShapeNames.RemoveAll(
            [&ShapeNames](const FString& ShapeName) { return ShapeNames.Contains(ShapeName); }) > 0;
    }

    if (!bChanged) return;

    Target->Replacements.RemoveAll(
        [](const FFFXReplacement& Replacement) { return Replacement.ShapeNames.IsEmpty(); });

    SaveMap();
    Publish();
}

TArray<FString> UFFXReplacementSubsystem::ReplacementNames(const FString& LevelName)
{
    TArray<FString> Names;
    if (const UFFXReplacementMap* Current = GetMap())
    {
        for (const FFFXReplacement& Replacement : Current->Replacements)
        {
            if (LevelName.IsEmpty() || Replacement.LevelName == LevelName)
            {
                Names.Add(Replacement.Name);
            }
        }
    }
    return Names;
}

void UFFXReplacementSubsystem::SetActorReplacementsEnabled(const FString& Model, bool bEnabled)
{
    UFFXReplacementMap* Target = bEnabled ? GetOrCreateMap() : GetMap();
    if (!Target) return;

    bool bChanged = false;
    for (FFFXActorReplacement& Entry : Target->ActorReplacements)
    {
        if (Entry.Model != Model || Entry.bEnabled == bEnabled) continue;
        Entry.bEnabled = bEnabled;
        bChanged = true;
    }
    if (bEnabled && !Target->ActorReplacements.ContainsByPredicate([&Model](const FFFXActorReplacement& Entry) { return Entry.Model == Model; }))
    {
        Target->ActorReplacements.AddDefaulted_GetRef().Model = Model;
        bChanged = true;
    }
    if (!bChanged) return;

    SaveMap();
    Publish();
}

void UFFXReplacementSubsystem::SetBattleEffects(const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                                const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
{
    UFFXReplacementMap* Target = GetOrCreateMap();
    if (!Target) return;

    FFXBattleEffectRuleEdits::Join(Target->BattleEffectReplacements, Effects, Name, Niagara, ReplacedBy);
    SaveMap();
    Publish();
}

void UFFXReplacementSubsystem::AddBattleEffectStandIn(const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                                      const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
{
    UFFXReplacementMap* Target = GetOrCreateMap();
    if (!Target || !FFXBattleEffectRuleEdits::AddStandIn(Target->BattleEffectReplacements, Effects, Name, Niagara, ReplacedBy)) return;

    SaveMap();
    Publish();
}

void UFFXReplacementSubsystem::RemoveBattleEffectStandIn(const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                                         const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy)
{
    UFFXReplacementMap* Target = GetMap();
    if (!Target || !FFXBattleEffectRuleEdits::RemoveStandIn(Target->BattleEffectReplacements, Effects, Name, Niagara, ReplacedBy)) return;

    SaveMap();
    Publish();
}

void UFFXReplacementSubsystem::RemoveBattleEffects(const TArray<FFFXBattleEffectRuleKey>& Effects)
{
    UFFXReplacementMap* Target = GetMap();
    if (!Target || !FFXBattleEffectRuleEdits::Take(Target->BattleEffectReplacements, Effects)) return;

    SaveMap();
    Publish();
}

void UFFXReplacementSubsystem::AddActorReplacedBy(const FString& Model, const TSoftClassPtr<AActor>& ReplacedBy)
{
    UFFXReplacementMap* Target = GetOrCreateMap();
    if (!Target) return;

    TArray<FFFXActorReplacement>& Entries = Target->ActorReplacements;
    if (Entries.ContainsByPredicate([&](const FFFXActorReplacement& Entry) { return Entry.Model == Model && Entry.ReplacedBy == ReplacedBy; })) return;

    if (FFFXActorReplacement* Empty = Entries.FindByPredicate([&Model](const FFFXActorReplacement& Entry) { return Entry.Model == Model && Entry.ReplacedBy.IsNull(); }))
    {
        Empty->ReplacedBy = ReplacedBy;
    }
    else
    {
        const bool bAnyOfModel = Entries.ContainsByPredicate([&Model](const FFFXActorReplacement& Entry) { return Entry.Model == Model; });
        const bool bAnyEnabled = Entries.ContainsByPredicate([&Model](const FFFXActorReplacement& Entry) { return Entry.Model == Model && Entry.bEnabled; });
        FFFXActorReplacement& Added = Entries.AddDefaulted_GetRef();
        Added.Model      = Model;
        Added.ReplacedBy = ReplacedBy;
        Added.bEnabled   = !bAnyOfModel || bAnyEnabled;
    }

    SaveMap();
    Publish();
}

void UFFXReplacementSubsystem::RemoveActorReplacedBy(const FString& Model, const TSoftClassPtr<AActor>& ReplacedBy)
{
    UFFXReplacementMap* Target = GetMap();
    if (!Target) return;

    TArray<FFFXActorReplacement>& Entries = Target->ActorReplacements;
    bool bChanged = false;
    for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
    {
        if (Entries[Index].Model != Model || Entries[Index].ReplacedBy != ReplacedBy) continue;
        const int32 OfModel = Algo::CountIf(Entries, [&Model](const FFFXActorReplacement& Entry) { return Entry.Model == Model; });
        if (OfModel > 1) Entries.RemoveAt(Index);
        else             Entries[Index].ReplacedBy.Reset();
        bChanged = true;
    }
    if (!bChanged) return;

    SaveMap();
    Publish();
}

void UFFXReplacementSubsystem::AddFieldEffectReplacements(const TMap<FString, FString>& NamesByDefinition)
{
    UFFXReplacementMap* Target = GetOrCreateMap();
    if (!Target) return;

    TArray<FFFXFieldEffectReplacement>& Entries = Target->FieldEffectReplacements;
    bool bChanged = false;
    for (const TPair<FString, FString>& DefinitionName : NamesByDefinition)
    {
        const FString& Definition = DefinitionName.Key;

        bool bFound = false;
        for (FFFXFieldEffectReplacement& Entry : Entries)
        {
            if (Entry.Definition != Definition) continue;
            bFound = true;
            if (Entry.bEnabled) continue;
            Entry.bEnabled = true;
            bChanged = true;
        }
        if (bFound) continue;

        FFFXFieldEffectReplacement& Added = Entries.AddDefaulted_GetRef();
        Added.Definition = Definition;
        Added.Name       = DefinitionName.Value;
        bChanged = true;
    }
    if (!bChanged) return;

    SaveMap();
    Publish();
}

void UFFXReplacementSubsystem::RemoveFieldEffectReplacements(const TArray<FString>& Definitions)
{
    UFFXReplacementMap* Target = GetMap();
    if (!Target) return;

    const int32 Removed = Target->FieldEffectReplacements.RemoveAll(
        [&Definitions](const FFFXFieldEffectReplacement& Entry) { return Definitions.Contains(Entry.Definition); });
    if (Removed == 0) return;

    SaveMap();
    Publish();
}

UFFXReplacementMap* UFFXReplacementSubsystem::GetOrCreateMap()
{
    if (UFFXReplacementMap* Existing = GetMap()) return Existing;

    UPackage* Package = CreatePackage(MapPackagePath);
    Map = NewObject<UFFXReplacementMap>(Package, TEXT("ReplacementMap"), RF_Public | RF_Standalone);
    FAssetRegistryModule::AssetCreated(Map);
    SaveMap();
    return Map;
}

void UFFXReplacementSubsystem::SaveMap()
{
    if (!Map) return;

    UPackage* Package = Map->GetOutermost();
    Package->MarkPackageDirty();

    const FString FileName =
        FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());

    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Package, Map, *FileName, SaveArgs))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("FFXBridge: [replacement] save failed for %s (entries still applied this session)"),
               *Package->GetName());
    }
}

#endif
