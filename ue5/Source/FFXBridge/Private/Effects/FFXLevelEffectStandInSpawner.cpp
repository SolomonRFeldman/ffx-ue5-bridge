#include "Effects/FFXLevelEffectStandInSpawner.h"

#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXLevelEffect.h"
#include "GameState/FFXLevelSubsystem.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXLevelEffectStandInSpawner)

bool UFFXLevelEffectStandInSpawner::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFFXLevelEffectStandInSpawner::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXLevelEffectStandInSpawner, STATGROUP_Tickables);
}

void UFFXLevelEffectStandInSpawner::Deinitialize()
{
    StandIns.DestroyAll();
    Super::Deinitialize();
}

void UFFXLevelEffectStandInSpawner::Tick(float DeltaTime)
{
    if (!Bridge.IsFrameFresh(GetWorld())) return;

    UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    const TFFXEffectRules<FFFXLevelEffectEntry>& Rules = UFFXReplacementSubsystem::Get().GetLevelEffectRules();
    TSet<FFFXLevelEffectEntry> Present;
    for (UFFXLevelEffect* Effect : GetWorld()->GetSubsystem<UFFXLevelSubsystem>()->GetEffects())
    {
        const FFFXLevelEffectEntry Key{ Effect->GetLevelName(), Effect->GetEntry() };
        const TConstArrayView<FFFXEffectRule> Listed = Rules.At(Key);
        if (Listed.IsEmpty()) continue;

        Present.Add(Key);
        Follow(Registry, Key, *Effect, Listed);
    }
    StandIns.RetireAllBut(Present);
    Live.EndAllBut(Registry, Present);
}

void UFFXLevelEffectStandInSpawner::Follow(UFFXEffectRegistry& Registry, const FFFXLevelEffectEntry& Key, UFFXLevelEffect& Effect, TConstArrayView<FFFXEffectRule> Rules)
{
    FFFXEffectState State;
    State.Context = FFXEffectContextBuilder::LevelEffect(Effect);
    const FFFXEffectHandle Handle = Live.Publish(Registry, EFFXEffectFamily::LevelEffect, Key, MoveTemp(State));

    if (Effect.GetRunState() != EFFXLevelEffectRunState::Running)
    {
        StandIns.Retire(Key);
        return;
    }
    if (FTransform Transform; !Effect.TryGetTransform(Transform)) return;

    TArray<FFFXWantedStandIn, TInlineAllocator<2>> Wanted;
    for (const FFFXEffectRule& Rule : Rules)
    {
        if (Rule.SpawnsAnything()) Wanted.Add({ &Rule });
    }
    StandIns.Keep(*GetWorld(), Key, Wanted, Handle);
}
