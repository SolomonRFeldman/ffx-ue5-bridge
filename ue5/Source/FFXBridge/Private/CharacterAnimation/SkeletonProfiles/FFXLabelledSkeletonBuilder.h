#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

struct FFFXSourceBone;
struct FFFXSourceSkeleton;

// Bot: Builds a source skeleton from labelled FFX joints, in parents-before-children order: each label a
// bone under its canonical name, each unlabelled skinned joint a bone under its FFX name. A profile then
// adds the rig bones its model lacks.
class FFFXLabelledSkeletonBuilder
{
public:
    // Bot: A canonical bone posed from labelled joints kept off the skeleton: it sits where PositionLabel
    // does and turns from its own joint's rest orientation as RotationLabel turns from its own.
    struct FFusedBone
    {
        FName Bone;
        FName PositionLabel;
        FName RotationLabel;
    };

    // Bot: A bone inserted above a canonical one: a pad, or one turning half as far as the canonical bone's joint.
    struct FFiller
    {
        FName Bone;
        bool  bHalfTurn = false;
    };

    FFFXLabelledSkeletonBuilder(FFFXSourceSkeleton& InOut, const TArray<FFFXSkeletonJoint>& InFfxJoints, const TArray<FMatrix>& InWorld)
        : Out(InOut), FfxJoints(InFfxJoints), World(InWorld) {}

    // Bot: FillersAbove names the bones inserted between a canonical bone and its parent, topmost first.
    void AddJoints(const TMap<FName, int32>& JointByLabel, TConstArrayView<FFusedBone> FusedBones, TFunctionRef<TArray<FFiller>(FName Bone)> FillersAbove);

    FFFXSourceBone& Add(FName Name, int32 Parent, int32 Joint, const FTransform& ComponentPose);

    // Bot: A pad follows no joint and holds its parent's pose.
    int32 AddPad(FName Name, int32 Parent);

    // Bot: A copy rests and moves as Bone does, under a parent of its own.
    int32 AddCopy(FName Name, int32 Parent, int32 Bone);

    int32 Find(FName Name) const;

    // Bot: Joint's bind (or normalized rest) pose in the Unreal basis.
    FTransform JointPose(int32 Joint) const;

private:
    FFFXSourceSkeleton& Out;
    const TArray<FFFXSkeletonJoint>& FfxJoints;
    const TArray<FMatrix>& World;
    TArray<FTransform> ComponentPoses;
};
