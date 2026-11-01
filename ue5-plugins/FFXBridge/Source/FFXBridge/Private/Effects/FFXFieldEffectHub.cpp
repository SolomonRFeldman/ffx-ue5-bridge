#include "Effects/FFXFieldEffectHub.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Replacement/FFXFieldEffectDefinition.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "SceneCapture/FFXWorldTransform.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXFieldEffectHub)

bool UFFXFieldEffectHub::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFFXFieldEffectHub::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXFieldEffectHub, STATGROUP_Tickables);
}

void UFFXFieldEffectHub::Deinitialize()
{
    for (const TPair<FFFXFieldEffectEntryKey, TArray<FFXFieldEffectStandIn>>& Spawned : StandIns)
    {
        for (const FFXFieldEffectStandIn& StandIn : Spawned.Value) StandIn.DestroyNow();
    }
    StandIns.Reset();
    Super::Deinitialize();
}

void UFFXFieldEffectHub::Tick(float DeltaTime)
{
    RefreshRules();
    if (!Channel.TryRead(Snapshot)) return;

    TSet<FFFXFieldEffectEntryKey> Present;
    for (const FFFXFieldEffectInstance& Instance : Snapshot.Instances)
    {
        const FFFXFieldEffectEntryKey Key{ Snapshot.LevelName, Instance.Entry };
        Present.Add(Key);
        Follow(Key, Instance);
    }
    RetireAbsent(Present);
}

void UFFXFieldEffectHub::Follow(const FFFXFieldEffectEntryKey& Key, const FFFXFieldEffectInstance& Instance)
{
    const TArray<FFFXFieldEffectReplacement>* Rules = RulesByDefinition.Find(Instance.Definition);
    const int32 RuleCount = Rules && Instance.RunState == EFFXFieldEffectRunState::Running ? Rules->Num() : 0;

    TArray<FFXFieldEffectStandIn>* Shown = StandIns.Find(Key);
    if (RuleCount == 0)
    {
        if (!Shown) return;
        for (const FFXFieldEffectStandIn& StandIn : *Shown) Retire(Key, StandIn);
        StandIns.Remove(Key);
        return;
    }
    if (!Instance.bHasWorldMatrix) return;

    if (!Shown) Shown = &StandIns.Add(Key);
    const FTransform Transform = ToUnreal(Instance.WorldMatrix);
    for (int32 Index = 0; Index < RuleCount; ++Index)
    {
        const FFFXFieldEffectReplacement& Rule = (*Rules)[Index];
        if (Shown->IsValidIndex(Index) && (*Shown)[Index].IsSpawnedFrom(Rule))
        {
            (*Shown)[Index].Place(Transform);
            continue;
        }

        FFXFieldEffectStandIn Spawned = FFXFieldEffectStandIn::Spawn(*GetWorld(), Rule, Transform);
        if (Spawned.HoldsAnything())
        {
            UE_LOG(LogTemp, Log, TEXT("[field-effects] spawned '%s' for %s entry %d"), *Spawned.GetName(), *Key.LevelName, Key.Entry);
        }
        if (!Shown->IsValidIndex(Index))
        {
            Shown->Add(MoveTemp(Spawned));
            continue;
        }
        Retire(Key, (*Shown)[Index]);
        (*Shown)[Index] = MoveTemp(Spawned);
    }
    for (int32 Index = RuleCount; Index < Shown->Num(); ++Index) Retire(Key, (*Shown)[Index]);
    Shown->RemoveAt(RuleCount, Shown->Num() - RuleCount);
}

void UFFXFieldEffectHub::RetireAbsent(const TSet<FFFXFieldEffectEntryKey>& Present)
{
    for (auto It = StandIns.CreateIterator(); It; ++It)
    {
        if (Present.Contains(It->Key)) continue;
        for (const FFXFieldEffectStandIn& StandIn : It->Value) Retire(It->Key, StandIn);
        It.RemoveCurrent();
    }
}

void UFFXFieldEffectHub::Retire(const FFFXFieldEffectEntryKey& Key, const FFXFieldEffectStandIn& StandIn)
{
    if (StandIn.HoldsAnything())
    {
        UE_LOG(LogTemp, Log, TEXT("[field-effects] retired '%s' from %s entry %d"), *StandIn.GetName(), *Key.LevelName, Key.Entry);
    }
    StandIn.Retire();
}

void UFFXFieldEffectHub::RefreshRules()
{
    UFFXReplacementSubsystem* Replacements = GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>();
    if (Replacements->GetRevision() == IndexedRevision) return;

    IndexedRevision = Replacements->GetRevision();
    RulesByDefinition.Reset();

    const UFFXReplacementMap* Map = Replacements->GetMap();
    if (!Map) return;

    for (const FFFXFieldEffectReplacement& Rule : Map->FieldEffectReplacements)
    {
        const bool bSpawnsNiagara = !Rule.Niagara.IsNull();
        const bool bSpawnsActor   = !Rule.ReplacedBy.IsNull();
        if (!Rule.bEnabled || (!bSpawnsNiagara && !bSpawnsActor)) continue;

        if (bSpawnsNiagara && bSpawnsActor)
        {
            UE_LOG(LogTemp, Error, TEXT("[field-effects] '%s' (%s) sets both Niagara and Replaced By; nothing is spawned for it."),
                   *Rule.Name, *Rule.Definition);
            continue;
        }

        // Bot: UFFXReplacementSubsystem::Publish reports a malformed definition.
        uint64 Definition;
        if (!FFXFieldEffectDefinition::TryParse(Rule.Definition, Definition)) continue;

        RulesByDefinition.FindOrAdd(Definition).Add(Rule);
    }
}

FTransform UFFXFieldEffectHub::ToUnreal(const FMatrix& FieldMatrix)
{
    static const FMatrix FieldToUnreal = FFXWorldTransform::FieldPointMatrix();
    static const FMatrix UnrealToField = FieldToUnreal.Inverse();

    // Bot: Conjugated by the axis map, so its mirror cancels and the effect keeps FFX's own scale.
    return FTransform(UnrealToField * FieldMatrix * FieldToUnreal);
}
