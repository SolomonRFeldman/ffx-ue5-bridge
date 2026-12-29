#include "Effects/FFXLevelEffectHub.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXLevelEffectHub)

namespace
{
    TAutoConsoleVariable<bool> CVarLogLevelEffects(
        TEXT("ffx.LevelEffects.Log"), false,
        TEXT("Logs each fp entry of the room as FFX binds it to an actor's bone or unbinds it."));
}

bool UFFXLevelEffectHub::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFFXLevelEffectHub::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXLevelEffectHub, STATGROUP_Tickables);
}

void UFFXLevelEffectHub::Deinitialize()
{
    StandIns.DestroyAll();
    Super::Deinitialize();
}

void UFFXLevelEffectHub::Tick(float DeltaTime)
{
    if (!Bridge.IsFrameFresh(GetWorld()) || !Channel.TryRead(Snapshot)) return;

    UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    TSet<FFFXLevelEffectEntry> Present;
    for (const FFFXLevelEffectInstance& Instance : Snapshot.Instances)
    {
        const FFFXLevelEffectEntry Key{ Snapshot.LevelName, Instance.Entry };
        Present.Add(Key);
        Follow(Registry, Key, Instance);
    }
    StandIns.RetireAllBut(Present);
    Live.EndAllBut(Registry, Present);
    if (CVarLogLevelEffects.GetValueOnGameThread()) LogBindings();
}

void UFFXLevelEffectHub::LogBindings()
{
    TMap<FFFXLevelEffectEntry, TPair<int32, uint16>> Now;
    for (const FFFXLevelEffectInstance& Instance : Snapshot.Instances)
    {
        if (!Instance.bBoundToActor) continue;
        const FFFXLevelEffectEntry Key{ Snapshot.LevelName, Instance.Entry };
        const TPair<int32, uint16> Binding(Instance.BoundActor.ActorSlot, Instance.BoundBone);
        Now.Add(Key, Binding);
        const TPair<int32, uint16>* Was = LoggedBindings.Find(Key);
        if (Was && *Was == Binding) continue;
        UE_LOG(LogTemp, Log, TEXT("[level-effects] %s entry %d bound to actor slot %d, bone %u, at %s"), *Key.LevelName, Key.Entry,
               Binding.Key, Binding.Value, *Instance.BoundActor.RenderMatrix.GetOrigin().ToString());
    }
    for (const TPair<FFFXLevelEffectEntry, TPair<int32, uint16>>& Was : LoggedBindings)
    {
        if (!Now.Contains(Was.Key)) UE_LOG(LogTemp, Log, TEXT("[level-effects] %s entry %d unbound"), *Was.Key.LevelName, Was.Key.Entry);
    }
    LoggedBindings = MoveTemp(Now);
}

void UFFXLevelEffectHub::Follow(UFFXEffectRegistry& Registry, const FFFXLevelEffectEntry& Key, const FFFXLevelEffectInstance& Instance)
{
    FFFXEffectState State;
    State.Context = FFXEffectContextBuilder::LevelEffect(Key.LevelName, Instance, *GetWorld()->GetSubsystem<UFFXActorHub>());
    const FFFXLevelEffectDetails Entry = State.Context.LevelEffect;
    const FFFXEffectHandle Effect = Live.Publish(Registry, EFFXEffectFamily::LevelEffect, Key, MoveTemp(State));

    if (Entry.RunState != EFFXLevelEffectRunState::Running)
    {
        StandIns.Retire(Key);
        return;
    }
    if (!Entry.bHasTransform) return;

    TArray<FFFXWantedStandIn, TInlineAllocator<2>> Wanted;
    for (const FFFXEffectRule& Rule : UFFXReplacementSubsystem::Get().GetLevelEffectRules().At(Key))
    {
        if (Rule.SpawnsAnything()) Wanted.Add({ &Rule });
    }
    StandIns.Keep(*GetWorld(), Key, Wanted, Effect);
}
