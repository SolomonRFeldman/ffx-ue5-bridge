#pragma once

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

struct FFFXSourceSkeleton;

// Bot: Maps an FFX joint pose (component space, Unreal basis) onto a profile's source skeleton as its
// FFFXSourceBones say. Immutable, so the animation thread may use it.
class FFXBRIDGE_API FFFXSourcePoseMapper
{
public:
    FFFXSourcePoseMapper(const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXSourceSkeleton& SourceSkeleton);

    void ComponentPose(TConstArrayView<FTransform> JointPose, TArray<FTransform>& OutComponentPose) const;

    // Bot: ComponentPose, each bone then made relative to its source parent.
    void LocalPose(TConstArrayView<FTransform> JointPose, TArray<FTransform>& OutLocalPose) const;

    // Bot: Per FFX joint, the source bone its vertices ride: the bone it positions or turns, else the first
    // bone following it all the way, else its nearest such ancestor's.
    const TArray<int32>& GetBoneByFfxJoint() const { return BoneByFfxJoint; }

private:
    struct FBoneDrive
    {
        int32 Joint = INDEX_NONE;
        int32 PositionJoint = INDEX_NONE;
        int32 RotationJoint = INDEX_NONE;
        FQuat JointBindRotation = FQuat::Identity;
        FQuat InverseRotationJointBind = FQuat::Identity;
        bool bHalfTurn = false;
        FQuat RestRotation = FQuat::Identity;
    };

    FTransform BonePose(const FBoneDrive& Drive, TConstArrayView<FTransform> JointPose, const FTransform& ParentPose) const;

    TArray<FBoneDrive> Drives;
    TArray<int32> SourceParents;
    TArray<int32> BoneByFfxJoint;
};
