#include "Effects/FFXFieldEffectHub.h"

#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Replacement/FFXFieldEffectDefinition.h"
#include "Replacement/FFXReplacementMap.h"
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
    for (const TPair<FFFXFieldEffectEntryKey, TArray<FFXEffectStandIn>>& Spawned : StandIns)
    {
        for (const FFXEffectStandIn& StandIn : Spawned.Value) StandIn.DestroyNow();
    }
    StandIns.Reset();
    Contexts.Reset();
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
    const TConstArrayView<FFFXFieldEffectStandInRule> Matching = Rules.Find(Instance.Definition);
    const int32 RuleCount = Instance.RunState == EFFXFieldEffectRunState::Running ? Matching.Num() : 0;

    TArray<FFXEffectStandIn>* Shown = StandIns.Find(Key);
    if (RuleCount == 0)
    {
        if (!Shown) return;
        for (const FFXEffectStandIn& StandIn : *Shown) Retire(Key, StandIn);
        StandIns.Remove(Key);
        Contexts.Remove(Key);
        return;
    }
    if (!Instance.bHasWorldMatrix) return;

    if (!Shown) Shown = &StandIns.Add(Key);
    const FTransform Transform = ToUnreal(Instance.WorldMatrix);
    const FFFXEffectContext Context = FFXEffectContextBuilder::FieldEffect(Key.LevelName, Instance);
    for (int32 Index = 0; Index < RuleCount; ++Index)
    {
        const FFFXEffectStandInSource& Source = Matching[Index].Source;
        if (Shown->IsValidIndex(Index) && (*Shown)[Index].IsSpawnedFrom(Source))
        {
            (*Shown)[Index].Place(Transform);
            (*Shown)[Index].SetContext(Context, false);
            continue;
        }

        FFXEffectStandIn Spawned = FFXEffectStandIn::Spawn(*GetWorld(), Source, Transform);
        Spawned.SetContext(Context, true);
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
    Contexts.Add(Key, Context);
}

void UFFXFieldEffectHub::RetireAbsent(const TSet<FFFXFieldEffectEntryKey>& Present)
{
    for (auto It = StandIns.CreateIterator(); It; ++It)
    {
        if (Present.Contains(It->Key)) continue;
        for (const FFXEffectStandIn& StandIn : It->Value) Retire(It->Key, StandIn);
        Contexts.Remove(It->Key);
        It.RemoveCurrent();
    }
}

void UFFXFieldEffectHub::Retire(const FFFXFieldEffectEntryKey& Key, const FFXEffectStandIn& StandIn)
{
    if (const FFFXEffectContext* Context = Contexts.Find(Key)) StandIn.NotifyEnded(*Context);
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
    Rules.Reset();

    const UFFXReplacementMap* Map = Replacements->GetMap();
    if (!Map) return;

    for (const FFFXFieldEffectReplacement& Rule : Map->FieldEffectReplacements)
    {
        // Bot: UFFXReplacementSubsystem::Publish reports a malformed definition.
        uint64 Definition;
        if (!Rule.bEnabled || !FFXFieldEffectDefinition::TryParse(Rule.Definition, Definition)) continue;

        Rules.Add(Definition, Rule.Definition, { { Rule.Name, Rule.Niagara, Rule.ReplacedBy } }, TEXT("[field-effects]"));
    }
}

FTransform UFFXFieldEffectHub::ToUnreal(const FMatrix& FieldMatrix)
{
    static const FMatrix FieldToUnreal = FFXWorldTransform::FieldPointMatrix();
    static const FMatrix UnrealToField = FieldToUnreal.Inverse();

    // Bot: Conjugated by the axis map, so its mirror cancels and the effect keeps FFX's own scale.
    return FTransform(UnrealToField * FieldMatrix * FieldToUnreal);
}
