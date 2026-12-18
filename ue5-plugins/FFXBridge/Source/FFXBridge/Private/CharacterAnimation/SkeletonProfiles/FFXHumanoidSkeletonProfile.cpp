#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidSkeletonProfile.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXCollarboneCorrections.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidLabels.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidRestPose.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidRigChains.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidSpineFillers.h"
#include "CharacterAnimation/SkeletonProfiles/FFXLabelledSkeletonBuilder.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"
#include "StructUtils/InstancedStruct.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXHumanoidSkeletonProfile)

namespace
{
    // Bot: FFX's pelvis only translates; the body turns on ffx_hips and the thighs hang from ffx_leg_split.
    // The pelvis op scales hip travel by pelvis height and the MetaHuman pelvis sits at the thighs, so
    // ffx_pelvis sits at the leg split and turns with the hips.
    const FFFXLabelledSkeletonBuilder::FFusedBone FusedBoneTable[] = { { TEXT("ffx_pelvis"), TEXT("ffx_leg_split"), TEXT("ffx_hips") } };

    // Bot: The fingers IK_FFX_Humanoid's chains name, two segments each; a hand that lacks one gets it
    // padded, driven by its mitten, or copied off its middle finger, which then stands for the outer ones.
    struct FRigFinger
    {
        const TCHAR* Name;
        bool bMittenDriven;
    };
    const FRigFinger RigFingers[] = { { TEXT("ffx_thumb"), false }, { TEXT("ffx_index"), true }, { TEXT("ffx_middle"), true } };
    const TCHAR* const OuterFingers[] = { TEXT("ffx_ring"), TEXT("ffx_pinky") };
    constexpr int32 FingerSegments = 2;

    // Bot: The spine's fillers, and the neck bones a rig lacks, above the head.
    TArray<FFFXLabelledSkeletonBuilder::FFiller> HumanoidFillersAbove(FName Bone, const TMap<FName, int32>& JointByLabel)
    {
        if (Bone != TEXT("ffx_head")) return FFXHumanoidSpineFillers::Above(Bone);
        TArray<FFFXLabelledSkeletonBuilder::FFiller> Pads;
        for (const TCHAR* Neck : { TEXT("ffx_neck_01"), TEXT("ffx_neck_02") }) if (!JointByLabel.Contains(Neck)) Pads.Add({ Neck });
        return Pads;
    }

    // Bot: An NPC mitten is one finger block pivoting at the knuckle line, so a finger it drives starts
    // there: the first segment follows the mitten, the second the mitten's effector one mitten length on,
    // both resting straight along the hand. The retargeter then curls the target from its knuckles.
    FTransform MittenSegmentRest(const TArray<FMatrix>& World, int32 HandJoint, int32 Mitten, int32 Along)
    {
        const FVector Wrist   = FFXModelBasis::ToUnreal(World[HandJoint]).GetTranslation();
        const FVector Knuckle = FFXModelBasis::ToUnreal(World[Mitten]).GetTranslation();
        const double  Reach   = Along != INDEX_NONE ? FVector::Dist(Knuckle, FFXModelBasis::ToUnreal(World[Along]).GetTranslation()) : 0.0;
        return FTransform(FFXHumanoidRestPose::StraightMittenRotation(World, HandJoint, Mitten), Knuckle + (Knuckle - Wrist).GetSafeNormal() * Reach);
    }

    // Bot: FFX's thumb has no joint inside the palm, where the MetaHuman's thumb_01 carries the palm's skin, so the rig's
    // thumb starts at a pad still on the hand, then turns as FFX's first and last thumb joints.
    void AddRigThumb(FFFXLabelledSkeletonBuilder& Skeleton, int32 Hand, const TCHAR* Side)
    {
        const auto Named = [Side](const TCHAR* Bone) { return FName(FString(Bone) + Side); };
        const int32 First = Skeleton.Find(Named(TEXT("ffx_thumb_joint_01")));
        if (First == INDEX_NONE) return;

        const int32 Last = Skeleton.Find(Named(TEXT("ffx_thumb_joint_02")));
        const int32 Base = Skeleton.AddPad(Named(TEXT("ffx_thumb_01")), Hand);
        const int32 Bend = Skeleton.AddCopy(Named(TEXT("ffx_thumb_mid")), Base, First);
        Skeleton.AddCopy(Named(TEXT("ffx_thumb_02")), Bend, Last != INDEX_NONE ? Last : First);
    }

