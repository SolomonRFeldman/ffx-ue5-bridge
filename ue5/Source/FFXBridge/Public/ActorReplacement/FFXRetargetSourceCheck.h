#pragma once

#include "CoreMinimal.h"

class UIKRetargeter;
struct FFFXSourceSkeleton;

// Bot: Whether a retargeter can run from a source skeleton, as it resolves its source IK rig by bone name
// when it starts: the rig's retarget root and each chain's start and end are bones of the skeleton, each
// end at or below its start.
namespace FFXRetargetSourceCheck
{
    // Bot: Every miss, worded for the author; empty when the retargeter fits.
    FFXBRIDGE_API TArray<FString> FindProblems(const UIKRetargeter& Retargeter, const FFFXSourceSkeleton& Skeleton);
}
