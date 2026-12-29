#include "Effects/FFXEffectRegistry.h"

#include "GameFramework/Actor.h"
#include "GameState/FFXLevelEffect.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXEffectRegistry)

namespace
{
    void PlaceOn(FFFXEffectContext& Context, int32 Chr)
    {
        if (const FFFXEffectCharacter* Target = Context.Targets.FindByPredicate([Chr](const FFFXEffectCharacter& Each) { return Each.Chr == Chr; }))
        {
            Context.bHasDrawnOn = true;
            Context.DrawnOn = *Target;
        }
    }
}

bool UFFXEffectRegistry::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

// Bot: The contexts name objects, which must last as long as the effect.
void UFFXEffectRegistry::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
    Super::AddReferencedObjects(InThis, Collector);
    UFFXEffectRegistry* This = CastChecked<UFFXEffectRegistry>(InThis);
    const auto Add = [&Collector, This](FFFXEffectState& State)
    {
        Collector.AddPropertyReferencesWithStructARO(FFFXEffectContext::StaticStruct(), &State.Context, This);
    };
    for (TPair<FFFXEffectHandle, FLiveEffect>& Live : This->LiveEffects) Add(Live.Value.State);
    for (TPair<TWeakObjectPtr<const AActor>, FBinding>& Bound : This->Bindings) Add(Bound.Value.PlacedState);
}

FFFXEffectHandle UFFXEffectRegistry::GetBoundEffect(const AActor* Actor) const
{
    const FBinding* Binding = Bindings.Find(Actor);
    return Binding ? Binding->Effect : FFFXEffectHandle();
}

const FFFXEffectState* UFFXEffectRegistry::GetBoundState(const AActor* Actor) const
{
    const FBinding* Binding = Bindings.Find(Actor);
    const FLiveEffect* Live = Binding ? LiveEffects.Find(Binding->Effect) : nullptr;
    if (!Live) return nullptr;
    if (Binding->PlacedOn == INDEX_NONE) return &Live->State;

    if (Binding->PlacedRevision != Live->Revision)
    {
        Binding->PlacedState = Live->State;
        PlaceOn(Binding->PlacedState.Context, Binding->PlacedOn);
        Binding->PlacedRevision = Live->Revision;
    }
    return &Binding->PlacedState;
}

const FFFXEffectState* UFFXEffectRegistry::GetState(const FFFXEffectHandle& Effect) const
{
    const FLiveEffect* Live = LiveEffects.Find(Effect);
    return Live ? &Live->State : nullptr;
}

TArray<AActor*> UFFXEffectRegistry::GetStandIns(const FFFXEffectHandle& Effect, TOptional<EFFXStandInRole> Role) const
{
    TArray<AActor*> Found;
    for (const TPair<TWeakObjectPtr<const AActor>, FBinding>& Bound : Bindings)
    {
        AActor* StandIn = const_cast<AActor*>(Bound.Key.Get());
        if (StandIn && Bound.Value.Effect == Effect && (!Role || Bound.Value.bReplaces == (*Role == EFFXStandInRole::Replaces))) Found.Add(StandIn);
    }
    return Found;
}

FFFXEffectHandle UFFXEffectRegistry::FindLevelEffect(const UFFXLevelEffect& LevelEffect) const
{
    const TArray<FFFXEffectHandle> Found = Matching([&LevelEffect](const FFFXEffectHandle&, const FFFXEffectContext& Context)
    {
        return Context.LevelEffect == &LevelEffect;
    });
    return Found.IsEmpty() ? FFFXEffectHandle() : Found[0];
}

TArray<FFFXEffectHandle> UFFXEffectRegistry::GetSpells(int32 MagicId) const
{
    return Matching([MagicId](const FFFXEffectHandle& Effect, const FFFXEffectContext& Context)
    {
        return Effect.Family == EFFXEffectFamily::Spell && Context.Spell.MagicId == MagicId;
    });
}

TArray<FFFXEffectHandle> UFFXEffectRegistry::GetBattleEffects(const FString& Source, int32 EffNo) const
{
    return Matching([&Source, EffNo](const FFFXEffectHandle& Effect, const FFFXEffectContext& Context)
    {
        return Effect.Family == EFFXEffectFamily::BattleEffect && Context.BattleEffect.EffNo == EffNo && Context.BattleEffect.Source.Equals(Source, ESearchCase::IgnoreCase);
    });
}

TArray<FFFXEffectHandle> UFFXEffectRegistry::Matching(TFunctionRef<bool(const FFFXEffectHandle&, const FFFXEffectContext&)> Predicate) const
{
    TArray<FFFXEffectHandle> Found;
    for (const TPair<FFFXEffectHandle, FLiveEffect>& Live : LiveEffects)
    {
        if (Predicate(Live.Key, Live.Value.State.Context)) Found.Add(Live.Key);
    }
    return Found;
}

FFFXEffectHandle UFFXEffectRegistry::Begin(EFFXEffectFamily Family)
{
    FFFXEffectHandle Effect;
    Effect.Family = Family;
    Effect.Id = ++LastId;
    return Effect;
}

void UFFXEffectRegistry::Publish(const FFFXEffectHandle& Effect, FFFXEffectState&& State)
{
    LiveEffects.Add(Effect, FLiveEffect{ MoveTemp(State), ++LastRevision });
}

void UFFXEffectRegistry::End(const FFFXEffectHandle& Effect)
{
    LiveEffects.Remove(Effect);
}

void UFFXEffectRegistry::Bind(AActor& Actor, const FFFXEffectHandle& Effect, int32 PlacedOn, bool bReplaces)
{
    Bindings.Add(&Actor, FBinding{ Effect, PlacedOn, bReplaces });
}

void UFFXEffectRegistry::Unbind(const TWeakObjectPtr<const AActor>& Actor)
{
    Bindings.Remove(Actor);
}
