#include "Replacement/FFXReplacementSubsystem.h"

#include "Replacement/FFXReplacementMap.h"

#if WITH_EDITOR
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
    TMap<FString, TArray<uint16>> FieldEffectEntriesByLevel;
    FieldEffectRules  = {};
    SpellRules        = {};
    BattleEffectRules = {};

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

        FieldEffectRules  = FFXEffectRules::FieldEffects(*Current);
        SpellRules        = FFXEffectRules::Spells(*Current);
        BattleEffectRules = FFXEffectRules::BattleEffects(*Current);
        for (const TArray<FString>* Problems : { &FieldEffectRules.Problems, &SpellRules.Problems, &BattleEffectRules.Problems })
        {
            for (const FString& Problem : *Problems) UE_LOG(LogTemp, Error, TEXT("FFXBridge: [replacement] %s"), *Problem);
        }
    }

    for (const FFFXFieldEffectEntry& Entry : FieldEffectRules.EnabledKeys())
    {
        FieldEffectEntriesByLevel.FindOrAdd(Entry.LevelName).Add(static_cast<uint16>(Entry.Entry));
    }
    Channel.Publish(Union, FieldEffectEntriesByLevel, SpellRules.EnabledKeys(), BattleEffectRules.EnabledKeys());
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

void UFFXReplacementSubsystem::EditMap(TFunctionRef<bool(UFFXReplacementMap&)> Edit)
{
    // Bot: With no map yet, the edit runs on a scratch map first, so one that changes nothing creates no asset.
    if (!GetMap() && !Edit(*NewObject<UFFXReplacementMap>())) return;

    UFFXReplacementMap* Target = GetOrCreateMap();
    if (!Target || !Edit(*Target)) return;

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
