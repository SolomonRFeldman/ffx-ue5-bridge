#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"

class FFFXFfxHold;
class UIKRetargeter;
class USkeletalMesh;
struct FFFXCharacterSource;

// Bot: A hand by its palm: the wrist, and the knuckles of its index and outermost finger (the pinky, or a three-fingered
// FFX hand's mitten).
struct FFFXPalm
{
    FVector Wrist = FVector::ZeroVector;
    FVector Index = FVector::ZeroVector;
    FVector Outer = FVector::ZeroVector;
    // Bot: Set on a mitten: its hand joint's turn, which stands in for the facing one finger can't give.
    TOptional<FQuat> MittenTurn;

    FVector Knuckles() const { return (Index + Outer) * 0.5; }
    double Length() const { return FVector::Dist(Wrist, Knuckles()); }

    // Bot: Forward from the wrist to the knuckles, sideways from the index knuckle to the outer one; a mitten's own turn.
    FQuat Facing() const { return MittenTurn ? *MittenTurn : FRotationMatrix::MakeFromXY(Knuckles() - Wrist, Outer - Index).ToQuat(); }

    // Bot: A transform given in the palm's frame (Facing at the wrist, its location in palm lengths), in the palm's space.
    FTransform Place(const FTransform& PalmRelative) const;

    // Bot: A mesh's palm on Arm's hand, index and pinky bones, in its hand bone's space, from the reference pose.
    static TOptional<FFFXPalm> OnMesh(const USkeletalMesh& Mesh, const FFXGripBones::FArm& Arm, FString& OutError);
};

// Bot: One of FFX's humanoid arms: the ffx_upperarm_, ffx_lowerarm_, ffx_hand_, ffx_index_01_ and ffx_pinky_01_ (or
// ffx_middle_01_ on a three-fingered hand) joints of its side on a character source's skeleton.
class FFFXFfxHand
{
public:
    struct FPalmBones
    {
        FName Wrist;
        FName Index;
        FName Outer;
    };

    static TOptional<FFFXFfxHand> Make(const FFFXCharacterSource& Source, const TCHAR* Side, FString& OutError);

    bool FitsPose(const TArray<FTransform>& Pose) const;

    // Bot: An NPC's hand has one finger joint, its index and outer one both.
    bool IsMitten() const { return Index == Outer; }

    // Bot: A fingered hand's palm in the grip space of the weapon FFX holds, in world centimetres.
    FFFXPalm InGrip(const FFFXFfxHold& Hold) const;

    // Bot: Shoulder to elbow to wrist, in world centimetres.
    double ArmLength(const FFFXFfxHold& Hold) const;

    // Bot: The same two in FFX's component space, at FFX's own scale.
    FFFXPalm InPose(const TArray<FTransform>& Pose) const;
    double ArmLength(const TArray<FTransform>& Pose) const;

    const FPalmBones& GetPalmBones() const { return PalmBones; }

private:
    int32 Shoulder = INDEX_NONE;
    int32 Elbow = INDEX_NONE;
    int32 Wrist = INDEX_NONE;
    int32 Index = INDEX_NONE;
    int32 Outer = INDEX_NONE;
    FPalmBones PalmBones;
};

// Bot: Fits one of a mesh's hands to a weapon the way FFX's hand holds it: the mesh's palm faces the weapon as the
// retargeter turns FFX's onto it, and its knuckles sit where FFX's are, their place along the shaft sized by the mesh's
// arm over FFX's and their gap from it by the mesh's hand over FFX's, so a hand smaller than FFX's still closes on the shaft.
class FFFXPalmFit
{
public:
    // Bot: Retargeter is the one the mesh plays FFX's clips through; null copies them by bone name.
    static TOptional<FFFXPalmFit> Make(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const UIKRetargeter* Retargeter,
                                       const FFXGripBones::FArm& Arm, FString& OutError);

    const FFFXFfxHand& GetFfx() const { return Ffx; }
    // Bot: The mesh's palm in its hand bone's space, at the mesh's own scale.
    const FFFXPalm& GetMeshPalm() const { return MeshPalm; }

    // Bot: The spot on FFX's palm that the retargeter carries onto OnMeshPalm on the mesh's, both in their palm's frame.
    FTransform OnFfxPalm(const FTransform& OnMeshPalm) const { return OnMeshPalm * FTransform(PalmTurn); }

    // Bot: Where the mesh's hand bone sits in the weapon's space, in world centimetres, to hold it as FfxPalm does. The
    // shaft runs through the weapon's origin along Shaft; ArmRatio is the mesh's arm over FFX's, both in world centimetres.
    FTransform Fit(const FFFXPalm& FfxPalm, double MeshScale, const FVector& Shaft, double ArmRatio) const;

    // Bot: Where the mesh's knuckles are with its hand bone at HandInWeapon.
    FVector MeshKnuckles(const FTransform& HandInWeapon, double MeshScale) const { return HandInWeapon.TransformPosition(MeshPalm.Knuckles() * MeshScale); }

private:
    FFFXFfxHand Ffx;
    FFFXPalm MeshPalm;
    // Bot: The retargeter's turn from FFX's palm onto the mesh's, in FFX's palm frame. Its FK chains carry each hand's turn
    // away from its retarget pose over to the other, so the two palms keep this turn in every pose.
    FQuat PalmTurn = FQuat::Identity;
};
