#include "CharacterAnimation/SkeletonProfiles/FFXLabelledSkeletonBuilder.h"

#include "Algo/Find.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"

namespace
{
    using FFusedBone = FFFXLabelledSkeletonBuilder::FFusedBone;

    bool IsFused(TConstArrayView<FFusedBone> FusedBones, FName Label)
    {
        return Algo::FindBy(FusedBones, Label, &FFusedBone::PositionLabel)
            || Algo::FindBy(FusedBones, Label, &FFusedBone::RotationLabel);
    }

    // Bot: Per bone, its joint and canonical name, or its FFX name for a skinned joint left unlabelled; in
    // joint order, which keeps FFX's parents-before-children. A joint can carry two labels (an NPC's
    // skinned-body root is also its pelvis); ffx_root then comes first, the other bone below it.
    TArray<TPair<int32, FName>> NameKeptJoints(const TArray<FFFXSkeletonJoint>& FfxJoints, const TMap<FName, int32>& JointByLabel, TConstArrayView<FFusedBone> FusedBones)
    {
        TArray<TPair<int32, FName>> Kept;
        TSet<int32> LabelledJoints;
        for (const TPair<FName, int32>& Label : JointByLabel)
        {
            LabelledJoints.Add(Label.Value);
            if (!IsFused(FusedBones, Label.Key)) Kept.Emplace(Label.Value, Label.Key);
        }

        // Bot: Skinned helpers (forearm twists, elbow and shoulder fillers, accessories) animate on their
        // own, so they stay as bones under their FFX names for the source mesh to follow.
        for (int32 Joint = 0; Joint < FfxJoints.Num(); ++Joint)
        {
            if (FfxJoints[Joint].bWeighted && !LabelledJoints.Contains(Joint)) Kept.Emplace(Joint, FName(FfxJoints[Joint].Name));
        }
        Kept.Sort([](const TPair<int32, FName>& A, const TPair<int32, FName>& B)
        {
            return A.Key != B.Key ? A.Key < B.Key : (A.Value == TEXT("ffx_root")) > (B.Value == TEXT("ffx_root"));
        });
        return Kept;
    }
}

void FFFXLabelledSkeletonBuilder::AddJoints(const TMap<FName, int32>& JointByLabel, TConstArrayView<FFusedBone> FusedBones, TFunctionRef<TArray<FFiller>(FName Bone)> FillersAbove)
{
    TMap<int32, int32> BoneByJoint;
    for (const TPair<int32, FName>& Kept : NameKeptJoints(FfxJoints, JointByLabel, FusedBones))
    {
        // Bot: A second label on a joint hangs from the first; joints below hang from the last.
        int32 Ancestor = BoneByJoint.Contains(Kept.Key) ? Kept.Key : FfxJoints[Kept.Key].ParentIndex;
        while (Ancestor != INDEX_NONE && !BoneByJoint.Contains(Ancestor)) Ancestor = FfxJoints[Ancestor].ParentIndex;
        int32 ParentBone = Ancestor != INDEX_NONE ? BoneByJoint[Ancestor] : INDEX_NONE;

        FTransform ComponentPose = JointPose(Kept.Key);
        for (const FFiller& Filler : FillersAbove(Kept.Value))
        {
            if (Filler.bHalfTurn) Add(Filler.Bone, ParentBone, Kept.Key, ComponentPose).bHalfTurn = true;
            else AddPad(Filler.Bone, ParentBone);
            ParentBone = Out.Bones.Num() - 1;
        }

        int32 PositionJoint = INDEX_NONE, RotationJoint = INDEX_NONE;
        if (const FFusedBone* Fused = Algo::FindBy(FusedBones, Kept.Value, &FFusedBone::Bone))
        {
            PositionJoint = JointByLabel.FindChecked(Fused->PositionLabel);
            RotationJoint = JointByLabel.FindChecked(Fused->RotationLabel);
            ComponentPose.SetTranslation(JointPose(PositionJoint).GetTranslation());
        }

        FFFXSourceBone& Bone = Add(Kept.Value, ParentBone, Kept.Key, ComponentPose);
        Bone.PositionJoint = PositionJoint;
        Bone.RotationJoint = RotationJoint;
        BoneByJoint.Add(Kept.Key, Out.Bones.Num() - 1);
    }
}

FFFXSourceBone& FFFXLabelledSkeletonBuilder::Add(FName Name, int32 Parent, int32 Joint, const FTransform& ComponentPose)
{
    FFFXSourceBone& Bone = Out.Bones.AddDefaulted_GetRef();
    Bone.Name        = Name;
    Bone.ParentIndex = Parent;
    Bone.Joint       = Joint;
    Bone.RestLocal   = Parent != INDEX_NONE ? ComponentPose.GetRelativeTransform(ComponentPoses[Parent]) : ComponentPose;
    ComponentPoses.Add(ComponentPose);
    return Bone;
}

int32 FFFXLabelledSkeletonBuilder::AddPad(FName Name, int32 Parent)
{
    const FTransform Pose = Parent != INDEX_NONE ? ComponentPoses[Parent] : FTransform::Identity;
    Add(Name, Parent, INDEX_NONE, Pose);
    return Out.Bones.Num() - 1;
}

int32 FFFXLabelledSkeletonBuilder::AddCopy(FName Name, int32 Parent, int32 Bone)
{
    const FTransform Pose = ComponentPoses[Bone];
    Add(Name, Parent, Out.Bones[Bone].Joint, Pose);
    return Out.Bones.Num() - 1;
}

int32 FFFXLabelledSkeletonBuilder::Find(FName Name) const
{
    return Out.FindBone(Name);
}

FTransform FFFXLabelledSkeletonBuilder::JointPose(int32 Joint) const
{
    return FFXModelBasis::ToUnreal(World[Joint]);
}
