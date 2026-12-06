#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Effects/FFXEffectContext.h"
#include "FFXEffectStateComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXEffectContextEvent, const FFFXEffectContext&, Context);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXEffectHitEvent, const FFFXEffectContext&, Context, const FFFXEffectHit&, Hit);

// Bot: Tells this actor what FFX's effect knows while it stands in for it: On Started on its first tick, On Updated
// every tick after, and On Hit for each hit FFX applies for a spell or battle effect, in order. FFX's effect ending
// retires the actor (FFXStandInRetirement); use End Play for anything that should outlast it.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXEffectStateComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXEffectStateComponent();

    UPROPERTY(BlueprintAssignable, Category = "FFX")
    FFFXEffectContextEvent OnStarted;

    UPROPERTY(BlueprintAssignable, Category = "FFX")
    FFFXEffectContextEvent OnUpdated;

    UPROPERTY(BlueprintAssignable, Category = "FFX")
    FFFXEffectHitEvent OnHit;

    // Bot: False until the actor's first tick, and for an actor no effect rule spawned.
    UFUNCTION(BlueprintPure, Category = "FFX")
    bool GetEffect(FFFXEffectContext& Context) const;

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    bool bStarted = false;
    int32 HitsHeard = 0;
};
