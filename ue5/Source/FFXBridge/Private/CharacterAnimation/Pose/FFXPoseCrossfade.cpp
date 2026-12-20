#include "CharacterAnimation/Pose/FFXPoseCrossfade.h"

#include "Animation/AnimNodeBase.h"

namespace
{
    bool Read(const TArray<FTransform>& MeshPose, FCompactPose& Out)
    {
        const FBoneContainer& Bones = Out.GetBoneContainer();
        if (MeshPose.Num() != Bones.GetReferenceSkeleton().GetNum()) return false;

        for (const FCompactPoseBoneIndex Bone : Out.ForEachBoneIndex()) Out[Bone] = MeshPose[Bones.MakeMeshPoseIndex(Bone).GetInt()];
        return true;
    }
}

void FFFXPoseCrossfade::Hold(FPoseContext& Output) const
{
    if (Read(Shown.Bones, Output.Pose)) Output.Curve.CopyFrom(Shown.Curves);
    else Output.ResetToRefPose();
}

void FFFXPoseCrossfade::Apply(FPoseContext& InOut)
{
    FCompactPose& Pose = InOut.Pose;
    const FBoneContainer& Bones = Pose.GetBoneContainer();

    if (IsFading())
    {
        FCompactPose FromPose;
        FromPose.SetBoneContainer(&Bones);
        if (Read(From.Bones, FromPose))
        {
            for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex()) Pose[Bone].BlendWith(FromPose[Bone], 1.0f - Weight);
            InOut.Curve.LerpTo(From.Curves, 1.0f - Weight);
        }
    }

    Shown.Curves.CopyFrom(InOut.Curve);
    Shown.Bones = Bones.GetReferenceSkeleton().GetRefBonePose();
    for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex()) Shown.Bones[Bones.MakeMeshPoseIndex(Bone).GetInt()] = Pose[Bone];
}
