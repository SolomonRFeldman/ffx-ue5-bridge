#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "Components/ActorComponent.h"
#include "FFXActorPlacementComponent.generated.h"

// Positions this actor where FFX places its FFX actor.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXActorPlacementComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXActorPlacementComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    void Apply(const FFFXActorPlacementState& Placement);
    void Fail(const FString& Reason);

    FFFXActorHandle FfxActor;
    uint32 LastFrameId = 0;
    TOptional<bool> LastDrawn;
    FString LastFailure;
};
