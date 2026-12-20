#include "Effects/FFXFieldEffectHub.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXFieldEffectHub)

namespace
{
    TAutoConsoleVariable<bool> CVarLogFieldEffects(
        TEXT("ffx.FieldEffects.Log"), false,
        TEXT("Logs each fp entry of the room as FFX binds it to an actor's bone or unbinds it."));
}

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
    StandIns.DestroyAll();
    Super::Deinitialize();
}

void UFFXFieldEffectHub::Tick(float DeltaTime)
{
    if (!Bridge.IsFrameFresh(GetWorld()) || !Channel.TryRead(Snapshot)) return;

    UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    TSet<FFFXFieldEffectEntry> Present;
    for (const FFFXFieldEffectInstance& Instance : Snapshot.Instances)
    {
        const FFFXFieldEffectEntry Key{ Snapshot.LevelName, Instance.Entry };
        Present.Add(Key);
        Follow(Registry, Key, Instance);
    }
    StandIns.RetireAllBut(Present);
    Live.EndAllBut(Registry, Present);
    if (CVarLogFieldEffects.GetValueOnGameThread()) LogBindings();
}

void UFFXFieldEffectHub::LogBindings()
{
    TMap<FFFXFieldEffectEntry, TPair<int32, uint16>> Now;
    for (const FFFXFieldEffectInstance& Instance : Snapshot.Instances)
    {
        if (!Instance.bBoundToActor) continue;
        const FFFXFieldEffectEntry Key{ Snapshot.LevelName, Instance.Entry };
        const TPair<int32, uint16> Binding(Instance.BoundActor.ActorSlot, Instance.BoundBone);
        Now.Add(Key, Binding);
        const TPair<int32, uint16>* Was = LoggedBindings.Find(Key);
        if (Was && *Was == Binding) continue;
        UE_LOG(LogTemp, Log, TEXT("[field-effects] %s entry %d bound to actor slot %d, bone %u, at %s"), *Key.LevelName, Key.Entry,
               Binding.Key, Binding.Value, *Instance.BoundActor.RenderMatrix.GetOrigin().ToString());
    }
    for (const TPair<FFFXFieldEffectEntry, TPair<int32, uint16>>& Was : LoggedBindings)
    {
        if (!Now.Contains(Was.Key)) UE_LOG(LogTemp, Log, TEXT("[field-effects] %s entry %d unbound"), *Was.Key.LevelName, Was.Key.Entry);
    }
    LoggedBindings = MoveTemp(Now);
}

void UFFXFieldEffectHub::Follow(UFFXEffectRegistry& Registry, const FFFXFieldEffectEntry& Key, const FFFXFieldEffectInstance& Instance)
{
    FFFXEffectState State;
    State.Context = FFXEffectContextBuilder::FieldEffect(Key.LevelName, Instance, *GetWorld()->GetSubsystem<UFFXActorHub>());
    const FFFXFieldEffectDetails Entry = State.Context.FieldEffect;
    const FFFXEffectHandle Effect = Live.Publish(Registry, EFFXEffectFamily::FieldEffect, Key, MoveTemp(State));

    if (Entry.RunState != EFFXFieldEffectRunState::Running)
    {
        StandIns.Retire(Key);
        return;
    }
    if (!Entry.bHasTransform) return;

    TArray<FFFXWantedStandIn, TInlineAllocator<2>> Wanted;
    for (const FFFXEffectRule& Rule : UFFXReplacementSubsystem::Get().GetFieldEffectRules().At(Key))
    {
        if (Rule.SpawnsAnything()) Wanted.Add({ &Rule });
    }
    StandIns.Keep(*GetWorld(), Key, Wanted, Effect);
}
