#include "Effects/FFXSpellHub.h"

#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSpellHub)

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
    if (!Bridge.IsFrameFresh(GetWorld()) || !Channel.TryRead(Casts)) return;

    UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    TSet<TPair<uint8, int32>> PresentCasts;
    TSet<FFFXSpellStandInKey> Present;
    for (const FFFXSpellCast& Cast : Casts)
    {
        const TPair<uint8, int32> CastKey(Cast.Caster.Chr, Cast.Counter);
        PresentCasts.Add(CastKey);
        const FFFXEffectHandle Effect = Live.Publish(Registry, EFFXEffectFamily::Spell, CastKey,
                                                     FFFXEffectState{ FFXEffectContextBuilder::Spell(Cast), {} });

        for (const FFFXBattleParticipant& Target : Cast.Targets) Follow(Cast, Effect, Target, Present);
    }
    StandIns.RetireAllBut(Present);
    Live.EndAllBut(Registry, PresentCasts);
}

void UFFXSpellHub::Follow(const FFFXSpellCast& Cast, const FFFXEffectHandle& Effect, const FFFXBattleParticipant& Target, TSet<FFFXSpellStandInKey>& Present)
{
    const FFFXSpellStandInKey Key{ Cast.Caster.Chr, Cast.Counter, Target.Chr };
    Present.Add(Key);

    TArray<FFFXWantedStandIn, TInlineAllocator<2>> Wanted;
    if (Target.bHasActor)
    {
        for (const FFFXEffectRule& Rule : GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->GetSpellRules().At(Cast.MagicId))
        {
            if (Rule.Spawns()) Wanted.Add({ &Rule, Target.Chr });
        }
    }
    if (!Wanted.IsEmpty()) UnmappedPoints.ReportOnce(*GetWorld(), Target, TEXT("[spells]"));
    StandIns.Keep(*GetWorld(), Key, Wanted, Effect);
}
