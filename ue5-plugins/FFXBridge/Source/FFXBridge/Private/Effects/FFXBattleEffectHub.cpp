#include "Effects/FFXBattleEffectHub.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Effects/FFXEffectContextBuilder.h"
#include "Effects/FFXBattleEffectKey.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleEffectHub)

namespace
{
    TAutoConsoleVariable<bool> CVarLogBattleEffects(
        TEXT("ffx.BattleEffects.Log"), false,
        TEXT("Logs every battle effect FFX plays once as it starts, with its file (battle common or a model's), effNo and the character it is on."));
}

bool UFFXBattleEffectHub::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFFXBattleEffectHub::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXBattleEffectHub, STATGROUP_Tickables);
}

void UFFXBattleEffectHub::Deinitialize()
{
    StandIns.DestroyAll();
    Super::Deinitialize();
}

void UFFXBattleEffectHub::Tick(float DeltaTime)
{
    if (!Bridge.IsFrameFresh(GetWorld()) || !Channel.TryRead(Effects, Characters)) return;

    UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    TSet<int32> Present;
    for (const FFFXBattleEffect& Effect : Effects)
    {
        Present.Add(Effect.Instance);
        if (CVarLogBattleEffects.GetValueOnGameThread()) DescribeOnce(Effect);
        Follow(Registry, Effect);
    }
    Described = Described.Intersect(Present);
    StandIns.RetireAllBut(Present);
    Live.EndAllBut(Registry, Present);
    for (auto It = CollectedHitCount.CreateIterator(); It; ++It)
    {
        if (!Present.Contains(It->Key)) It.RemoveCurrent();
    }
    for (auto It = HitsByInstance.CreateIterator(); It; ++It)
    {
        if (!Present.Contains(It->Key)) It.RemoveCurrent();
    }
}

void UFFXBattleEffectHub::Follow(UFFXEffectRegistry& Registry, const FFFXBattleEffect& Effect)
{
    CollectHits(Effect);
    FFFXEffectState State{ FFXEffectContextBuilder::BattleEffect(Effect, Characters, *GetWorld()->GetSubsystem<UFFXActorHub>()), HitsByInstance.FindRef(Effect.Instance) };
    const FFFXEffectHandle Handle = Live.Publish(Registry, EFFXEffectFamily::BattleEffect, Effect.Instance, MoveTemp(State));

    TArray<FFFXWantedStandIn, TInlineAllocator<4>> Wanted;
    if (Effect.Anchor.bHasActor)
    {
        for (const FFFXEffectRule* Rule : RulesFor(Effect)) Wanted.Add({ Rule });
    }
    StandIns.Keep(*GetWorld(), Effect.Instance, Wanted, Handle);
}

TArray<const FFFXEffectRule*> UFFXBattleEffectHub::RulesFor(const FFFXBattleEffect& Effect)
{
    const TFFXEffectRules<int32>& Rules = UFFXReplacementSubsystem::Get().GetBattleEffectRules();
    TArray<const FFFXEffectRule*> Covering = Rules.Listing(FFXBattleEffectKey::RuleKeysOf(Effect.Source, Effect.Role, Effect.EffNo));
    Covering.RemoveAll([](const FFFXEffectRule* Rule) { return !Rule->SpawnsAnything(); });
    return Covering;
}

void UFFXBattleEffectHub::DescribeOnce(const FFFXBattleEffect& Effect)
{
    if (Described.Contains(Effect.Instance)) return;
    Described.Add(Effect.Instance);

    TArray<FString> Targets;
    for (const uint8 Target : Effect.Targets) Targets.Add(FString::FromInt(Target));
    const FFFXBattleEffectCharacter* Attacker = Characters.IsValidIndex(Effect.Attacker) ? &Characters[Effect.Attacker] : nullptr;
    const FFFXBattleEffectCharacter* DrawnOn = Characters.IsValidIndex(Effect.Anchor.Chr) ? &Characters[Effect.Anchor.Chr] : nullptr;
    const FString Body = DrawnOn
        ? FString::Printf(TEXT("height %.1f, width %.1f, size %.2f, %s, hover %.1f, ground %d"), DrawnOn->Height, DrawnOn->Width, DrawnOn->SizeScale,
                          DrawnOn->bFlying ? TEXT("flying") : TEXT("not flying"), DrawnOn->HoverHeight, DrawnOn->Ground)
        : FString(TEXT("not published"));

    UE_LOG(LogTemp, Log, TEXT("[battle-effects] %s (0x%02X)%s on chr %u%s (copy %d of %d; %s), attacker %s (weapon 0x%04X, elements 0x%02X), targets [%s]"),
           *FFXBattleEffectKey::Describe(Effect.Source, Effect.Role, Effect.EffNo),
           Effect.EffNo, RulesFor(Effect).IsEmpty() ? TEXT("") : TEXT(" (replaced)"),
           Effect.Anchor.Chr,
           Effect.Anchor.bHasActor ? TEXT("") : TEXT(" (no model)"),
           Effect.Copy, Effect.CopyCount, *Body,
           Attacker ? *FString::FromInt(Effect.Attacker) : TEXT("none"), Attacker ? Attacker->WeaponModel : 0xFFFF, Attacker ? Attacker->WeaponElements : 0,
           *FString::Join(Targets, TEXT(", ")));
}

void UFFXBattleEffectHub::CollectHits(const FFFXBattleEffect& Effect)
{
    uint32& Collected = CollectedHitCount.FindOrAdd(Effect.Instance);
    if (!Effect.Hits.IsEmpty() && Effect.Hits[0].Number > Collected)
    {
        UE_LOG(LogTemp, Warning, TEXT("[battle-effects] %s applied %u hits in one tick, more than the channel holds; its stand-in misses hits %u-%u."),
               *FFXBattleEffectKey::Describe(Effect.Source, Effect.Role, Effect.EffNo), Effect.HitCount - Collected, Collected, Effect.Hits[0].Number - 1);
    }
    const bool bLog = CVarLogBattleEffects.GetValueOnGameThread();
    for (const FFFXBattleEffectHitRecord& Record : Effect.Hits)
    {
        if (Record.Number < Collected) continue;
        const FFFXEffectHit Hit = FFXEffectContextBuilder::BattleEffectHit(Record, Characters, *GetWorld()->GetSubsystem<UFFXActorHub>());
        if (bLog)
        {
            UE_LOG(LogTemp, Log, TEXT("[battle-effects] instance %d hit %d on chr %d: reaction %d, outcome %d, hp %d%s, mp %d%s, ctb %d%s"),
                   Effect.Instance, Hit.Number, Hit.Target.Chr, Hit.Reaction, Hit.Outcome, Hit.HpDamage, Hit.bDamagesHp ? TEXT("") : TEXT(" (unset)"),
                   Hit.MpDamage, Hit.bDamagesMp ? TEXT("") : TEXT(" (unset)"), Hit.CtbDamage, Hit.bDamagesCtb ? TEXT("") : TEXT(" (unset)"));
        }
        HitsByInstance.FindOrAdd(Effect.Instance).Add(Hit);
    }
    Collected = Effect.HitCount;
}
