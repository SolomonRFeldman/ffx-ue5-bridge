#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

// Bot: The structural rest fixes the humanoid profile makes: a fingered hand's roll, and the straight rest
// of the finger bones an NPC mitten drives. Pose taste is left to each retargeter.
namespace FFXHumanoidRestPose
{
    // Bot: Moves World (FFX bind world poses, row-vector) to the canonical rest per side: a fingered hand
    // rolled so its index sits straight forward (-z) of its middle.
    void Normalize(const TArray<FFFXSkeletonJoint>& FfxJoints, const TMap<FName, int32>& JointByLabel, TArray<FMatrix>& World);

    // Bot: Rest rotation (Unreal basis) for a finger bone driven by a mitten: straight along the hand,
    // keeping the mitten's twist about the hand's axis but none of its curl, so the target receives
    // FFX's whole curl.
    FQuat StraightMittenRotation(const TArray<FMatrix>& World, int32 HandJoint, int32 MittenJoint);
}
