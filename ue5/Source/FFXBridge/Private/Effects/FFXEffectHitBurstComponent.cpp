#include "Effects/FFXEffectHitBurstComponent.h"

#include "Effects/FFXEffectStateComponent.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXEffectHitBurstComponent)

UFFXEffectHitBurstComponent::UFFXEffectHitBurstComponent()
{
    Burst = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst.DirectionalBurst")));
}

void UFFXEffectHitBurstComponent::BeginPlay()
{
    Super::BeginPlay();

    UFFXEffectStateComponent* State = GetOwner()->FindComponentByClass<UFFXEffectStateComponent>();
    if (!State)
    {
        UE_LOG(LogTemp, Error, TEXT("[battle-effects] %s's Effect Hit Burst has no Effect State to hear hits from."), *GetNameSafe(GetOwner()));
        return;
    }
    State->OnHit.AddDynamic(this, &UFFXEffectHitBurstComponent::BurstAtHit);
}

void UFFXEffectHitBurstComponent::BurstAtHit(const FFFXEffectContext& Context, const FFFXEffectHit& Hit)
{
    if (!BurstsFor(Context, Hit)) return;
    if (!Hit.Target.bHasModel)
    {
        UE_LOG(LogTemp, Warning, TEXT("[battle-effects] %s: hit %d is on chr %d, which FFX shows no model for; no burst."), *GetNameSafe(GetOwner()), Hit.Number, Hit.Target.Chr);
        return;
    }
    UNiagaraSystem* System = Burst.LoadSynchronous();
    if (!System)
    {
        UE_LOG(LogTemp, Error, TEXT("[battle-effects] %s: Burst %s doesn't load; no burst."), *GetNameSafe(GetOwner()), *Burst.ToString());
        return;
    }

    const FRotator Facing = FRotationMatrix::MakeFromZ(AwayFromAttacker(Context, Hit.Target)).Rotator();
    UNiagaraComponent* Spawned = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Hit.Target.Centre, Facing);
    if (!Spawned)
    {
        UE_LOG(LogTemp, Error, TEXT("[battle-effects] %s: Burst %s didn't spawn."), *GetNameSafe(GetOwner()), *Burst.ToString());
        return;
    }
    Spawned->SetVariableInt(TEXT("FFXLastHitDamage"), Hit.HpDamage);
}

bool UFFXEffectHitBurstComponent::BurstsFor(const FFFXEffectContext& Context, const FFFXEffectHit& Hit)
{
    const bool bDrawnOnATarget = Context.Targets.ContainsByPredicate([&Context](const FFFXEffectCharacter& Target) { return Target.Chr == Context.DrawnOn.Chr; });
    return bDrawnOnATarget ? Hit.Target.Chr == Context.DrawnOn.Chr : Context.BattleEffect.Copy == 0;
}

FVector UFFXEffectHitBurstComponent::AwayFromAttacker(const FFFXEffectContext& Context, const FFFXEffectCharacter& Target)
{
    if (!Context.bHasAttacker || !Context.Attacker.bHasModel) return FVector::UpVector;
    const FVector Away = (Target.Centre - Context.Attacker.Centre).GetSafeNormal();
    return Away.IsZero() ? FVector::UpVector : Away;
}
