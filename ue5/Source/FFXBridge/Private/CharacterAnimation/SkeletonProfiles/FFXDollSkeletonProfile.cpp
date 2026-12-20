#include "CharacterAnimation/SkeletonProfiles/FFXDollSkeletonProfile.h"

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidRigChains.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidSpineFillers.h"
#include "CharacterAnimation/SkeletonProfiles/FFXLabelledSkeletonBuilder.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXDollSkeletonProfile)

namespace
{
    // Bot: A doll joint renamed to a canonical bone, with the parent the doll numbering gives it.
    struct FDollJoint
    {
        const TCHAR* Bone;
        int32 Joint;
        int32 Parent;
        bool bWeighted;
    };

    // Bot: FFX +x is the doll's left. Joint 3 carries the whole doll's bob and travel, the legs and the body
    // (14) hang from it, and joint 15 holds the shoulders and head still on the body.
    const FDollJoint DollJoints[] = {
        { TEXT("ffx_root"),        0, INDEX_NONE, false },
        { TEXT("ffx_pelvis"),      3,  2, false },
        { TEXT("ffx_thigh_r"),     5,  4, true },
        { TEXT("ffx_thigh_l"),    11, 10, true },
        { TEXT("ffx_spine_01"),   14, 13, true },
        { TEXT("ffx_spine_02"),   15, 14, false },
        { TEXT("ffx_clavicle_l"), 16, 15, false },
        { TEXT("ffx_upperarm_l"), 17, 16, true },
        { TEXT("ffx_clavicle_r"), 19, 15, false },
        { TEXT("ffx_upperarm_r"), 20, 19, true },
        { TEXT("ffx_head"),       23, 22, true },
    };

    // Bot: A doll limb is one stiff bone: the rig's middle bone pads it at the joint, and its end bone sits
    // at the limb's tip joint (outside the skinned mesh) turning with the limb.
    struct FDollLimb
    {
        const TCHAR* Upper;
        const TCHAR* Middle;
        const TCHAR* End;
        int32 Tip;
    };
    const FDollLimb DollLimbs[] = {
        { TEXT("ffx_upperarm_l"), TEXT("ffx_lowerarm_l"), TEXT("ffx_hand_l"), 18 },
        { TEXT("ffx_upperarm_r"), TEXT("ffx_lowerarm_r"), TEXT("ffx_hand_r"), 21 },
        { TEXT("ffx_thigh_l"),    TEXT("ffx_calf_l"),     TEXT("ffx_foot_l"), 12 },
        { TEXT("ffx_thigh_r"),    TEXT("ffx_calf_r"),     TEXT("ffx_foot_r"),  6 },
    };

    // Bot: The finger and toe bones IK_FFX_Humanoid's chains name, padded on a doll's mitten hands and feet.
    const TCHAR* const HandPadChains[][2] = {
        { TEXT("ffx_thumb_01"),  TEXT("ffx_thumb_02") },
        { TEXT("ffx_index_01"),  TEXT("ffx_index_02") },
        { TEXT("ffx_middle_01"), TEXT("ffx_middle_02") },
        { TEXT("ffx_ring_01"),   TEXT("ffx_ring_02") },
        { TEXT("ffx_pinky_01"),  TEXT("ffx_pinky_02") },
    };

    TArray<FFFXLabelledSkeletonBuilder::FFiller> DollFillersAbove(FName Bone)
    {
        if (Bone == TEXT("ffx_head")) return { { TEXT("ffx_neck_01") }, { TEXT("ffx_neck_02") } };
        return FFXHumanoidSpineFillers::Above(Bone);
    }

    bool HasParent(const TArray<FFFXSkeletonJoint>& FfxJoints, int32 Joint, int32 Parent, const TCHAR* Bone, FString& Error)
    {
        if (Joint >= FfxJoints.Num())
        {
            Error = FString::Printf(TEXT("the model has %d joints; the doll's %s is joint %d"), FfxJoints.Num(), Bone, Joint);
            return false;
        }
        if (FfxJoints[Joint].ParentIndex != Parent)
        {
            Error = FString::Printf(TEXT("joint %d, the doll's %s, has parent %d; a doll's has %d"), Joint, Bone, FfxJoints[Joint].ParentIndex, Parent);
            return false;
        }
        return true;
    }

    bool LabelDollJoints(const TArray<FFFXSkeletonJoint>& FfxJoints, TMap<FName, int32>& OutJointByLabel, FString& Error)
    {
        for (const FDollJoint& Doll : DollJoints)
        {
            if (!HasParent(FfxJoints, Doll.Joint, Doll.Parent, Doll.Bone, Error)) return false;
            if (Doll.bWeighted && !FfxJoints[Doll.Joint].bWeighted)
            {
                Error = FString::Printf(TEXT("joint %d, the doll's %s, carries no skin weights"), Doll.Joint, Doll.Bone);
                return false;
            }
            OutJointByLabel.Add(Doll.Bone, Doll.Joint);
        }
        for (const FDollLimb& Limb : DollLimbs)
        {
            if (!HasParent(FfxJoints, Limb.Tip, OutJointByLabel.FindChecked(Limb.Upper), Limb.End, Error)) return false;
        }
        return true;
    }

    void PadStiffLimbs(FFFXLabelledSkeletonBuilder& Skeleton, const TMap<FName, int32>& JointByLabel)
    {
        for (const FDollLimb& Limb : DollLimbs)
        {
            const int32 LimbJoint = JointByLabel.FindChecked(Limb.Upper);
            const int32 Middle = Skeleton.AddPad(Limb.Middle, Skeleton.Find(Limb.Upper));

            const FTransform EndPose(Skeleton.JointPose(LimbJoint).GetRotation(), Skeleton.JointPose(Limb.Tip).GetTranslation());
            Skeleton.Add(Limb.End, Middle, LimbJoint, EndPose).PositionJoint = Limb.Tip;
        }

        for (const TCHAR* Side : { TEXT("_l"), TEXT("_r") })
        {
            const auto Named = [Side](const TCHAR* Bone) { return FName(FString(Bone) + Side); };
            for (const auto& Chain : HandPadChains)
            {
                int32 Parent = Skeleton.Find(Named(TEXT("ffx_hand")));
                for (const TCHAR* Bone : Chain) Parent = Skeleton.AddPad(Named(Bone), Parent);
            }
            Skeleton.AddPad(Named(TEXT("ffx_ball")), Skeleton.Find(Named(TEXT("ffx_foot"))));
        }
    }
}

bool UFFXDollSkeletonProfile::BuildSkeleton(const FFFXModelSkeleton& Model, FFFXSourceSkeleton& Out, FString& Error) const
{
    const TArray<FFFXSkeletonJoint>& FfxJoints = Model.Joints;
    TMap<FName, int32> JointByLabel;
    if (!LabelDollJoints(FfxJoints, JointByLabel, Error)) return false;

    const TArray<FMatrix> World = FFFXSkeletonFile::BindWorldPoses(FfxJoints);
    FFFXLabelledSkeletonBuilder Skeleton(Out, FfxJoints, World);
    Skeleton.AddJoints(JointByLabel, {}, DollFillersAbove);
    PadStiffLimbs(Skeleton, JointByLabel);
    return true;
}

FFFXRigChains UFFXDollSkeletonProfile::GetRigChains() const
{
    return FFXHumanoidRigChains::Get();
}
