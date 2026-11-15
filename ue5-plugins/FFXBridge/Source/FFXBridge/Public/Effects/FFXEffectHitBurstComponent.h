#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Effects/FFXEffectContext.h"
#include "FFXEffectHitBurstComponent.generated.h"

class UNiagaraSystem;

// Bot: Fires Burst at the target's Battle Effect Centre each time FFX applies a hit, its local +Z pointing away from
// the attacker, with the hit's HP damage as the Int user parameter FFXLastHitDamage. It hears the hits on its actor's
// Effect State. When FFX draws the effect on its targets, one copy each, each copy bursts for the hits on its own
// target; otherwise the first copy bursts for every hit.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXEffectHitBurstComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXEffectHitBurstComponent();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FFX")
    TSoftObjectPtr<UNiagaraSystem> Burst;

    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void BurstAtHit(const FFFXEffectContext& Context, const FFFXEffectHit& Hit);

    static bool BurstsFor(const FFFXEffectContext& Context, const FFFXEffectHit& Hit);

    // Bot: From the attacker's centre to the target's; straight up when there is no attacker or it stands on the target.
    static FVector AwayFromAttacker(const FFFXEffectContext& Context, const FFFXEffectCharacter& Target);
};
