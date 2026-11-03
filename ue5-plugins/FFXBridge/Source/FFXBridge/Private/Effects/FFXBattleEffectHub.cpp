#include "Effects/FFXBattleEffectHub.h"

#include "Effects/FFXEffectContextBuilder.h"
#include "Effects/FFXBattleEffectKey.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Replacement/FFXBattleEffectRules.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "SceneCapture/FFXWorldTransform.h"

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
    for (const TPair<int32, TArray<FFXEffectStandIn>>& Spawned : StandIns)
    {
        for (const FFXEffectStandIn& StandIn : Spawned.Value) StandIn.DestroyNow();
    }
    StandIns.Reset();
    Super::Deinitialize();
}

void UFFXBattleEffectHub::Tick(float DeltaTime)
{
    RefreshRules();
    if (!Channel.TryRead(Effects, Characters)) return;

    TSet<int32> Present;
    for (const FFFXBattleEffect& Effect : Effects)
    {
        Present.Add(Effect.Instance);
        if (CVarLogBattleEffects.GetValueOnGameThread()) DescribeOnce(Effect);
        Follow(Effect);
    }
    Described = Described.Intersect(Present);
    RetireAbsent(Present);
    for (auto It = DeliveredHits.CreateIterator(); It; ++It)
    {
        if (!Present.Contains(It->Key)) It.RemoveCurrent();
    }
}

void UFFXBattleEffectHub::Follow(const FFFXBattleEffect& Effect)
{
    TArray<TPair<int32, const FFFXBattleEffectStandInRule*>, TInlineAllocator<4>> Covering;
    if (Effect.Anchor.bHasActor) Covering = RulesFor(Effect);

    TArray<FFXEffectStandIn>* Shown = StandIns.Find(Effect.Instance);
    if (Covering.IsEmpty())
    {
        if (Shown)
        {
            for (const FFXEffectStandIn& StandIn : *Shown) Retire(Effect.Instance, StandIn);
            StandIns.Remove(Effect.Instance);
            Contexts.Remove(Effect.Instance);
        }
        DeliverHits(Effect, FFFXEffectContext(), {});
        return;
    }

    if (!Shown) Shown = &StandIns.Add(Effect.Instance);
    const FFFXEffectContext Context = FFXEffectContextBuilder::BattleEffect(Effect, Characters);
    for (int32 Index = 0; Index < Covering.Num(); ++Index)
    {
        const int32 Key = Covering[Index].Key;
        const FFFXBattleEffectStandInRule& Rule = *Covering[Index].Value;
        const FTransform Transform = Placer.Place(*GetWorld(), Effect.Anchor, Rule.Anchor, TEXT("[battle-effects]"));

        // Bot: Until FFX has stretched a ribbon, a zero-width one at the anchor rather than a system's default of the world origin.
        const FFFXEffectTrail Trail = Effect.bHasTrail
            ? FFFXEffectTrail{ FFXWorldTransform::PointMatrix().TransformPosition(Effect.TrailStart),
                               FFXWorldTransform::PointMatrix().TransformPosition(Effect.TrailEnd),
                               FLinearColor(Effect.TrailColour.R / 128.f, Effect.TrailColour.G / 128.f, Effect.TrailColour.B / 128.f, Effect.TrailColour.A / 128.f) }
            : FFFXEffectTrail{ Transform.GetLocation(), Transform.GetLocation() };

        if (Shown->IsValidIndex(Index) && (*Shown)[Index].IsSpawnedFrom(Rule.Source))
        {
            (*Shown)[Index].Place(Transform);
            (*Shown)[Index].SetTrail(Trail);
            (*Shown)[Index].SetContext(Context, false);
            continue;
        }

        FFXEffectStandIn Spawned = FFXEffectStandIn::Spawn(*GetWorld(), Rule.Source, Transform);
        Spawned.SetTrail(Trail);
        Spawned.SetContext(Context, true);
        if (Spawned.HoldsAnything())
        {
            UE_LOG(LogTemp, Log, TEXT("[battle-effects] spawned '%s' on chr %u at %s for %s, by the rule for %s"),
                   *Spawned.GetName(), Effect.Anchor.Chr, *UEnum::GetDisplayValueAsText(Rule.Anchor).ToString(),
                   *FFXBattleEffectKey::Describe(Effect.Source, Effect.Role, Effect.EffNo), *FFXBattleEffectKey::DescribeRuleKey(Key));
        }
        if (!Shown->IsValidIndex(Index))
        {
            Shown->Add(MoveTemp(Spawned));
            continue;
        }
        Retire(Effect.Instance, (*Shown)[Index]);
        (*Shown)[Index] = MoveTemp(Spawned);
    }
    for (int32 Index = Covering.Num(); Index < Shown->Num(); ++Index) Retire(Effect.Instance, (*Shown)[Index]);
    Shown->RemoveAt(Covering.Num(), Shown->Num() - Covering.Num());
    DeliverHits(Effect, Context, *Shown);
    Contexts.Add(Effect.Instance, Context);
}

