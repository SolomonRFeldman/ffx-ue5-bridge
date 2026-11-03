#include "Effects/FFXHitBurstStandIn.h"

#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXHitBurstStandIn)

AFFXHitBurstStandIn::AFFXHitBurstStandIn()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Burst = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst.DirectionalBurst")));
}

void AFFXHitBurstStandIn::OnFFXEffectHit_Implementation(const FFFXEffectContext& Context, const FFFXEffectHit& Hit)
{
    if (!BurstsFor(Context, Hit)) return;
    if (!Hit.Target.bHasModel)
    {
        UE_LOG(LogTemp, Warning, TEXT("[battle-effects] %s: hit %d is on chr %d, which FFX shows no model for; no burst."), *GetName(), Hit.Number, Hit.Target.Chr);
        return;
    }
    UNiagaraSystem* System = Burst.LoadSynchronous();
    if (!System)
    {
        UE_LOG(LogTemp, Error, TEXT("[battle-effects] %s: Burst %s doesn't load; no burst."), *GetName(), *Burst.ToString());
        return;
    }

    const FRotator Facing = FRotationMatrix::MakeFromZ(AwayFromAttacker(Context, Hit.Target)).Rotator();
    UNiagaraComponent* Spawned = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Hit.Target.Centre, Facing);
    if (!Spawned)
    {
        UE_LOG(LogTemp, Error, TEXT("[battle-effects] %s: Burst %s didn't spawn."), *GetName(), *Burst.ToString());
        return;
    }
    Spawned->SetVariableInt(TEXT("FFXHitDamage"), Hit.HpDamage);
}

bool AFFXHitBurstStandIn::BurstsFor(const FFFXEffectContext& Context, const FFFXEffectHit& Hit)
{
    const bool bDrawnOnATarget = Context.Targets.ContainsByPredicate([&Context](const FFFXEffectCharacter& Target) { return Target.Chr == Context.DrawnOn.Chr; });
    return bDrawnOnATarget ? Hit.Target.Chr == Context.DrawnOn.Chr : Context.BattleEffect.Copy == 0;
}

FVector AFFXHitBurstStandIn::AwayFromAttacker(const FFFXEffectContext& Context, const FFFXEffectCharacter& Target)
{
    if (!Context.bHasAttacker || !Context.Attacker.bHasModel) return FVector::UpVector;
    const FVector Away = (Target.Centre - Context.Attacker.Centre).GetSafeNormal();
    return Away.IsZero() ? FVector::UpVector : Away;
}
