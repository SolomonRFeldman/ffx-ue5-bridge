#pragma once

#include "CoreMinimal.h"
#include "FFXHumanoidStance.generated.h"

// Bot: One arm of a stance in component space: where the upper arm and forearm aim, and how the hand is turned.
USTRUCT()
struct FFFXHumanoidArmStance
{
    GENERATED_BODY()

    UPROPERTY()
    FVector Upperarm = FVector::ZeroVector;

    UPROPERTY()
    FVector Lowerarm = FVector::ZeroVector;

    UPROPERTY()
    FQuat Hand = FQuat::Identity;
};

// Bot: The humanoid profile's measure of a reference model's stance: where each spine and neck link aims, pelvis-side first,
// its arms, left first, and the head's facing, all in component space.
USTRUCT()
struct FFFXHumanoidStance
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FVector> LinkDirections;

    UPROPERTY()
    TArray<FFFXHumanoidArmStance> Arms;

    UPROPERTY()
    FVector HeadFacing = FVector::ZeroVector;
};