TArray<TPair<int32, const FFFXBattleEffectStandInRule*>, TInlineAllocator<4>> UFFXBattleEffectHub::RulesFor(const FFFXBattleEffect& Effect) const
{
    TArray<TPair<int32, const FFFXBattleEffectStandInRule*>, TInlineAllocator<4>> Covering;
    for (const int32 Key : FFXBattleEffectKey::RuleKeysOf(Effect.Source, Effect.Role, Effect.EffNo))
    {
        for (const FFFXBattleEffectStandInRule& Rule : Rules.Find(Key))
        {
            const bool bListed = Covering.ContainsByPredicate([&Rule](const TPair<int32, const FFFXBattleEffectStandInRule*>& Added)
            {
                return Added.Value->RuleIndex == Rule.RuleIndex;
            });
            if (!bListed) Covering.Emplace(Key, &Rule);
        }
    }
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

void UFFXBattleEffectHub::RetireAbsent(const TSet<int32>& Present)
{
    for (auto It = StandIns.CreateIterator(); It; ++It)
    {
        if (Present.Contains(It->Key)) continue;
        for (const FFXEffectStandIn& StandIn : It->Value) Retire(It->Key, StandIn);
        Contexts.Remove(It->Key);
        It.RemoveCurrent();
    }
}

void UFFXBattleEffectHub::DeliverHits(const FFFXBattleEffect& Effect, const FFFXEffectContext& Context, TConstArrayView<FFXEffectStandIn> Shown)
{
    uint32& Delivered = DeliveredHits.FindOrAdd(Effect.Instance);
    if (!Effect.Hits.IsEmpty() && Effect.Hits[0].Number > Delivered)
    {
        UE_LOG(LogTemp, Warning, TEXT("[battle-effects] %s applied %u hits in one tick, more than the channel holds; its stand-in misses hits %u-%u."),
               *FFXBattleEffectKey::Describe(Effect.Source, Effect.Role, Effect.EffNo), Effect.HitCount - Delivered, Delivered, Effect.Hits[0].Number - 1);
    }
    const bool bLog = CVarLogBattleEffects.GetValueOnGameThread();
    for (const FFFXBattleEffectHitRecord& Record : Effect.Hits)
    {
        if (Record.Number < Delivered || (Shown.IsEmpty() && !bLog)) continue;
        const FFFXEffectHit Hit = FFXEffectContextBuilder::BattleEffectHit(Record, Characters);
        if (bLog)
        {
            UE_LOG(LogTemp, Log, TEXT("[battle-effects] instance %d hit %d on chr %d: reaction %d, outcome %d, hp %d%s, mp %d%s, ctb %d%s"),
                   Effect.Instance, Hit.Number, Hit.Target.Chr, Hit.Reaction, Hit.Outcome, Hit.HpDamage, Hit.bDamagesHp ? TEXT("") : TEXT(" (unset)"),
                   Hit.MpDamage, Hit.bDamagesMp ? TEXT("") : TEXT(" (unset)"), Hit.CtbDamage, Hit.bDamagesCtb ? TEXT("") : TEXT(" (unset)"));
        }
        for (const FFXEffectStandIn& StandIn : Shown) StandIn.NotifyHit(Context, Hit);
    }
    Delivered = Effect.HitCount;
}

void UFFXBattleEffectHub::Retire(int32 Instance, const FFXEffectStandIn& StandIn)
{
    if (const FFFXEffectContext* Context = Contexts.Find(Instance)) StandIn.NotifyEnded(*Context);
    if (StandIn.HoldsAnything())
    {
        UE_LOG(LogTemp, Log, TEXT("[battle-effects] retired '%s' (instance %d)"), *StandIn.GetName(), Instance);
    }
    StandIn.Retire();
}

void UFFXBattleEffectHub::RefreshRules()
{
    UFFXReplacementSubsystem* Replacements = GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>();
    if (Replacements->GetRevision() == IndexedRevision) return;

    IndexedRevision = Replacements->GetRevision();
    Rules.Reset();

    const UFFXReplacementMap* Map = Replacements->GetMap();
    if (!Map) return;

    for (int32 RuleIndex = 0; RuleIndex < Map->BattleEffectReplacements.Num(); ++RuleIndex)
    {
        const FFFXBattleEffectReplacement& Rule = Map->BattleEffectReplacements[RuleIndex];
        if (!Rule.bEnabled) continue;

        // Bot: UFFXReplacementSubsystem::Publish reports the effects no key can be made of.
        TArray<int32> Keys;
        for (const FFFXBattleEffectRuleKey& Effect : Rule.Effects)
        {
            int32 Key;
            if (FFXBattleEffectKey::TryPack(Effect, Key)) Keys.AddUnique(Key);
        }
        Rules.Add(Keys, FString::Printf(TEXT("%d effects"), Keys.Num()), FFFXBattleEffectStandInRule{ { Rule.Name, Rule.Niagara, Rule.ReplacedBy }, Rule.Anchor, RuleIndex }, TEXT("[battle-effects]"));
    }
}
