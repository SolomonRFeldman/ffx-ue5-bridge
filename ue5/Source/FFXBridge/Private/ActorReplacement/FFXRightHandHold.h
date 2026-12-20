#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXPalmFit.h"
#include "ActorReplacement/FFXPartyHolds.h"

struct FFFXModelSkeleton;

// Bot: Where FFX's clips put what a model holds in its right hand, sized onto a mesh's hand. FFX holds it on the joint of
// the model's point 5 (point 14's too, where the model's weapon is in that hand), which the clips move in the hand whether
// or not it holds anything. It is measured off the spot on FFX's palm that the retargeter carries onto the standard grip,
// where the mesh's weapon_r rests.
class FFFXRightHandHold
{
public:
    // Bot: Unset with no error for a mesh with no weapon_r right under its hand, or a model with no right-hand point or a
    // worn weapon.
    static TOptional<FFFXRightHandHold> Make(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const UIKRetargeter* Retargeter, FString& OutError);

    const FFFXPalmFit& GetPalmFit() const { return PalmFit; }
    const FTransform& GetWeaponBoneRest() const { return WeaponBoneRest; }

    bool FitsPose(const TArray<FTransform>& FfxPose) const { return FfxPose.IsValidIndex(Joint) && PalmFit.GetFfx().FitsPose(FfxPose); }

    // Bot: What the hand holds, off the standard grip, at the mesh's own scale; both poses in component space. MeshArm is
    // the mesh's shoulder to elbow to wrist. It turns as FFX's. Along a fist's shaft its distance is sized from FFX's arm to
    // the mesh's, as the retargeter sizes FFX's reach; across it, or with no shaft, from FFX's palm to the mesh's within one
    // palm of the grip, so it sits in the mesh's hand as in FFX's, and by arm beyond, where it has left the hand.
    FTransform OffGrip(const TArray<FTransform>& FfxPose, double MeshArm) const;

private:
    FTransform HeldIn(const TArray<FTransform>& FfxPose) const;

    FFFXPalmFit PalmFit;
    FFFXPartyHold Hold;
    FTransform WeaponBoneRest;
    int32 Joint = INDEX_NONE;
    FVector OffsetInJoint = FVector::ZeroVector;
};
