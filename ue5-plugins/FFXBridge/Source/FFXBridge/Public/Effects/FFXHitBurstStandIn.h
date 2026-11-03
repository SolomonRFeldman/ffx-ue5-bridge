#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectContext.h"
#include "GameFramework/Actor.h"
#include "FFXHitBurstStandIn.generated.h"

class UNiagaraSystem;

// Bot: A battle effect stand-in that fires Burst at the target's Battle Effect Centre each time FFX applies a hit,
// its local +Z pointing away from the attacker. Use it as a rule's Replaced By as it is, or subclass it with another
// Burst. Each burst gets the hit's HP damage as the Int user parameter FFXHitDamage. When FFX draws the effect on
// its targets, one copy each, each copy bursts for the hits on its own target; otherwise the first copy bursts for
// every hit.
UCLASS(Blueprintable)
class FFXBRIDGE_API AFFXHitBurstStandIn : public AActor, public IFFXEffectStandIn
{
    GENERATED_BODY()

public:
    AFFXHitBurstStandIn();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FFX")
    TSoftObjectPtr<UNiagaraSystem> Burst;

    virtual void OnFFXEffectHit_Implementation(const FFFXEffectContext& Context, const FFFXEffectHit& Hit) override;

private:
    static bool BurstsFor(const FFFXEffectContext& Context, const FFFXEffectHit& Hit);

    // Bot: From the attacker's centre to the target's; straight up when there is no attacker or it stands on the target.
    static FVector AwayFromAttacker(const FFFXEffectContext& Context, const FFFXEffectCharacter& Target);
};
