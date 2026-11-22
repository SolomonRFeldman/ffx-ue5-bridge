#include "Effects/FFXFieldEffectHub.h"

#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Replacement/FFXReplacementSubsystem.h"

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
}

void UFFXFieldEffectHub::Follow(UFFXEffectRegistry& Registry, const FFFXFieldEffectEntry& Key, const FFFXFieldEffectInstance& Instance)
{
    FFFXEffectState State;
    State.Context = FFXEffectContextBuilder::FieldEffect(Key.LevelName, Instance);
    const FFFXFieldEffectDetails Entry = State.Context.FieldEffect;
    const FFFXEffectHandle Effect = Live.Publish(Registry, EFFXEffectFamily::FieldEffect, Key, MoveTemp(State));

    if (Entry.RunState != EFFXFieldEffectRunState::Running)
    {
        StandIns.Retire(Key);
        return;
    }
    if (!Entry.bHasTransform) return;

    TArray<FFFXWantedStandIn, TInlineAllocator<2>> Wanted;
    for (const FFFXEffectRule& Rule : GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->GetFieldEffectRules().At(Key))
    {
        if (Rule.Spawns()) Wanted.Add({ &Rule });
    }
    StandIns.Keep(*GetWorld(), Key, Wanted, Effect);
}
