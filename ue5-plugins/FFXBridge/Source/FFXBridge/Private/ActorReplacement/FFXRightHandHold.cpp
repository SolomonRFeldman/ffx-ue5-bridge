#include "ActorReplacement/FFXRightHandHold.h"

#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXGripStandard.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Engine/SkeletalMesh.h"

TOptional<FFFXRightHandHold> FFFXRightHandHold::Make(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const UIKRetargeter* Retargeter,
                                                     FString& OutError)
{
    const FFXGripBones::FArm& Arm = FFXGripBones::WeaponArm();
    const FReferenceSkeleton& Bones = Mesh.GetRefSkeleton();
    const int32 WeaponBone = Bones.FindBoneIndex(FFXGripBones::WeaponBone());
    if (WeaponBone == INDEX_NONE || Bones.GetParentIndex(WeaponBone) != Bones.FindBoneIndex(Arm.Hand)) return NullOpt;

    const FFFXModelSkeleton& Model = Source.Library->GetModel();
    const FFFXSkeletonPoint* Point = Model.Points.FindByPredicate([](const FFFXSkeletonPoint& Each) { return Each.Point == EFFXModelPoint::RightHand; });
    if (!Point) return NullOpt;

    // Bot: FFX hangs a worn weapon (Rikku's claws) off the shoulder, not this joint, but a stand-in's weapon rides weapon_r
    // by default; following the hand would swing it off the arm.
    const FFFXPartyHold* Party = FFXPartyHolds::Find(Model.ModelId);
    if (Party && Party->Style == EFFXHoldStyle::Worn) return NullOpt;

    const TOptional<FFFXPalmFit> Fit = FFFXPalmFit::Make(Source, Mesh, Retargeter, Arm, OutError);
    if (!Fit) return NullOpt;

    FFFXRightHandHold Made;
    Made.PalmFit        = *Fit;
    Made.WeaponBoneRest = Bones.GetRefBonePose()[WeaponBone];
    Made.Joint          = Point->Joint;
    Made.OffsetInJoint  = FFXModelBasis::PointMatrix().TransformVector(Point->Offset);
    if (Party)
    {
        Made.Hold = *Party;
        return Made;
    }

    // Bot: Anyone outside the party holds things on the joint's own axes, off where the joint rests in the bind pose.
    Made.Hold.Style = EFFXHoldStyle::Palm;
    const TArray<FTransform> Bind = FFXModelBasis::ToUnreal(FFFXSkeletonFile::BindWorldPoses(Model.Joints));
    const FFFXPalm FfxPalm = Fit->GetFfx().InPose(Bind);
    Made.Hold.GripOnFfxPalm = FfxPalm.Facing().UnrotateVector(Made.HeldIn(Bind).GetLocation() - FfxPalm.Wrist) / FfxPalm.Length();
    return Made;
}

FTransform FFFXRightHandHold::HeldIn(const TArray<FTransform>& FfxPose) const
{
    const FTransform& FfxJoint = FfxPose[Joint];
    return FTransform(FfxJoint.GetRotation() * Hold.GripInWeaponJoint, FfxJoint.TransformPosition(OffsetInJoint));
}

FTransform FFFXRightHandHold::OffGrip(const TArray<FTransform>& FfxPose, double MeshArm) const
{
    const FFFXFfxHand& Ffx = PalmFit.GetFfx();
    const FFFXPalm FfxPalm = Ffx.InPose(FfxPose);
    const double ArmRatio  = MeshArm / Ffx.ArmLength(FfxPose);
    const double PalmRatio = PalmFit.GetMeshPalm().Length() / FfxPalm.Length();

    // Bot: The grip is where FFX's weapon origin rests on its palm, so the origin lands on the mesh's grip and leaves it
    // only when FFX slides, throws or lifts what it holds.
    FTransform GripOnPalm = PalmFit.OnFfxPalm(FFXGripStandard::GripInPalm);
    if (Hold.GripOnFfxPalm) GripOnPalm.SetLocation(*Hold.GripOnFfxPalm);

    const FTransform Off = HeldIn(FfxPose).GetRelativeTransform(FfxPalm.Place(GripOnPalm));

    const FVector Shaft       = Hold.Style == EFFXHoldStyle::Fist ? Off.GetRotation().RotateVector(FFXGripStandard::Shaft) : FVector::ZeroVector;
    const FVector AlongShaft  = (Off.GetLocation() | Shaft) * Shaft;
    const FVector AcrossShaft = Off.GetLocation() - AlongShaft;
    const double Across = AcrossShaft.Size(), InHand = FMath::Min(Across, FfxPalm.Length());
    const double SizedAcross = InHand * PalmRatio + (Across - InHand) * ArmRatio;
    return FTransform(Off.GetRotation(), AlongShaft * ArmRatio + AcrossShaft.GetSafeNormal() * SizedAcross);
}
