#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidStance.h"

struct FFFXSourceSkeleton;

// Bot: The rest fixes the humanoid profile makes: a fingered hand's roll, the straight rest of the finger bones an
// NPC mitten drives, and a reference model's stance, so a character's own lean reaches the retargeter as a turn.
namespace FFXHumanoidRestPose
{
    // Bot: Reference's stance. Fails naming a chain bone it lacks or one with no length, or an arm without a fingered hand.
    bool MeasureStance(const FFFXSourceSkeleton& Reference, FFFXHumanoidStance& Out, FString& Error);

    // Bot: Rests Skeleton's spine, neck, head, arms and fingered hands as Stance's, and turns its collarbones back by
    // CollarbonesForward degrees, which the retargeter then brings the target's forward by. An arm bone with no length, as
    // in a robed arm, keeps its rest. Fails naming a chain bone Skeleton lacks.
    bool ConformStance(FFFXSourceSkeleton& Skeleton, const FFFXHumanoidStance& Stance, double CollarbonesForward, FString& Error);

    // Bot: Moves World (FFX bind world poses, row-vector) to the canonical rest per side: a fingered hand
    // rolled so its index sits straight forward (-z) of its middle.
    void Normalize(const TArray<FFFXSkeletonJoint>& FfxJoints, const TMap<FName, int32>& JointByLabel, TArray<FMatrix>& World);

    // Bot: Rest rotation (Unreal basis) for a finger bone driven by a mitten: straight along the hand,
    // keeping the mitten's twist about the hand's axis but none of its curl, so the target receives
    // FFX's whole curl.
    FQuat StraightMittenRotation(const TArray<FMatrix>& World, int32 HandJoint, int32 MittenJoint);
}
