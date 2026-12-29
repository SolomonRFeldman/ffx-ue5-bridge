#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXPalmFit.h"
#include "ActorReplacement/FFXFfxHold.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "ActorReplacement/FFXRightHandHold.h"
#include "CharacterAnimation/Grip/FFXGripTargets.h"

class AActor;
class UFFXActor;
class UFFXActorPoses;
class UAnimInstance;
class UIKRetargeter;
class USkeletalMeshComponent;
struct FFFXPartyHold;

// Bot: Works out, each frame on the game thread, how a mesh's off hand takes the weapon FFX puts in its party member's
// weapon hand (FFFXGripTargets). The weapon rides the mesh's weapon_r, which the FFX Pose node moves as FFX's clips move
// the weapon (FFFXRightHandHold). The off hand goes where FFX's is on
// FFX's weapon, turned as the retargeter turns it and its spacing along the shaft sized to the mesh's arm, or on the
// weapon's FFX_OffHandGrip socket; off a socket it may slide along the shaft, on the weapon and clear of the weapon hand,
// so the arm keeps its retargeted bend. It eases in as FFX's off hand nears the weapon, from FreeDistance to GripDistance,
// so the hand comes and goes as FFX's does, never faster than BlendRate, which also fades it out with the weapon gone.
class FFFXHandsOnWeapon
{
public:
    // Bot: From FFX's off-hand knuckles to the weapon's bounds, in centimetres; FFX's hand holding it stays within 5.
    static constexpr float GripDistance = 5.0f;
    static constexpr float FreeDistance = 30.0f;
    static constexpr float BlendRate    = 8.0f;

    const FFFXGripTargets& Update(const UAnimInstance& AnimInstance, USkeletalMeshComponent& Mesh, float DeltaSeconds);

private:
    struct FHeld
    {
        UFFXActorPoses* Poses = nullptr;
        const UFFXActor* Holder = nullptr;
        FFFXActorPlacementState HolderPlacement;
        FFFXActorPlacementState WeaponPlacement;
        const FFFXPartyHold* Hold = nullptr;
        AActor* Weapon = nullptr;
        // Bot: Where the point the weapon rides sits off weapon_r, in world centimetres.
        FTransform PointOnWeaponBone;
    };

    // Bot: The mesh's hands fitted to FFX's, kept while the mesh, FFX's holder and the retargeter stay the same.
    struct FHands
    {
        TOptional<FFFXRightHandHold> Right;
        TOptional<FFFXPalmFit> Left;
        TWeakObjectPtr<const USkeletalMesh> Mesh;
        TWeakObjectPtr<const UIKRetargeter> Retargeter;
        uint16 Model = 0;
        FString LastFailure;
    };

    // Bot: False while FFX puts no weapon in the party member's weapon hand that this mesh holds on its weapon_r.
    bool FindHeld(USkeletalMeshComponent& Mesh, FHeld& Out);
    void Hold(const UAnimInstance& AnimInstance, USkeletalMeshComponent& Mesh, const FHeld& Held, float DeltaSeconds);
    void Release(float DeltaSeconds);
    // Bot: False, logged once, when a hand doesn't fit FFX's.
    bool PrepareHands(const FHeld& Held, const UAnimInstance& AnimInstance, const USkeletalMeshComponent& Mesh);
    void MeasureShape(const AActor& Weapon);

    FFFXFfxHold FfxHold;
    FFFXGripTargets Targets;
    FHands Hands;
    TSet<uint16> ReportedHolders;
    FString WeaponBoneFailure;

    // Bot: The weapon's bounds about its origin, at its scale, and its longest side through it.
    FBox Bounds;
    FVector Shaft = FVector::ForwardVector;
};
