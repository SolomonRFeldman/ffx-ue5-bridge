#include "ActorReplacement/FFXPalmFit.h"

#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXFfxHold.h"
#include "AnimationRuntime.h"
#include "Engine/SkeletalMesh.h"
#include "Retargeter/IKRetargeter.h"
#include "Retargeter/IKRetargetProcessor.h"

namespace
{
    bool RefPoseOf(const USkeletalMesh& Mesh, const FName Bone, FTransform& Out, FString& OutError)
    {
        const FReferenceSkeleton& RefSkeleton = Mesh.GetRefSkeleton();
        const int32 Found = RefSkeleton.FindBoneIndex(Bone);
        if (Found == INDEX_NONE)
        {
            OutError = FString::Printf(TEXT("%s has no %s bone"), *Mesh.GetName(), *Bone.ToString());
            return false;
        }
        Out = FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, Found);
        return true;
    }

    bool RetargetPosePalm(const FIKRetargetProcessor& Processor, const ERetargetSourceOrTarget Side, const FFFXFfxHand::FPalmBones& Bones,
                          bool bMitten, FFFXPalm& Out, FString& OutError)
    {
        const FRetargetSkeleton& Skeleton = Processor.GetSkeleton(Side);
        const TArray<FTransform>& RetargetPose = Skeleton.RetargetPoses.GetGlobalRetargetPose();
        const auto At = [&](const FName Bone, FVector& OutLocation)
        {
            const int32 Found = Skeleton.FindBoneIndexByName(Bone);
            if (RetargetPose.IsValidIndex(Found))
            {
                OutLocation = RetargetPose[Found].GetLocation();
                return true;
            }
            OutError = FString::Printf(TEXT("the retargeter's %s skeleton has no %s bone"), Side == ERetargetSourceOrTarget::Source ? TEXT("source") : TEXT("target"),
                                       *Bone.ToString());
            return false;
        };
        if (!At(Bones.Wrist, Out.Wrist) || !At(Bones.Index, Out.Index) || !At(Bones.Outer, Out.Outer)) return false;
        if (bMitten) Out.MittenTurn = RetargetPose[Skeleton.FindBoneIndexByName(Bones.Wrist)].GetRotation();
        return true;
    }

    // Bot: The turn from FFX's palm onto the mesh's between the retargeter's source and target retarget poses.
    TOptional<FQuat> RetargetPalmTurn(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const UIKRetargeter& Retargeter,
                                      const FFFXFfxHand& FfxHand, const FFXGripBones::FArm& Arm, FString& OutError)
    {
        FRetargetProfile Profile;
        Profile.FillProfileWithAssetSettings(&Retargeter);

        FRetargetInitParameters Params;
        Params.SourceSkeletalMesh = Source.SourceMesh;
        Params.TargetSkeletalMesh = &Mesh;
        Params.RetargeterAsset    = &Retargeter;
        Params.CustomProfile      = &Profile;
        Params.bSuppressWarnings  = true;

        FIKRetargetProcessor Processor;
        Processor.Initialize(Params);
        if (!Processor.IsInitialized())
        {
            OutError = FString::Printf(TEXT("%s doesn't initialize from %s onto %s"), *Retargeter.GetName(), *GetNameSafe(Source.SourceMesh), *Mesh.GetName());
            return NullOpt;
        }

        FFFXPalm Ffx, OnMesh;
        const FFFXFfxHand::FPalmBones MeshBones{ Arm.Hand, Arm.Index, Arm.Pinky };
        if (!RetargetPosePalm(Processor, ERetargetSourceOrTarget::Source, FfxHand.GetPalmBones(), FfxHand.IsMitten(), Ffx, OutError)
            || !RetargetPosePalm(Processor, ERetargetSourceOrTarget::Target, MeshBones, false, OnMesh, OutError)) return NullOpt;
        return Ffx.Facing().Inverse() * OnMesh.Facing();
    }
}

FTransform FFFXPalm::Place(const FTransform& PalmRelative) const
{
    const FTransform Sized(PalmRelative.GetRotation(), PalmRelative.GetLocation() * Length());
    return Sized * FTransform(Facing(), Wrist);
}

TOptional<FFFXPalm> FFFXPalm::OnMesh(const USkeletalMesh& Mesh, const FFXGripBones::FArm& Arm, FString& OutError)
{
    FTransform Hand, IndexKnuckle, PinkyKnuckle;
    if (!RefPoseOf(Mesh, Arm.Hand, Hand, OutError) || !RefPoseOf(Mesh, Arm.Index, IndexKnuckle, OutError) || !RefPoseOf(Mesh, Arm.Pinky, PinkyKnuckle, OutError)) return NullOpt;

    FFFXPalm Palm;
    Palm.Index = Hand.InverseTransformPosition(IndexKnuckle.GetLocation());
    Palm.Outer = Hand.InverseTransformPosition(PinkyKnuckle.GetLocation());
    return Palm;
}