    // Bot: The rig bones a humanoid lacks: a robed arm's hand, finger segments and toes, padded where the
    // rig expects them; an NPC's fingers are driven by its mitten and its thumb holds still.
    void PadMissingRigBones(FFFXLabelledSkeletonBuilder& Skeleton, const TArray<FFFXSkeletonJoint>& FfxJoints, const TMap<FName, int32>& JointByLabel, const TArray<FMatrix>& World)
    {
        for (const TCHAR* Side : { TEXT("_l"), TEXT("_r") })
        {
            const auto Named = [Side](const TCHAR* Bone) { return FName(FString(Bone) + Side); };

            if (Skeleton.Find(Named(TEXT("ffx_hand"))) == INDEX_NONE) Skeleton.AddPad(Named(TEXT("ffx_hand")), Skeleton.Find(Named(TEXT("ffx_lowerarm"))));
            const int32 Hand = Skeleton.Find(Named(TEXT("ffx_hand")));
            const int32* Mitten = JointByLabel.Find(Named(TEXT("ffx_mitten")));
            const int32* HandJoint = JointByLabel.Find(Named(TEXT("ffx_hand")));
            const int32 MittenEnd = Mitten ? FfxJoints.IndexOfByPredicate([Mitten](const FFFXSkeletonJoint& Joint) { return Joint.ParentIndex == *Mitten; }) : INDEX_NONE;

            AddRigThumb(Skeleton, Hand, Side);
            for (const FRigFinger& Finger : RigFingers)
            {
                int32 Parent = Hand;
                for (int32 Segment = 1; Segment <= FingerSegments; ++Segment)
                {
                    const FName Name(FString::Printf(TEXT("%s_%02d%s"), Finger.Name, Segment, Side));
                    int32 Bone = Skeleton.Find(Name);
                    const int32 Drive = Segment == 1 ? (Mitten ? *Mitten : INDEX_NONE) : MittenEnd;
                    if (Bone == INDEX_NONE && Finger.bMittenDriven && HandJoint && Drive != INDEX_NONE)
                    {
                        Skeleton.Add(Name, Parent, Drive, MittenSegmentRest(World, *HandJoint, *Mitten, Segment == 1 ? INDEX_NONE : MittenEnd));
                        Bone = Skeleton.Find(Name);
                    }
                    if (Bone == INDEX_NONE) Bone = Skeleton.AddPad(Name, Parent);
                    Parent = Bone;
                }
            }

            for (const TCHAR* Finger : OuterFingers)
            {
                const auto Segmented = [Side](const TCHAR* Bone, int32 Segment) { return FName(FString::Printf(TEXT("%s_%02d%s"), Bone, Segment, Side)); };
                const bool bCopied = Skeleton.Find(Segmented(Finger, 1)) == INDEX_NONE;

                int32 Parent = Hand;
                for (int32 Segment = 1; Segment <= FingerSegments; ++Segment)
                {
                    const FName Name = Segmented(Finger, Segment);
                    int32 Bone = Skeleton.Find(Name);
                    if (Bone == INDEX_NONE) Bone = bCopied ? Skeleton.AddCopy(Name, Parent, Skeleton.Find(Segmented(TEXT("ffx_middle"), Segment))) : Skeleton.AddPad(Name, Parent);
                    Parent = Bone;
                }
            }

            if (Skeleton.Find(Named(TEXT("ffx_ball"))) == INDEX_NONE) Skeleton.AddPad(Named(TEXT("ffx_ball")), Skeleton.Find(Named(TEXT("ffx_foot"))));
        }
    }
}

bool UFFXHumanoidSkeletonProfile::BuildSkeleton(const FFFXModelSkeleton& Model, FFFXSourceSkeleton& Out, FString& Error) const
{
    const TArray<FFFXSkeletonJoint>& FfxJoints = Model.Joints;
    TMap<FName, int32> JointByLabel;
    if (!FFFXHumanoidLabels::Label(FfxJoints, JointByLabel, Error)) return false;

    TArray<FMatrix> World = FFFXSkeletonFile::BindWorldPoses(FfxJoints);
    FFXHumanoidRestPose::Normalize(FfxJoints, JointByLabel, World);

    FFFXLabelledSkeletonBuilder Skeleton(Out, FfxJoints, World);
    Skeleton.AddJoints(JointByLabel, FusedBoneTable, [&JointByLabel](FName Bone) { return HumanoidFillersAbove(Bone, JointByLabel); });
    PadMissingRigBones(Skeleton, FfxJoints, JointByLabel, World);
    return true;
}

bool UFFXHumanoidSkeletonProfile::MeasureReference(const FFFXSourceSkeleton& Reference, FInstancedStruct& Out, FString& Error) const
{
    FFFXHumanoidStance Stance;
    if (!FFXHumanoidRestPose::MeasureStance(Reference, Stance, Error)) return false;
    Out.InitializeAs<FFFXHumanoidStance>(MoveTemp(Stance));
    return true;
}

bool UFFXHumanoidSkeletonProfile::ConformToReference(FFFXSourceSkeleton& Skeleton, const FFFXModelSkeleton& Model, const FInstancedStruct& Measurement, FString& Error) const
{
    const FFFXHumanoidStance* Stance = Measurement.GetPtr<FFFXHumanoidStance>();
    if (!Stance)
    {
        Error = TEXT("the reference measurement isn't a humanoid stance; recompile the Animation Blueprint");
        return false;
    }
    return FFXHumanoidRestPose::ConformStance(Skeleton, *Stance, FFXCollarboneCorrections::Find(Model.ModelId), Error);
}

FFFXRigChains UFFXHumanoidSkeletonProfile::GetRigChains() const
{
    return FFXHumanoidRigChains::Get();
}
