#include "Effects/FFXSpellHub.h"

#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXActorSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSpellHub)

namespace
{
    TAutoConsoleVariable<bool> CVarLogSpells(
        TEXT("ffx.Spells.Log"), false,
        TEXT("Logs each hit FFX applies for a spell cast, with the caster, target and damage."));
}

bool UFFXSpellHub::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFFXSpellHub::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXSpellHub, STATGROUP_Tickables);
}

void UFFXSpellHub::Deinitialize()
{
    StandIns.DestroyAll();
    Super::Deinitialize();
}

void UFFXSpellHub::Tick(float DeltaTime)
{
    if (!Bridge.IsFrameFresh(GetWorld()) || !Channel.TryRead(Casts, Characters)) return;

    UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    const UFFXActorSubsystem& Actors = *GetWorld()->GetSubsystem<UFFXActorSubsystem>();
    TSet<TPair<uint8, int32>> PresentCasts;
    TSet<FFFXSpellStandInKey> Present;
    for (const FFFXSpellCast& Cast : Casts)
    {
        const TPair<uint8, int32> CastKey(Cast.Caster, Cast.Counter);
        PresentCasts.Add(CastKey);
        const int32 Before = Hits.Collect(CastKey, Cast.HitCount, Cast.Hits,
                                          [&](const FFFXEffectHitRecord& Record) { return FFXEffectContextBuilder::Hit(Record, Characters, Actors); },
                                          [&Cast] { return FString::Printf(TEXT("spell %d"), Cast.MagicId); });
        if (CVarLogSpells.GetValueOnGameThread()) LogHits(Cast, Before);
        const FFFXEffectHandle Effect = Live.Publish(Registry, EFFXEffectFamily::Spell, CastKey,
                                                     FFFXEffectState{ FFXEffectContextBuilder::Spell(Cast, Characters, Actors), Hits.Hits(CastKey) });

        for (const uint8 Target : Cast.Targets) Follow(Cast, Effect, Target, Present);
    }
    StandIns.RetireAllBut(Present);
    Live.EndAllBut(Registry, PresentCasts);
    Hits.KeepOnly(PresentCasts);
}

void UFFXSpellHub::Follow(const FFFXSpellCast& Cast, const FFFXEffectHandle& Effect, uint8 Target, TSet<FFFXSpellStandInKey>& Present)
{
    const FFFXSpellStandInKey Key{ Cast.Caster, Cast.Counter, Target };
    Present.Add(Key);

    TArray<FFFXWantedStandIn, TInlineAllocator<2>> Wanted;
    if (Characters.IsValidIndex(Target) && Characters[Target].Participant.bHasActor)
    {
        for (const FFFXEffectRule& Rule : UFFXReplacementSubsystem::Get().GetSpellRules().At(Cast.MagicId))
        {
            if (Rule.SpawnsAnything()) Wanted.Add({ &Rule, Target });
        }
    }
    StandIns.Keep(*GetWorld(), Key, Wanted, Effect);
}

void UFFXSpellHub::LogHits(const FFFXSpellCast& Cast, int32 From) const
{
    const TArray<FFFXEffectHit>& Collected = Hits.Hits(TPair<uint8, int32>(Cast.Caster, Cast.Counter));
    for (int32 Index = From; Index < Collected.Num(); ++Index)
    {
        const FFFXEffectHit& Hit = Collected[Index];
        UE_LOG(LogTemp, Log, TEXT("[spells] spell %d by chr %u (cast %d, phase %d) hit %d %s"),
               Cast.MagicId, Cast.Caster, Cast.Counter, static_cast<int32>(Cast.Phase), Hit.Number, *FFXEffectContextBuilder::DescribeHit(Hit));
    }
}