TOptional<FFFXFfxHand> FFFXFfxHand::Make(const FFFXCharacterSource& Source, const TCHAR* Side, FString& OutError)
{
    const auto Named = [Side](const TCHAR* Bone) { return FName(FString::Printf(TEXT("%s_%s"), Bone, Side)); };
    const auto Joint = [&Source](const FName Bone)
    {
        const int32 Found = Source.Skeleton.FindBone(Bone);
        return Found != INDEX_NONE ? Source.Skeleton.Bones[Found].Joint : INDEX_NONE;
    };

    FFFXFfxHand Hand;
    Hand.PalmBones.Wrist = Named(TEXT("ffx_hand"));
    Hand.PalmBones.Index = Named(TEXT("ffx_index_01"));
    Hand.PalmBones.Outer = Named(TEXT("ffx_pinky_01"));
    if (Joint(Hand.PalmBones.Outer) == INDEX_NONE) Hand.PalmBones.Outer = Named(TEXT("ffx_middle_01"));

    Hand.Shoulder = Joint(Named(TEXT("ffx_upperarm")));
    Hand.Elbow    = Joint(Named(TEXT("ffx_lowerarm")));
    Hand.Wrist    = Joint(Hand.PalmBones.Wrist);
    Hand.Index    = Joint(Hand.PalmBones.Index);
    Hand.Outer    = Joint(Hand.PalmBones.Outer);
    if (Hand.Shoulder == INDEX_NONE || Hand.Elbow == INDEX_NONE || Hand.Wrist == INDEX_NONE || Hand.Index == INDEX_NONE || Hand.Outer == INDEX_NONE)
    {
        OutError = FString::Printf(TEXT("its source skeleton lacks the ffx_upperarm_%s, ffx_lowerarm_%s, ffx_hand_%s, ffx_index_01_%s or outer finger joint"),
                                   Side, Side, Side, Side);
        return NullOpt;
    }
    return Hand;
}

bool FFFXFfxHand::FitsPose(const TArray<FTransform>& Pose) const
{
    return Pose.IsValidIndex(Shoulder) && Pose.IsValidIndex(Elbow) && Pose.IsValidIndex(Wrist) && Pose.IsValidIndex(Index) && Pose.IsValidIndex(Outer);
}

FFFXPalm FFFXFfxHand::InGrip(const FFFXFfxHold& Hold) const
{
    FFFXPalm Palm;
    Palm.Wrist = Hold.InGrip(Wrist);
    Palm.Index = Hold.InGrip(Index);
    Palm.Outer = Hold.InGrip(Outer);
    return Palm;
}

double FFFXFfxHand::ArmLength(const FFFXFfxHold& Hold) const
{
    return FVector::Dist(Hold.InHolder(Shoulder), Hold.InHolder(Elbow)) + FVector::Dist(Hold.InHolder(Elbow), Hold.InHolder(Wrist));
}

FFFXPalm FFFXFfxHand::InPose(const TArray<FTransform>& Pose) const
{
    FFFXPalm Palm;
    Palm.Wrist = Pose[Wrist].GetLocation();
    Palm.Index = Pose[Index].GetLocation();
    Palm.Outer = Pose[Outer].GetLocation();
    if (IsMitten()) Palm.MittenTurn = Pose[Wrist].GetRotation();
    return Palm;
}

double FFFXFfxHand::ArmLength(const TArray<FTransform>& Pose) const
{
    return FVector::Dist(Pose[Shoulder].GetLocation(), Pose[Elbow].GetLocation()) + FVector::Dist(Pose[Elbow].GetLocation(), Pose[Wrist].GetLocation());
}

TOptional<FFFXPalmFit> FFFXPalmFit::Make(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const UIKRetargeter* Retargeter,
                                         const FFXGripBones::FArm& Arm, FString& OutError)
{
    const TOptional<FFFXPalm> MeshPalm = FFFXPalm::OnMesh(Mesh, Arm, OutError);
    const TOptional<FFFXFfxHand> Ffx = MeshPalm ? FFFXFfxHand::Make(Source, Arm.Side, OutError) : NullOpt;
    if (!Ffx) return NullOpt;

    // Bot: With no retargeter the mesh's hand bone turns as FFX's hand joint, which is a mitten's facing.
    const FQuat CopiedTurn = Ffx->IsMitten() ? MeshPalm->Facing() : FQuat::Identity;
    const TOptional<FQuat> PalmTurn = Retargeter ? RetargetPalmTurn(Source, Mesh, *Retargeter, *Ffx, Arm, OutError) : CopiedTurn;
    if (!PalmTurn) return NullOpt;

    FFFXPalmFit Fit;
    Fit.Ffx = *Ffx;
    Fit.MeshPalm = *MeshPalm;
    Fit.PalmTurn = *PalmTurn;
    return Fit;
}

FTransform FFFXPalmFit::Fit(const FFFXPalm& FfxPalm, double MeshScale, const FVector& Shaft, double ArmRatio) const
{
    FFFXPalm Mesh = MeshPalm;
    Mesh.Index *= MeshScale;
    Mesh.Outer *= MeshScale;

    const FVector AlongShaft = (FfxPalm.Knuckles() | Shaft) * Shaft;
    const FVector FromShaft  = FfxPalm.Knuckles() - AlongShaft;
    const FVector Knuckles   = AlongShaft * ArmRatio + FromShaft * (Mesh.Length() / FfxPalm.Length());

    const FQuat Turn = FfxPalm.Facing() * PalmTurn * Mesh.Facing().Inverse();
    return FTransform(Turn, Knuckles - Turn.RotateVector(Mesh.Knuckles()));
}
