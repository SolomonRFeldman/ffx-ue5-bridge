#include "ActorReplacement/FFXPalmFit.h"

#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXFfxHold.h"
#include "AnimationRuntime.h"
#include "Engine/SkeletalMesh.h"

FTransform FFFXPalm::Place(const FTransform& PalmRelative) const
{
    const FTransform Sized(PalmRelative.GetRotation(), PalmRelative.GetLocation() * Length());
    return Sized * FTransform(Facing(), Wrist);
}

TOptional<FFFXPalm> FFFXPalm::OnMesh(const USkeletalMesh& Mesh, const FFXGripBones::FArm& Arm, FString& OutError)
{
    const FReferenceSkeleton& RefSkeleton = Mesh.GetRefSkeleton();
    const auto Bone = [&](const FName Name, FTransform& Out)
    {
        const int32 Found = RefSkeleton.FindBoneIndex(Name);
        if (Found == INDEX_NONE)
        {
            OutError = FString::Printf(TEXT("%s has no %s bone"), *Mesh.GetName(), *Name.ToString());
            return false;
        }
        Out = FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, Found);
        return true;
    };

    FTransform Hand, IndexKnuckle, PinkyKnuckle;
    if (!Bone(Arm.Hand, Hand) || !Bone(Arm.Index, IndexKnuckle) || !Bone(Arm.Pinky, PinkyKnuckle)) return NullOpt;

    FFFXPalm Palm;
    Palm.Index = Hand.InverseTransformPosition(IndexKnuckle.GetLocation());
    Palm.Outer = Hand.InverseTransformPosition(PinkyKnuckle.GetLocation());
    return Palm;
}

TOptional<FFFXFfxHand> FFFXFfxHand::Make(const FFFXCharacterSource& Source, const TCHAR* Side, FString& OutError)
{
    const auto Joint = [&](const TCHAR* Bone)
    {
        const int32 Found = Source.Skeleton.FindBone(FName(FString::Printf(TEXT("%s_%s"), Bone, Side)));
        return Found != INDEX_NONE ? Source.Skeleton.Bones[Found].Joint : INDEX_NONE;
    };

    FFFXFfxHand Hand;
    Hand.Wrist = Joint(TEXT("ffx_hand"));
    Hand.Index = Joint(TEXT("ffx_index_01"));
    Hand.Outer = Joint(TEXT("ffx_pinky_01"));
    if (Hand.Outer == INDEX_NONE) Hand.Outer = Joint(TEXT("ffx_middle_01"));
    if (Hand.Wrist == INDEX_NONE || Hand.Index == INDEX_NONE || Hand.Outer == INDEX_NONE)
    {
        OutError = FString::Printf(TEXT("its source skeleton lacks the ffx_hand_%s, ffx_index_01_%s or outer finger joint"), Side, Side);
        return NullOpt;
    }
    return Hand;
}

bool FFFXFfxHand::FitsPose(const TArray<FTransform>& Pose) const
{
    return Pose.IsValidIndex(Wrist) && Pose.IsValidIndex(Index) && Pose.IsValidIndex(Outer);
}

FFFXPalm FFFXFfxHand::InGrip(const FFFXFfxHold& Hold) const
{
    FFFXPalm Palm;
    Palm.Wrist = Hold.InGrip(Wrist);
    Palm.Index = Hold.InGrip(Index);
    Palm.Outer = Hold.InGrip(Outer);
    return Palm;
}

TOptional<FFFXPalmFit> FFFXPalmFit::Make(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const FFXGripBones::FArm& Arm, FString& OutError)
{
    TOptional<FFFXPalm> MeshPalm = FFFXPalm::OnMesh(Mesh, Arm, OutError);
    TOptional<FFFXFfxHand> Ffx = MeshPalm ? FFFXFfxHand::Make(Source, Arm.Side, OutError) : NullOpt;
    if (!Ffx) return NullOpt;

    FFFXPalmFit Fit;
    Fit.Ffx = *Ffx;
    Fit.MeshPalm = *MeshPalm;
    return Fit;
}

FTransform FFFXPalmFit::Fit(const FFFXPalm& FfxPalm, double MeshScale, const FVector& Shaft) const
{
    FFFXPalm Mesh = MeshPalm;
    Mesh.Index *= MeshScale;
    Mesh.Outer *= MeshScale;

    const FVector FromShaft = FfxPalm.Knuckles() - (FfxPalm.Knuckles() | Shaft) * Shaft;
    const FVector Knuckles  = FfxPalm.Knuckles() + FromShaft * (Mesh.Length() / FfxPalm.Length() - 1.0);

    const FQuat Turn = FfxPalm.Facing() * Mesh.Facing().Inverse();
    return FTransform(Turn, Knuckles - Turn.RotateVector(Mesh.Knuckles()));
}
