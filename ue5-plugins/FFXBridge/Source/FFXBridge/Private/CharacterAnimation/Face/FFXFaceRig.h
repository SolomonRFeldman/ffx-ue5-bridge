#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "CharacterAnimation/Face/FFXFaceRest.h"

struct FFFXModelSkeleton;

// Bot: A face joint's turn from its rest, about the face's axes as FFX keys them: +x is the character's left, +y down,
// +z back. Rx+ tips its front down.
enum class EFFXFaceTurn : uint8
{
    Rx,
    Ry
};

// Bot: The joint playing each face role on an FFX close-up model, found from its skeleton. FFX built every close-up
// face (c101-c108, c121, c122) from one template: a block of about 22 joints under the head whose rest offsets agree
// across characters to within a few hundredths, under joint numbers that differ.
class FFFXFaceRig
{
public:
    // Bot: Not found for a model with no face block: field models, monsters, everything but the close-ups.
    static FFFXFaceRig Find(const FFFXModelSkeleton& Model);

    bool IsFound() const { return FaceRoot != INDEX_NONE; }

    // Bot: INDEX_NONE where the model's face lacks the role: Auron's scarred right eye, Kimahri's muzzle.
    int32 JointOf(EFFXFaceRole Role) const { return JointByRole[static_cast<int32>(Role)]; }

    // Bot: Roles with no joint.
    TArray<EFFXFaceRole> MissingRoles() const;

    int32 GetFaceRoot() const { return FaceRoot; }

    // Bot: Role's joint's turn with it posed at PosedLocal (parent-relative, FFX basis and units). Turns are taken about the
    // face root's axes, so Kimahri's eyes, whose rest frame is turned 135 degrees, read like everyone else's. FFX composes
    // row-vector Rx * Ry * Rz, whose row 0 is (cy cz, cy sz, -sy) and R[1][2], R[2][2] sx cy, cx cy.
    double Turn(EFFXFaceRole Role, EFFXFaceTurn Axis, const FMatrix& PosedLocal) const;

    // Bot: How far Anchor (from the face root along the face's axes at bind, in eye spacings) has gone from rest, carried by
    // Role's joint posed at PosedInFaceRoot (relative to the face root, FFX basis and units, everything between included),
    // in the same axes and units.
    FVector Carry(EFFXFaceRole Role, const FVector& Anchor, const FMatrix& PosedInFaceRoot) const;

private:
    static constexpr int32 RoleCount = static_cast<int32>(EFFXFaceRole::Count);

    int32 FaceRoot = INDEX_NONE;
    TStaticArray<int32, RoleCount> JointByRole{ InPlace, INDEX_NONE };
    TStaticArray<FMatrix, RoleCount> RestByRole{ InPlace, FMatrix::Identity };
    // Bot: The joint's rest orientation in the face root's frame, its rest rotation chained up to the root.
    TStaticArray<FMatrix, RoleCount> RestInFaceByRole{ InPlace, FMatrix::Identity };
    // Bot: From the face's axes at bind (FFX units, from the face root) into each role's joint space.
    TStaticArray<FMatrix, RoleCount> JointFromFaceByRole{ InPlace, FMatrix::Identity };
    FVector FaceRootScale = FVector::OneVector;
    double EyeSpacing = 0.0;
};
