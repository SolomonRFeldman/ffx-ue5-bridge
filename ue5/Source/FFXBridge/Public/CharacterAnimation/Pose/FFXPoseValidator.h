#pragma once

#include "CoreMinimal.h"

struct FReferenceSkeleton;

// Bot: Finds the first bone that would trip the engine's transform assertions (NaN, unnormalized
// rotation, negative scale) before the pose reaches code that checks them fatally.
class FFXBRIDGE_API FFFXPoseValidator
{
public:
    // Bot: Returns an empty string when the pose is valid, otherwise a description of the first bad bone.
    static FString FindInvalidBone(const TArray<FTransform>& Pose, const FReferenceSkeleton& Skeleton);
};
