#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

// Bot: Names the humanoid joints of an FFX skeleton (ffx_pelvis, ffx_upperarm_l, ...) from its structure:
// its Softimage chains (FFXChainHumanoidLabeller), else its joint tree (FFXJointHumanoidLabeller).
// Accessories stay unlabelled; an NPC hand's one finger joint is ffx_mitten_*.
class FFXBRIDGE_API FFFXHumanoidLabels
{
public:
    // Bot: Canonical name -> FFX joint index. False, naming the part each recogniser could not fit, for a
    // skeleton that is not humanoid; nothing is half-labelled.
    static bool Label(const TArray<FFFXSkeletonJoint>& Joints, TMap<FName, int32>& OutJointByLabel, FString& Error);
};
