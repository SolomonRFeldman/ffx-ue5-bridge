#include "Effects/FFXBattleEffectSpawner.h"

#include "Effects/FFXBattleEffectKey.h"
#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/World.h"
#include "GameState/FFXBattleEffect.h"
#include "GameState/FFXBattleRecords.h"
#include "GameState/FFXBattleSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleEffectSpawner)

namespace
{
    TAutoConsoleVariable<bool> CVarLogBattleEffects(
        TEXT("ffx.BattleEffects.Log"), false,
        TEXT("Logs every battle effect FFX plays once as it starts, with its file (battle common or a model's), effNo and the character it is on, and each hit FFX applies for it."));
}

bool UFFXBattleEffectSpawner::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFFXBattleEffectSpawner::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXBattleEffectSpawner, STATGROUP_Tickables);
}

void UFFXBattleEffectSpawner::Deinitialize()
{
    StandIns.DestroyAll();
    Super::Deinitialize();
}

void UFFXBattleEffectSpawner::Tick(float DeltaTime)
{
    if (!GetWorld()->HasBegunPlay()) return;

    const UFFXBattleSubsystem& Battle = *GetWorld()->GetSubsystem<UFFXBattleSubsystem>();
    UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    const bool bLog = CVarLogBattleEffects.GetValueOnGameThread();
    TSet<int32> Present;
    for (const UFFXBattleEffect* Playing : Battle.GetEffects())
    {
        const FFFXBattleEffectRecord& Effect = Playing->GetRecord();
        Present.Add(Effect.Instance);

        FFFXEffectState State{ FFXEffectContextBuilder::BattleEffect(*Playing, Battle) };
        if (bLog) DescribeOnce(Effect, State.Context);
        State.Hits = Hits.Follow(Effect.Instance, Effect.Hits, [&](const FFFXHitRecord& Hit)
        {
            const FFFXEffectHit Seen = FFXEffectContextBuilder::Hit(Hit, Battle);
            UE_CLOG(bLog, LogTemp, Log, TEXT("[battle-effects] instance %d hit %s"), Effect.Instance, *FFXEffectContextBuilder::DescribeHit(Seen));
            return Seen;
        });

        TArray<FFFXWantedStandIn, TInlineAllocator<4>> Wanted;
        if (State.Context.DrawnOn.bHasModel)
        {
            for (const FFFXEffectRule* Rule : RulesFor(Effect)) Wanted.Add({ Rule });
        }
        const FFFXEffectHandle Handle = Live.Publish(Registry, EFFXEffectFamily::BattleEffect, Effect.Instance, MoveTemp(State));
        StandIns.Keep(*GetWorld(), Effect.Instance, Wanted, Handle);
    }
    Described = Described.Intersect(Present);
    StandIns.RetireAllBut(Present);
    Live.EndAllBut(Registry, Present);
    Hits.KeepOnly(Present);
}

TArray<const FFFXEffectRule*> UFFXBattleEffectSpawner::RulesFor(const FFFXBattleEffectRecord& Effect)
{
    const TFFXEffectRules<int32>& Rules = UFFXReplacementSubsystem::Get().GetBattleEffectRules();
    TArray<const FFFXEffectRule*> Covering = Rules.Listing(FFXBattleEffectKey::RuleKeysOf(static_cast<uint16>(Effect.Source), Effect.Role, Effect.EffNo));
    Covering.RemoveAll([](const FFFXEffectRule* Rule) { return !Rule->SpawnsAnything(); });
    return Covering;
}

void UFFXBattleEffectSpawner::DescribeOnce(const FFFXBattleEffectRecord& Effect, const FFFXEffectContext& Context)
{
    if (Described.Contains(Effect.Instance)) return;
    Described.Add(Effect.Instance);

    const FFFXEffectCharacter& DrawnOn = Context.DrawnOn;
    const FFFXEffectCharacter& Attacker = Context.Attacker;
    UE_LOG(LogTemp, Log, TEXT("[battle-effects] instance %d: %s (0x%02X)%s on chr %d%s (copy %d of %d; height %.1f, width %.1f, size %.2f, %s, hover %.1f, ground %d, at %s, "
                              "home %s, killed by %d%s), attacker %d (weapon %s, elements 0x%02X), targets [%s]"),
           Effect.Instance, *FFXBattleEffectKey::Describe(static_cast<uint16>(Effect.Source), Effect.Role, Effect.EffNo), Effect.EffNo,
           RulesFor(Effect).IsEmpty() ? TEXT("") : TEXT(" (has stand-ins)"),
           Effect.DrawnOn, DrawnOn.bHasModel ? TEXT("") : TEXT(" (no model)"), Effect.Copy, Effect.CopyCount,
           DrawnOn.Height, DrawnOn.Width, DrawnOn.SizeScale, DrawnOn.bFlying ? TEXT("flying") : TEXT("not flying"), DrawnOn.HoverHeight, DrawnOn.Ground,
           *DrawnOn.Transform.GetLocation().ToString(), DrawnOn.bHasHome ? *DrawnOn.HomePosition.ToString() : TEXT("none"),
           DrawnOn.KilledBy, DrawnOn.bOverkilled ? TEXT(" (overkill)") : TEXT(""),
           Effect.Attacker, Attacker.WeaponModelPath.IsEmpty() ? TEXT("none") : *Attacker.WeaponModelPath, Attacker.WeaponElements,
           *FString::JoinBy(Effect.Targets, TEXT(", "), [](int32 Target) { return FString::FromInt(Target); }));
}
