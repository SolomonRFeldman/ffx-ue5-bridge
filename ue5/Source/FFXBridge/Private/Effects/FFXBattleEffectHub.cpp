#include "Effects/FFXBattleEffectHub.h"

#include "Effects/FFXEffectContextBuilder.h"
#include "Effects/FFXBattleEffectKey.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXActorSubsystem.h"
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
    Hits.KeepOnly(Present);
}

void UFFXBattleEffectHub::Follow(UFFXEffectRegistry& Registry, const FFFXBattleEffect& Effect)
{
    CollectHits(Effect);
    FFFXEffectState State{ FFXEffectContextBuilder::BattleEffect(Effect, Characters, *GetWorld()->GetSubsystem<UFFXActorSubsystem>()), Hits.Hits(Effect.Instance) };
    const FFFXEffectHandle Handle = Live.Publish(Registry, EFFXEffectFamily::BattleEffect, Effect.Instance, MoveTemp(State));

    TArray<FFFXWantedStandIn, TInlineAllocator<4>> Wanted;
    if (Characters.IsValidIndex(Effect.DrawnOn) && Characters[Effect.DrawnOn].Participant.bHasActor)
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
    const FFFXBattleCharacterRecord* Attacker = Characters.IsValidIndex(Effect.Attacker) ? &Characters[Effect.Attacker] : nullptr;
    const FFFXBattleCharacterRecord* DrawnOn = Characters.IsValidIndex(Effect.DrawnOn) ? &Characters[Effect.DrawnOn] : nullptr;
    const FString Body = DrawnOn
        ? FString::Printf(TEXT("height %.1f, width %.1f, size %.2f, %s, hover %.1f, ground %d, at %s, home %s, killed by %d%s"), DrawnOn->Height,
                          DrawnOn->Width, DrawnOn->SizeScale, DrawnOn->bFlying ? TEXT("flying") : TEXT("not flying"), DrawnOn->HoverHeight,
                          DrawnOn->Ground, *DrawnOn->Participant.RenderMatrix.GetOrigin().ToString(), DrawnOn->bHasHome ? *DrawnOn->Home.ToString() : TEXT("none"),
                          DrawnOn->KilledBy == 0xFF ? -1 : DrawnOn->KilledBy, DrawnOn->bOverkilled ? TEXT(" (overkill)") : TEXT(""))
        : FString(TEXT("not published"));

    UE_LOG(LogTemp, Log, TEXT("[battle-effects] %s (0x%02X)%s on chr %u%s (copy %d of %d; %s), attacker %s (weapon 0x%04X, elements 0x%02X), targets [%s]"),
           *FFXBattleEffectKey::Describe(Effect.Source, Effect.Role, Effect.EffNo),
           Effect.EffNo, RulesFor(Effect).IsEmpty() ? TEXT("") : TEXT(" (replaced)"),
           Effect.DrawnOn,
           DrawnOn && DrawnOn->Participant.bHasActor ? TEXT("") : TEXT(" (no model)"),
           Effect.Copy, Effect.CopyCount, *Body,
           Attacker ? *FString::FromInt(Effect.Attacker) : TEXT("none"), Attacker ? Attacker->WeaponModel : 0xFFFF, Attacker ? Attacker->WeaponElements : 0,
           *FString::Join(Targets, TEXT(", ")));
}

void UFFXBattleEffectHub::CollectHits(const FFFXBattleEffect& Effect)
{
    const UFFXActorSubsystem& Actors = *GetWorld()->GetSubsystem<UFFXActorSubsystem>();
    const int32 Before = Hits.Collect(Effect.Instance, Effect.HitCount, Effect.Hits,
                                      [&](const FFFXEffectHitRecord& Record) { return FFXEffectContextBuilder::Hit(Record, Characters, Actors); },
                                      [&Effect] { return FFXBattleEffectKey::Describe(Effect.Source, Effect.Role, Effect.EffNo); });
    if (!CVarLogBattleEffects.GetValueOnGameThread()) return;

    const TArray<FFFXEffectHit>& Collected = Hits.Hits(Effect.Instance);
    for (int32 Index = Before; Index < Collected.Num(); ++Index)
    {
        const FFFXEffectHit& Hit = Collected[Index];
        UE_LOG(LogTemp, Log, TEXT("[battle-effects] instance %d hit %d %s"), Effect.Instance, Hit.Number, *FFXEffectContextBuilder::DescribeHit(Hit));
    }
}
