#pragma once

#include "CoreMinimal.h"
#include "CharacterExtract/FFXRuntimeSkeleton.h"

struct FFFXModelSkeleton;
struct FFFXReferenceStance;
class UFFXSkeletonProfile;

// Bot: Takes Joint's world pose, moved onto PositionJoint and turned as RotationJoint turns from its bind
// where set; with no Joint it holds its parent's pose (a pad). With bHalfTurn it turns from its rest under its parent
// half as far as Joint does, and rests as Joint's own bone. RestLocal need not match Joint's bind.
struct FFFXSourceBone
{
    FName      Name;
    int32      ParentIndex = INDEX_NONE;
    FTransform RestLocal = FTransform::Identity;
    int32      Joint = INDEX_NONE;
    int32      PositionJoint = INDEX_NONE;
    int32      RotationJoint = INDEX_NONE;
    bool       bHalfTurn = false;
};

// Bot: What a skeleton profile makes of one FFX model: the skeleton its clips play on and retargeters
// resolve chains on by bone name.
struct FFXBRIDGE_API FFFXSourceSkeleton
{
    TArray<FFFXSourceBone> Bones;

    // Bot: Profile's BuildSkeleton, then Validate, then its ConformToReference when Reference is set, then StandOnFloor,
    // so every source skeleton rests standing whatever its rig's origin; Error names the profile.
    static bool Build(const UFFXSkeletonProfile& Profile, const FFFXModelSkeleton& Model, const FFFXReferenceStance& Reference, FFFXSourceSkeleton& Out,
                      FString& Error);

    // Bot: One root, parents before children, unique names, joints within the model's, and a Joint on
    // every bone that names a PositionJoint or RotationJoint. Error names the first fault.
    bool Validate(int32 FfxJointCount, FString& Error) const;

    // Bot: Shifts the rest so the lowest bone on a skinned joint, or a root at the feet, sits at height 0. NPC rigs bind
    // the hips at the origin and their clips lift them, which a retargeter would otherwise read as constant lift.
    void StandOnFloor(const FFFXModelSkeleton& Model);

    int32 FindBone(FName Name) const;
    TArray<FFFXRuntimeJoint> RuntimeJoints() const;
};
