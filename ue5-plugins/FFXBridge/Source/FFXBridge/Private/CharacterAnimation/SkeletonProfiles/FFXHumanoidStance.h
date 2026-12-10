#pragma once

#include "CoreMinimal.h"
#include "FFXHumanoidStance.generated.h"

// The humanoid profile's measure of a reference model's stance: where each spine and neck link aims, pelvis-side first,
// and the head's facing, all in component space.
USTRUCT()
struct FFFXHumanoidStance
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FVector> LinkDirections;

    UPROPERTY()
    FVector HeadFacing = FVector::ZeroVector;
};
