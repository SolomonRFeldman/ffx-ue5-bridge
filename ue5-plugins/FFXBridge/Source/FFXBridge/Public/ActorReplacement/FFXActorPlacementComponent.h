#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "Components/ActorComponent.h"
#include "FFXActorPlacementComponent.generated.h"

// Positions this actor where FFX places its FFX actor, at the start of each frame before anything on it ticks.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXActorPlacementComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void Place();
    void Apply(const FFFXActorPlacementState& Placement);

    FFFXActorHandle FfxActor;
    FDelegateHandle FrameReadHandle;
    TOptional<bool> LastDrawn;
};
