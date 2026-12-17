#include "CharacterAnimation/Pose/FFXSourcePoseMapper.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"

FFFXSourcePoseMapper::FFFXSourcePoseMapper(const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXSourceSkeleton& SourceSkeleton)
{
    BoneByFfxJoint.Init(INDEX_NONE, FfxJoints.Num());
    const TArray<FMatrix> BindWorld = FFFXSkeletonFile::BindWorldPoses(FfxJoints);

    for (int32 Bone = 0; Bone < SourceSkeleton.Bones.Num(); ++Bone)
    {
        const FFFXSourceBone& Source = SourceSkeleton.Bones[Bone];
        SourceParents.Add(Source.ParentIndex);

        FBoneDrive& Drive = Drives.AddDefaulted_GetRef();
        Drive.Joint         = Source.Joint;
        Drive.PositionJoint = Source.PositionJoint;
        Drive.RotationJoint = Source.RotationJoint;
        Drive.bHalfTurn     = Source.bHalfTurn;
        Drive.RestRotation  = Source.RestLocal.GetRotation();
        if (Source.RotationJoint != INDEX_NONE)
        {
            Drive.JointBindRotation        = FFXModelBasis::ToUnreal(BindWorld[Source.Joint]).GetRotation();
            Drive.InverseRotationJointBind = FFXModelBasis::ToUnreal(BindWorld[Source.RotationJoint]).GetRotation().Inverse();
        }

        // Bot: Vertices ride the first bone on a joint: ffx_root over an NPC's ffx_pelvis, ffx_mitten over the
        // fingers it drives.
        if (Source.Joint != INDEX_NONE && !Source.bHalfTurn && BoneByFfxJoint[Source.Joint] == INDEX_NONE) BoneByFfxJoint[Source.Joint] = Bone;
    }

    // Bot: A joint that positions or turns a bone moves with that bone, even where another bone follows it.
    for (int32 Bone = 0; Bone < Drives.Num(); ++Bone)
    {
        if (Drives[Bone].PositionJoint != INDEX_NONE) BoneByFfxJoint[Drives[Bone].PositionJoint] = Bone;
        if (Drives[Bone].RotationJoint != INDEX_NONE) BoneByFfxJoint[Drives[Bone].RotationJoint] = Bone;
    }

    for (int32 Joint = 0; Joint < FfxJoints.Num(); ++Joint)
    {
        const int32 Parent = FfxJoints[Joint].ParentIndex;
        if (BoneByFfxJoint[Joint] == INDEX_NONE && Parent != INDEX_NONE) BoneByFfxJoint[Joint] = BoneByFfxJoint[Parent];
    }
}

FTransform FFFXSourcePoseMapper::BonePose(const FBoneDrive& Drive, TConstArrayView<FTransform> JointPose, const FTransform& ParentPose) const
{
    FTransform Pose = JointPose[Drive.Joint];

    if (Drive.RotationJoint != INDEX_NONE)
    {
        const FQuat Turn = JointPose[Drive.RotationJoint].GetRotation() * Drive.InverseRotationJointBind;
        Pose.SetRotation((Turn * Drive.JointBindRotation).GetNormalized());
    }
    if (Drive.PositionJoint != INDEX_NONE) Pose.SetTranslation(JointPose[Drive.PositionJoint].GetTranslation());
    if (Drive.bHalfTurn) Pose.SetRotation(FQuat::Slerp(ParentPose.GetRotation() * Drive.RestRotation, Pose.GetRotation(), 0.5));
    return Pose;
}

void FFFXSourcePoseMapper::ComponentPose(TConstArrayView<FTransform> JointPose, TArray<FTransform>& OutComponentPose) const
{
    OutComponentPose.SetNumUninitialized(Drives.Num());

    for (int32 Bone = 0; Bone < Drives.Num(); ++Bone)
    {
        const int32 Parent = SourceParents[Bone];
        const FTransform ParentPose = Parent != INDEX_NONE ? OutComponentPose[Parent] : FTransform::Identity;
        OutComponentPose[Bone] = Drives[Bone].Joint != INDEX_NONE ? BonePose(Drives[Bone], JointPose, ParentPose) : ParentPose;
    }
}

void FFFXSourcePoseMapper::LocalPose(TConstArrayView<FTransform> JointPose, TArray<FTransform>& OutLocalPose) const
{
    TArray<FTransform> Component;
    ComponentPose(JointPose, Component);

    OutLocalPose.SetNumUninitialized(Component.Num());
    for (int32 Bone = 0; Bone < Component.Num(); ++Bone)
    {
        const int32 Parent = SourceParents[Bone];
        OutLocalPose[Bone] = Parent != INDEX_NONE ? Component[Bone].GetRelativeTransform(Component[Parent]) : Component[Bone];
    }
}
