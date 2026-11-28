#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"

class FFFXFfxHold;
class USkeletalMesh;
struct FFFXCharacterSource;

// Bot: A hand by its palm: the wrist, and the knuckles of its index and outermost finger (the pinky, or a three-fingered
// FFX hand's mitten).
struct FFFXPalm
{
    FVector Wrist = FVector::ZeroVector;
    FVector Index = FVector::ZeroVector;
    FVector Outer = FVector::ZeroVector;

    FVector Knuckles() const { return (Index + Outer) * 0.5; }
    double Length() const { return FVector::Dist(Wrist, Knuckles()); }

    // Bot: Forward from the wrist to the knuckles, sideways from the index knuckle to the outer one.
    FQuat Facing() const { return FRotationMatrix::MakeFromXY(Knuckles() - Wrist, Outer - Index).ToQuat(); }

    // Bot: A transform given in the palm's frame (Facing at the wrist, its location in palm lengths), in the palm's space.
    FTransform Place(const FTransform& PalmRelative) const;

    // Bot: A mesh's palm on Arm's hand, index and pinky bones, in its hand bone's space, from the reference pose.
    static TOptional<FFFXPalm> OnMesh(const USkeletalMesh& Mesh, const FFXGripBones::FArm& Arm, FString& OutError);
};

// Bot: One of FFX's humanoid hands: the ffx_hand_, ffx_index_01_ and ffx_pinky_01_ (or ffx_middle_01_ on a
// three-fingered hand) joints of its side on a character source's skeleton.
class FFFXFfxHand
{
public:
    static TOptional<FFFXFfxHand> Make(const FFFXCharacterSource& Source, const TCHAR* Side, FString& OutError);

    bool FitsPose(const TArray<FTransform>& Pose) const;

    // Bot: The hand's palm in the grip space of the weapon FFX holds, in world centimetres.
    FFFXPalm InGrip(const FFFXFfxHold& Hold) const;

private:
    int32 Wrist = INDEX_NONE;
    int32 Index = INDEX_NONE;
    int32 Outer = INDEX_NONE;
};

// Bot: Fits one of a mesh's hands to a weapon the way FFX's hand holds it: the mesh's palm faces the weapon as FFX's
// does, and its knuckles sit where FFX's are, their gap from the shaft scaled by the mesh's hand over FFX's, so a hand
// smaller than FFX's still closes on the shaft.
class FFFXPalmFit
{
public:
    static TOptional<FFFXPalmFit> Make(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const FFXGripBones::FArm& Arm, FString& OutError);

    const FFFXFfxHand& GetFfx() const { return Ffx; }

    // Bot: Where the mesh's hand bone sits in the weapon's space, in world centimetres, to hold it as FfxPalm does. The
    // shaft runs through the weapon's origin along Shaft.
    FTransform Fit(const FFFXPalm& FfxPalm, double MeshScale, const FVector& Shaft) const;

    // Bot: Where the mesh's knuckles are with its hand bone at HandInWeapon.
    FVector MeshKnuckles(const FTransform& HandInWeapon, double MeshScale) const { return HandInWeapon.TransformPosition(MeshPalm.Knuckles() * MeshScale); }

private:
    FFFXFfxHand Ffx;
    FFFXPalm MeshPalm;
};
